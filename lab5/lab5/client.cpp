#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include "pipe_common.h"

bool write_all(HANDLE pipe, const void* data, DWORD size) {
    DWORD written = 0;
    return WriteFile(pipe, data, size, &written, nullptr) && written == size;
}

bool read_all(HANDLE pipe, void* data, DWORD size) {
    DWORD bytes_read = 0;
    return ReadFile(pipe, data, size, &bytes_read, nullptr) && bytes_read == size;
}

HANDLE connect_to_server() {
    while (true) {
        if (WaitNamedPipeA(k_pipe_name, NMPWAIT_WAIT_FOREVER)) {
            HANDLE h_pipe = CreateFileA(
                k_pipe_name,
                GENERIC_READ | GENERIC_WRITE,
                0,
                nullptr,
                OPEN_EXISTING,
                0,
                nullptr);

            if (h_pipe != INVALID_HANDLE_VALUE) {
                DWORD mode = PIPE_READMODE_MESSAGE;
                SetNamedPipeHandleState(h_pipe, &mode, nullptr, nullptr);
                return h_pipe;
            }
        }
        Sleep(50);
    }
}

void print_record(const employee& rec) {
    std::string safe_name(rec.name, strnlen(rec.name, k_name_len));
    std::cout << "Record ID " << rec.num << " Name " << safe_name << " Hours " << rec.hours << "\n";
}

int main(int argc, char* argv[]) {
    try {
        if (argc < 2) {
            throw std::logic_error("Missing binary file argument");
        }

        std::string file_name = argv[1];
        std::cout << "Client connected for file " << file_name << "\n";

        bool running = true;
        while (running) {
            int32_t choice = 0;
            std::cout << "\nSelect operation (1 modify, 2 read, 0 exit) ";
            if (!(std::cin >> choice)) {
                throw std::logic_error("Invalid operation input");
            }

            if (choice == 0) {
                HANDLE h_pipe = connect_to_server();
                pipe_request req{};
                req.op = static_cast<int32_t>(op_code::client_exit);
                write_all(h_pipe, &req, sizeof(req));
                CloseHandle(h_pipe);
                running = false;
            }
            else if (choice == 2) {
                int32_t key = 0;
                std::cout << "Enter employee ID ";
                if (!(std::cin >> key)) {
                    throw std::logic_error("Invalid employee ID");
                }

                HANDLE h_pipe = connect_to_server();
                pipe_request req{};
                req.op = static_cast<int32_t>(op_code::read_lock);
                req.key = key;

                if (!write_all(h_pipe, &req, sizeof(req))) {
                    CloseHandle(h_pipe);
                    throw std::runtime_error("Failed to send read request");
                }

                pipe_response resp{};
                if (!read_all(h_pipe, &resp, sizeof(resp))) {
                    CloseHandle(h_pipe);
                    throw std::runtime_error("Failed to receive read response");
                }

                if (resp.status == static_cast<int32_t>(status_code::not_found)) {
                    std::cout << "Record not found\n";
                    CloseHandle(h_pipe);
                    continue;
                }
                if (resp.status == static_cast<int32_t>(status_code::denied)) {
                    std::cout << "Record locked by writer\n";
                    CloseHandle(h_pipe);
                    continue;
                }

                print_record(resp.record);

                int32_t done_cmd = -1;
                std::cout << "Enter 1 to finish reading ";
                if (!(std::cin >> done_cmd)) {
                    CloseHandle(h_pipe);
                    throw std::logic_error("Invalid finish read input");
                }

                pipe_request unlock_req{};
                unlock_req.op = static_cast<int32_t>(op_code::unlock);
                unlock_req.key = key;
                write_all(h_pipe, &unlock_req, sizeof(unlock_req));
                read_all(h_pipe, &resp, sizeof(resp));
                CloseHandle(h_pipe);
            }
            else if (choice == 1) {
                int32_t key = 0;
                std::cout << "Enter employee ID ";
                if (!(std::cin >> key)) {
                    throw std::logic_error("Invalid employee ID");
                }

                HANDLE h_pipe = connect_to_server();
                pipe_request req{};
                req.op = static_cast<int32_t>(op_code::write_lock);
                req.key = key;

                if (!write_all(h_pipe, &req, sizeof(req))) {
                    CloseHandle(h_pipe);
                    throw std::runtime_error("Failed to send modify request");
                }

                pipe_response resp{};
                if (!read_all(h_pipe, &resp, sizeof(resp))) {
                    CloseHandle(h_pipe);
                    throw std::runtime_error("Failed to receive modify response");
                }

                if (resp.status == static_cast<int32_t>(status_code::not_found)) {
                    std::cout << "Record not found\n";
                    CloseHandle(h_pipe);
                    continue;
                }
                if (resp.status == static_cast<int32_t>(status_code::denied)) {
                    std::cout << "Record is currently locked by another client\n";
                    CloseHandle(h_pipe);
                    continue;
                }

                print_record(resp.record);

                std::string new_name;
                double new_hours = 0.0;
                std::cout << "Enter new name and hours ";
                if (!(std::cin >> new_name >> new_hours)) {
                    CloseHandle(h_pipe);
                    throw std::logic_error("Invalid new record values");
                }

                employee updated{};
                updated.num = key;
                std::memcpy(updated.name, new_name.data(),
                    (std::min)(new_name.size(), static_cast<size_t>(k_name_len - 1)));
                updated.hours = new_hours;

                int32_t send_cmd = -1;
                std::cout << "Enter 1 to send modified record ";
                if (!(std::cin >> send_cmd) || send_cmd != 1) {
                    pipe_request unlock_req{};
                    unlock_req.op = static_cast<int32_t>(op_code::unlock);
                    unlock_req.key = key;
                    write_all(h_pipe, &unlock_req, sizeof(unlock_req));
                    read_all(h_pipe, &resp, sizeof(resp));
                    CloseHandle(h_pipe);
                    continue;
                }

                pipe_request commit_req{};
                commit_req.op = static_cast<int32_t>(op_code::write_commit);
                commit_req.key = key;
                commit_req.record = updated;
                write_all(h_pipe, &commit_req, sizeof(commit_req));
                read_all(h_pipe, &resp, sizeof(resp));

                int32_t finish_cmd = -1;
                std::cout << "Enter 1 to release record lock ";
                if (!(std::cin >> finish_cmd)) {
                    CloseHandle(h_pipe);
                    throw std::logic_error("Invalid release command");
                }

                pipe_request unlock_req{};
                unlock_req.op = static_cast<int32_t>(op_code::unlock);
                unlock_req.key = key;
                write_all(h_pipe, &unlock_req, sizeof(unlock_req));
                read_all(h_pipe, &resp, sizeof(resp));
                CloseHandle(h_pipe);
            }
            else {
                std::cout << "Unknown operation\n";
            }
        }
    }
    catch (const std::exception& ex) {
        std::cerr << "Client error " << ex.what() << "\n";
        return 1;
    }

    return 0;
}