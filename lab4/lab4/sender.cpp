#include "message_queue.h"
#include <iostream>
#include <string>
#include <limits>
#include <cstdint>

bool write_message_to_file(HANDLE h_file, const std::string& text) {
    DWORD bytes_io = 0;
    queue_header header{};

    if (SetFilePointer(h_file, 0, nullptr, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
        return false;
    }
    if (!ReadFile(h_file, &header, sizeof(header), &bytes_io, nullptr) || bytes_io != sizeof(header)) {
        return false;
    }

    message_slot slot{};
    std::memcpy(slot.text, text.data(), text.size());
    slot.text[text.size()] = '\0';

    int64_t slot_offset = static_cast<int64_t>(sizeof(queue_header)) +
        static_cast<int64_t>(header.tail) * static_cast<int64_t>(sizeof(message_slot));
    LONG high_part = static_cast<LONG>(slot_offset >> 32);
    DWORD low_part = SetFilePointer(h_file, static_cast<LONG>(slot_offset & 0xFFFFFFFFLL), &high_part, FILE_BEGIN);
    if (low_part == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR) {
        return false;
    }

    if (!WriteFile(h_file, &slot, sizeof(slot), &bytes_io, nullptr) || bytes_io != sizeof(slot)) {
        return false;
    }

    header.tail = (header.tail + 1) % header.capacity;
    header.count += 1;

    if (SetFilePointer(h_file, 0, nullptr, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
        return false;
    }
    if (!WriteFile(h_file, &header, sizeof(header), &bytes_io, nullptr) || bytes_io != sizeof(header)) {
        return false;
    }
    FlushFileBuffers(h_file);
    return true;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cout << "Usage: sender.exe <file_name> <sender_index>\n";
        return 1;
    }

    std::string file_name = argv[1];
    int32_t sender_index = std::stoi(argv[2]);

    HANDLE h_file = CreateFileA(
        file_name.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (h_file == INVALID_HANDLE_VALUE) {
        std::cout << "Sender " << sender_index << ": failed to open file\n";
        return 1;
    }

    std::string mutex_name = make_sync_name(file_name, "mutex");
    std::string empty_sem_name = make_sync_name(file_name, "empty");
    std::string filled_sem_name = make_sync_name(file_name, "filled");
    std::string ready_ev_name = make_sync_name(file_name, "ready_" + std::to_string(sender_index));

    HANDLE h_mutex = OpenMutexA(SYNCHRONIZE, FALSE, mutex_name.c_str());
    HANDLE h_empty = OpenSemaphoreA(SYNCHRONIZE | SEMAPHORE_MODIFY_STATE, FALSE, empty_sem_name.c_str());
    HANDLE h_filled = OpenSemaphoreA(SYNCHRONIZE | SEMAPHORE_MODIFY_STATE, FALSE, filled_sem_name.c_str());
    HANDLE h_ready = OpenEventA(EVENT_MODIFY_STATE, FALSE, ready_ev_name.c_str());

    if (h_mutex == nullptr || h_empty == nullptr || h_filled == nullptr || h_ready == nullptr) {
        std::cout << "Sender " << sender_index << ": failed to open sync objects\n";
        if (h_ready) CloseHandle(h_ready);
        if (h_filled) CloseHandle(h_filled);
        if (h_empty) CloseHandle(h_empty);
        if (h_mutex) CloseHandle(h_mutex);
        CloseHandle(h_file);
        return 1;
    }

    SetEvent(h_ready);
    std::cout << "Sender " << sender_index << " ready.\n";

    std::string command;
    while (true) {
        std::cout << "Sender " << sender_index << " command (send / exit): ";
        if (!(std::cin >> command)) {
            break;
        }
        if (command == "exit") {
            break;
        }
        if (command == "send") {
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::string msg;
            std::cout << "Enter message (< 20 chars): ";
            std::getline(std::cin, msg);

            if (msg.size() >= static_cast<size_t>(k_max_message_len)) {
                std::cout << "Message length must be less than 20 characters.\n";
                continue;
            }

            WaitForSingleObject(h_empty, INFINITE);
            WaitForSingleObject(h_mutex, INFINITE);

            bool ok = write_message_to_file(h_file, msg);

            ReleaseMutex(h_mutex);
            ReleaseSemaphore(h_filled, 1, nullptr);

            if (ok) {
                std::cout << "Message sent.\n";
            }
            else {
                std::cout << "Failed to write message\n";
            }
        }
        else {
            std::cout << "Unknown command\n";
        }
    }

    CloseHandle(h_ready);
    CloseHandle(h_filled);
    CloseHandle(h_empty);
    CloseHandle(h_mutex);
    CloseHandle(h_file);
    return 0;
}