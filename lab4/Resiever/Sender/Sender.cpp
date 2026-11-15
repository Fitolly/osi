#include <windows.h>
#include <charconv>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include "ipc_common.h"

int32_t parse_sender_index(const char* raw_arg) {
    if (raw_arg == nullptr) {
        throw std::logic_error("Missing sender index argument");
    }

    int32_t value = 0;
    const size_t len = std::strlen(raw_arg);
    auto [ptr, ec] = std::from_chars(raw_arg, raw_arg + len, value);
    if (ec != std::errc{} || ptr != raw_arg + len || value < 0) {
        throw std::logic_error("Invalid sender index argument");
    }

    return value;
}

void write_message_to_file(const std::string& file_name, const std::string& message) {
    std::fstream file(file_name, std::ios::binary | std::ios::in | std::ios::out);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open binary file for writing");
    }

    queue_header header{ 0, 0, 0 };
    file.read(reinterpret_cast<char*>(&header), sizeof(queue_header));

    std::streamoff slot_offset = static_cast<std::streamoff>(sizeof(queue_header)) +
        static_cast<std::streamoff>(header.write_pos) * k_max_message_len;

    char raw_msg[k_max_message_len] = { 0 };
    std::memcpy(raw_msg, message.data(), message.size());

    file.seekp(slot_offset, std::ios::beg);
    file.write(raw_msg, k_max_message_len);

    header.write_pos = (header.write_pos + 1) % header.capacity;
    file.seekp(0, std::ios::beg);
    file.write(reinterpret_cast<const char*>(&header), sizeof(queue_header));
    file.flush();
}

int main(int argc, char* argv[]) {
    HANDLE h_mutex = nullptr;
    HANDLE h_empty_sem = nullptr;
    HANDLE h_full_sem = nullptr;
    HANDLE h_ready_event = nullptr;

    try {
        if (argc < 3) {
            throw std::logic_error("Usage Sender.exe <file_name> <sender_index>");
        }

        std::string file_name = argv[1];
        int32_t sender_index = parse_sender_index(argv[2]);

        std::ifstream fin(file_name, std::ios::binary);
        if (!fin.is_open()) {
            throw std::runtime_error("Cannot open message file " + file_name);
        }
        fin.close();

        h_mutex = OpenMutexA(SYNCHRONIZE, FALSE, k_mutex_name);
        h_empty_sem = OpenSemaphoreA(SYNCHRONIZE | SEMAPHORE_MODIFY_STATE, FALSE, k_empty_sem_name);
        h_full_sem = OpenSemaphoreA(SYNCHRONIZE | SEMAPHORE_MODIFY_STATE, FALSE, k_full_sem_name);

        std::string event_name = make_ready_event_name(sender_index);
        h_ready_event = OpenEventA(EVENT_MODIFY_STATE, FALSE, event_name.c_str());

        if (h_mutex == nullptr || h_empty_sem == nullptr ||
            h_full_sem == nullptr || h_ready_event == nullptr) {
            throw std::runtime_error("Failed to open synchronization objects");
        }

        SetEvent(h_ready_event);
        std::cout << "Sender #" << sender_index << " connected to " << file_name << "\n";

        bool running = true;
        while (running) {
            std::cout << "\nSender #" << sender_index << " command (1 send message, 0 exit) ";
            int32_t command = -1;
            if (!(std::cin >> command)) {
                throw std::logic_error("Invalid command input");
            }
            std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');

            if (command == 0) {
                running = false;
            }
            else if (command == 1) {
                std::cout << "Enter message (less than 20 characters) ";
                std::string message;
                std::getline(std::cin, message);

                if (message.size() >= static_cast<size_t>(k_max_message_len)) {
                    std::cout << "Message must be strictly shorter than 20 characters\n";
                    continue;
                }

                std::cout << "Waiting for free slot in file...\n";
                WaitForSingleObject(h_empty_sem, INFINITE);
                WaitForSingleObject(h_mutex, INFINITE);

                write_message_to_file(file_name, message);

                ReleaseMutex(h_mutex);
                ReleaseSemaphore(h_full_sem, 1, nullptr);

                std::cout << "Message sent.\n";
            }
            else {
                std::cout << "Unknown command\n";
            }
        }
    }
    catch (const std::exception& ex) {
        std::cerr << "Sender error " << ex.what() << "\n";
        if (h_ready_event != nullptr) {
            CloseHandle(h_ready_event);
        }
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

    CloseHandle(h_ready_event);
    CloseHandle(h_full_sem);
    CloseHandle(h_empty_sem);
    CloseHandle(h_mutex);
    return 0;
}