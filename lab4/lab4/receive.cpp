#include "message_queue.h"
#include <iostream>
#include <vector>
#include <string>
#include <cstdint>

bool read_message_from_file(HANDLE h_file, message_slot& out_msg) {
    DWORD bytes_io = 0;
    queue_header header{};

    if (SetFilePointer(h_file, 0, nullptr, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
        return false;
    }
    if (!ReadFile(h_file, &header, sizeof(header), &bytes_io, nullptr) || bytes_io != sizeof(header)) {
        return false;
    }

    int64_t slot_offset = static_cast<int64_t>(sizeof(queue_header)) +
        static_cast<int64_t>(header.head) * static_cast<int64_t>(sizeof(message_slot));
    LONG high_part = static_cast<LONG>(slot_offset >> 32);
    DWORD low_part = SetFilePointer(h_file, static_cast<LONG>(slot_offset & 0xFFFFFFFFLL), &high_part, FILE_BEGIN);
    if (low_part == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR) {
        return false;
    }

    if (!ReadFile(h_file, &out_msg, sizeof(out_msg), &bytes_io, nullptr) || bytes_io != sizeof(out_msg)) {
        return false;
    }
    out_msg.text[k_max_message_len] = '\0';

    header.head = (header.head + 1) % header.capacity;
    header.count -= 1;

    if (SetFilePointer(h_file, 0, nullptr, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
        return false;
    }
    if (!WriteFile(h_file, &header, sizeof(header), &bytes_io, nullptr) || bytes_io != sizeof(header)) {
        return false;
    }
    FlushFileBuffers(h_file);
    return true;
}

int main() {
    std::string file_name;
    int32_t capacity = 0;
    std::cout << "Enter binary file name: ";
    if (!(std::cin >> file_name)) {
        return 1;
    }
    std::cout << "Enter number of records: ";
    if (!(std::cin >> capacity) || capacity <= 0) {
        std::cout << "Invalid capacity\n";
        return 1;
    }

    HANDLE h_file = CreateFileA(
        file_name.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (h_file == INVALID_HANDLE_VALUE) {
        std::cout << "Failed to create binary file\n";
        return 1;
    }

    queue_header header{ capacity, 0, 0, 0 };
    message_slot empty_slot{};
    DWORD bytes_io = 0;
    WriteFile(h_file, &header, sizeof(header), &bytes_io, nullptr);
    for (int32_t i = 0; i < capacity; ++i) {
        WriteFile(h_file, &empty_slot, sizeof(empty_slot), &bytes_io, nullptr);
    }
    FlushFileBuffers(h_file);

    std::string mutex_name = make_sync_name(file_name, "mutex");
    std::string empty_sem_name = make_sync_name(file_name, "empty");
    std::string filled_sem_name = make_sync_name(file_name, "filled");

    HANDLE h_mutex = CreateMutexA(nullptr, FALSE, mutex_name.c_str());
    HANDLE h_empty = CreateSemaphoreA(nullptr, capacity, capacity, empty_sem_name.c_str());
    HANDLE h_filled = CreateSemaphoreA(nullptr, 0, capacity, filled_sem_name.c_str());

    int32_t sender_count = 0;
    std::cout << "Enter number of Sender processes: ";
    if (!(std::cin >> sender_count) || sender_count <= 0) {
        std::cout << "Invalid Sender count\n";
        CloseHandle(h_filled);
        CloseHandle(h_empty);
        CloseHandle(h_mutex);
        CloseHandle(h_file);
        return 1;
    }

    std::vector<HANDLE> ready_events(sender_count, nullptr);
    std::vector<PROCESS_INFORMATION> sender_procs(sender_count);
    std::string sender_exe = "sender.exe";

    for (int32_t i = 0; i < sender_count; ++i) {
        std::string ev_name = make_sync_name(file_name, "ready_" + std::to_string(i));
        ready_events[i] = CreateEventA(nullptr, TRUE, FALSE, ev_name.c_str());

        std::string cmd_line = sender_exe + " \"" + file_name + "\" " + std::to_string(i);
        std::vector<char> cmd_buf(cmd_line.begin(), cmd_line.end());
        cmd_buf.push_back('\0');

        STARTUPINFOA si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};

        if (!CreateProcessA(
            nullptr,
            cmd_buf.data(),
            nullptr,
            nullptr,
            FALSE,
            CREATE_NEW_CONSOLE,
            nullptr,
            nullptr,
            &si,
            &pi)) {
            std::cout << "Failed to start Sender " << i << "\n";
        }
        else {
            sender_procs[i] = pi;
        }
    }

    WaitForMultipleObjects(static_cast<DWORD>(ready_events.size()), ready_events.data(), TRUE, INFINITE);
    std::cout << "All Sender processes are ready.\n";

    std::string command;
    while (true) {
        std::cout << "Enter command (read / exit): ";
        if (!(std::cin >> command)) {
            break;
        }
        if (command == "exit") {
            break;
        }
        if (command == "read") {
            WaitForSingleObject(h_filled, INFINITE);
            WaitForSingleObject(h_mutex, INFINITE);

            message_slot msg{};
            bool ok = read_message_from_file(h_file, msg);

            ReleaseMutex(h_mutex);
            ReleaseSemaphore(h_empty, 1, nullptr);

            if (ok) {
                std::cout << "Received: " << msg.text << "\n";
            }
            else {
                std::cout << "Failed to read message\n";
            }
        }
        else {
            std::cout << "Unknown command\n";
        }
    }

    for (int32_t i = 0; i < sender_count; ++i) {
        if (sender_procs[i].hProcess != nullptr) {
            WaitForSingleObject(sender_procs[i].hProcess, INFINITE);
            CloseHandle(sender_procs[i].hProcess);
            CloseHandle(sender_procs[i].hThread);
        }
        CloseHandle(ready_events[i]);
    }

    CloseHandle(h_filled);
    CloseHandle(h_empty);
    CloseHandle(h_mutex);
    CloseHandle(h_file);
    return 0;
}