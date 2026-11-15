#include <windows.h>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "ipc_common.h"

constexpr const char* k_env_var_name = "Novik";

std::string get_filename_from_env(const char* var_name) {
    char* buffer = nullptr;
    size_t buffer_count = 0;

    errno_t err = _dupenv_s(&buffer, &buffer_count, var_name);
    if (err != 0 || buffer == nullptr) {
        if (buffer != nullptr) {
            std::free(buffer);
        }
        throw std::runtime_error(std::string("Environment variable not found: ") + var_name);
    }

    std::string result(buffer);
    std::free(buffer);

    if (result.empty()) {
        throw std::runtime_error(std::string("Environment variable is empty: ") + var_name);
    }

    return result;
}

std::string resolve_binary_filename() {
    std::cout << "Select file name source:\n";
    std::cout << "1. Enter file name from console\n";
    std::cout << "2. Read file name from environment variable (" << k_env_var_name << ")\n";
    std::cout << "Choice: ";

    int32_t choice = 0;
    if (!(std::cin >> choice)) {
        throw std::logic_error("Invalid menu input");
    }

    if (choice == 1) {
        std::string file_name;
        std::cout << "Enter binary file name: ";
        std::cin >> file_name;
        if (file_name.empty()) {
            throw std::logic_error("File name cannot be empty");
        }
        return file_name;
    }

    if (choice == 2) {
        std::string file_name = get_filename_from_env(k_env_var_name);
        std::cout << "Loaded file name from environment: " << file_name << "\n";
        return file_name;
    }

    throw std::logic_error("Unknown menu option");
}

void init_ring_buffer_file(const std::string& file_name, int32_t capacity) {
    std::ofstream fout(file_name, std::ios::binary | std::ios::trunc);
    if (!fout.is_open()) {
        throw std::runtime_error("Failed to create binary file: " + file_name);
    }

    queue_header header{ 0, 0, capacity };
    fout.write(reinterpret_cast<const char*>(&header), sizeof(queue_header));

    char empty_slot[k_max_message_len] = { 0 };
    for (int32_t i = 0; i < capacity; ++i) {
        fout.write(empty_slot, k_max_message_len);
    }

    if (!fout.good()) {
        throw std::runtime_error("Failed to initialize binary file structure");
    }
}

std::string read_message_from_file(const std::string& file_name) {
    std::fstream file(file_name, std::ios::binary | std::ios::in | std::ios::out);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open binary file for reading");
    }

    queue_header header{ 0, 0, 0 };
    file.read(reinterpret_cast<char*>(&header), sizeof(queue_header));

    std::streamoff slot_offset = static_cast<std::streamoff>(sizeof(queue_header)) +
        static_cast<std::streamoff>(header.read_pos) * k_max_message_len;

    char raw_msg[k_max_message_len] = { 0 };
    file.seekg(slot_offset, std::ios::beg);
    file.read(raw_msg, k_max_message_len);

    header.read_pos = (header.read_pos + 1) % header.capacity;
    file.seekp(0, std::ios::beg);
    file.write(reinterpret_cast<const char*>(&header), sizeof(queue_header));
    file.flush();

    return std::string(raw_msg, strnlen(raw_msg, k_max_message_len));
}

void close_handles(const std::vector<HANDLE>& handles) {
    for (HANDLE h : handles) {
        if (h != nullptr) {
            CloseHandle(h);
        }
    }
}

int main() {
    HANDLE h_mutex = nullptr;
    HANDLE h_empty_sem = nullptr;
    HANDLE h_full_sem = nullptr;
    std::vector<HANDLE> ready_events;
    std::vector<HANDLE> sender_processes;

    try {
        std::string file_name = resolve_binary_filename();

        int32_t capacity = 0;
        std::cout << "Enter number of records in binary file: ";
        if (!(std::cin >> capacity) || capacity <= 0) {
            throw std::logic_error("Number of records must be positive");
        }

        init_ring_buffer_file(file_name, capacity);

        int32_t sender_count = 0;
        std::cout << "Enter number of Sender processes: ";
        if (!(std::cin >> sender_count) || sender_count <= 0) {
            throw std::logic_error("Number of Sender processes must be positive");
        }

        h_mutex = CreateMutexA(nullptr, FALSE, k_mutex_name);
        h_empty_sem = CreateSemaphoreA(nullptr, capacity, capacity, k_empty_sem_name);
        h_full_sem = CreateSemaphoreA(nullptr, 0, capacity, k_full_sem_name);

        if (h_mutex == nullptr || h_empty_sem == nullptr || h_full_sem == nullptr) {
            throw std::runtime_error("Failed to create synchronization objects");
        }

        ready_events.resize(sender_count, nullptr);
        sender_processes.resize(sender_count, nullptr);

        for (int32_t i = 0; i < sender_count; ++i) {
            std::string event_name = make_ready_event_name(i);
            ready_events[i] = CreateEventA(nullptr, TRUE, FALSE, event_name.c_str());
            if (ready_events[i] == nullptr) {
                throw std::runtime_error("Failed to create ready event");
            }

            std::string cmd_line = "Sender.exe \"" + file_name + "\" " + std::to_string(i);
            std::vector<char> cmd_buffer(cmd_line.begin(), cmd_line.end());
            cmd_buffer.push_back('\0');

            STARTUPINFOA si;
            PROCESS_INFORMATION pi;
            std::memset(&si, 0, sizeof(si));
            std::memset(&pi, 0, sizeof(pi));
            si.cb = sizeof(si);

            if (!CreateProcessA(nullptr, cmd_buffer.data(), nullptr, nullptr, FALSE,
                CREATE_NEW_CONSOLE, nullptr, nullptr, &si, &pi)) {
                throw std::runtime_error("Failed to launch Sender.exe");
            }

            CloseHandle(pi.hThread);
            sender_processes[i] = pi.hProcess;
        }

        std::cout << "Waiting for all Sender processes to become ready...\n";
        DWORD wait_res = WaitForMultipleObjects(static_cast<DWORD>(sender_count),
            ready_events.data(), TRUE, INFINITE);
        if (wait_res == WAIT_FAILED) {
            throw std::runtime_error("Failed while waiting for Sender processes");
        }
        std::cout << "All Sender processes are ready.\n";

        bool running = true;
        while (running) {
            std::cout << "\nReceiver command (1 - read message, 0 - exit): ";
            int32_t command = -1;
            if (!(std::cin >> command)) {
                throw std::logic_error("Invalid command input");
            }

            if (command == 0) {
                running = false;
            }
            else if (command == 1) {
                std::cout << "Waiting for incoming message...\n";
                WaitForSingleObject(h_full_sem, INFINITE);
                WaitForSingleObject(h_mutex, INFINITE);

                std::string msg = read_message_from_file(file_name);

                ReleaseMutex(h_mutex);
                ReleaseSemaphore(h_empty_sem, 1, nullptr);

                std::cout << "Received message: " << msg << "\n";
            }
            else {
                std::cout << "Unknown command\n";
            }
        }
    }
    catch (const std::exception& ex) {
        std::cerr << "Receiver error: " << ex.what() << "\n";
        close_handles(sender_processes);
        close_handles(ready_events);
        if (h_full_sem != nullptr) {
            CloseHandle(h_full_sem);
        }
        if (h_empty_sem != nullptr) {
            CloseHandle(h_empty_sem);
        }
        if (h_mutex != nullptr) {
            CloseHandle(h_mutex);
        }
        return 1;
    }

    close_handles(sender_processes);
    close_handles(ready_events);
    CloseHandle(h_full_sem);
    CloseHandle(h_empty_sem);
    CloseHandle(h_mutex);
    return 0;
}