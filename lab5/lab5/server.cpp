#include <windows.h>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include "pipe_common.h"

struct record_lock_state {
    int32_t active_readers = 0;
    bool active_writer = false;
};

void print_employees(const std::string& label, const std::vector<employee>& records) {
    std::cout << "\n" << label << "\n";
    for (const employee& item : records) {
        std::string safe_name(item.name, strnlen(item.name, k_name_len));
        std::cout << "ID " << item.num << " Name " << safe_name << " Hours " << item.hours << "\n";
    }
}

void save_records_to_file(const std::string& file_name, const std::vector<employee>& records) {
    std::ofstream fout(file_name, std::ios::binary | std::ios::trunc);
    if (!fout.is_open()) {
        throw std::runtime_error("Failed to open output binary file");
    }

    int32_t count = static_cast<int32_t>(records.size());
    fout.write(reinterpret_cast<const char*>(&count), sizeof(count));
    for (const employee& item : records) {
        fout.write(reinterpret_cast<const char*>(&item), sizeof(employee));
    }

    if (!fout.good()) {
        throw std::runtime_error("Failed to write binary file");
    }
}

int32_t find_record_index(const std::vector<employee>& records, int32_t key) {
    for (size_t i = 0; i < records.size(); ++i) {
        if (records[i].num == key) {
            return static_cast<int32_t>(i);
        }
    }
    return -1;
}

bool write_all(HANDLE pipe, const void* data, DWORD size) {
    DWORD written = 0;
    return WriteFile(pipe, data, size, &written, nullptr) && written == size;
}

bool read_all(HANDLE pipe, void* data, DWORD size) {
    DWORD bytes_read = 0;
    return ReadFile(pipe, data, size, &bytes_read, nullptr) && bytes_read == size;
}

void launch_clients(const std::string& file_name, int32_t client_count,
    std::vector<HANDLE>& client_processes) {
    for (int32_t i = 0; i < client_count; ++i) {
        std::string cmd = "Client.exe \"" + file_name + "\"";
        std::vector<char> cmd_buf(cmd.begin(), cmd.end());
        cmd_buf.push_back('\0');

        STARTUPINFOA si;
        PROCESS_INFORMATION pi;
        std::memset(&si, 0, sizeof(si));
        std::memset(&pi, 0, sizeof(pi));
        si.cb = sizeof(si);

        if (!CreateProcessA(nullptr, cmd_buf.data(), nullptr, nullptr, FALSE,
            CREATE_NEW_CONSOLE, nullptr, nullptr, &si, &pi)) {
            throw std::runtime_error("Failed to launch Client.exe");
        }

        CloseHandle(pi.hThread);
        client_processes.push_back(pi.hProcess);
    }
}

int main() {
    std::vector<HANDLE> client_processes;

    try {
        std::string file_name;
        std::cout << "Enter binary file name ";
        if (!(std::cin >> file_name)) {
            throw std::logic_error("Invalid file name input");
        }

        int32_t record_count = 0;
        std::cout << "Enter number of employee records ";
        if (!(std::cin >> record_count) || record_count <= 0) {
            throw std::logic_error("Record count must be positive");
        }

        std::vector<employee> records(record_count);
        for (int32_t i = 0; i < record_count; ++i) {
            employee item{};
            std::string raw_name;
            std::cout << "Record " << (i + 1) << " enter id name hours ";
            if (!(std::cin >> item.num >> raw_name >> item.hours)) {
                throw std::logic_error("Invalid employee input");
            }
            std::memcpy(item.name, raw_name.data(),
                (std::min)(raw_name.size(), static_cast<size_t>(k_name_len - 1)));
            records[i] = item;
        }

        save_records_to_file(file_name, records);
        print_employees("Initial file contents", records);

        int32_t client_count = 0;
        std::cout << "\nEnter number of Client processes ";
        if (!(std::cin >> client_count) || client_count <= 0) {
            throw std::logic_error("Client count must be positive");
        }

        launch_clients(file_name, client_count, client_processes);

        std::map<int32_t, record_lock_state> locks;
        int32_t active_clients = client_count;

        while (active_clients > 0) {
            HANDLE h_pipe = CreateNamedPipeA(
                k_pipe_name,
                PIPE_ACCESS_DUPLEX,
                PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
                PIPE_UNLIMITED_INSTANCES,
                sizeof(pipe_response),
                sizeof(pipe_request),
                0,
                nullptr);

            if (h_pipe == INVALID_HANDLE_VALUE) {
                throw std::runtime_error("Failed to create named pipe");
            }

            BOOL connected = ConnectNamedPipe(h_pipe, nullptr)
                ? TRUE
                : (GetLastError() == ERROR_PIPE_CONNECTED);

            if (connected) {
                pipe_request req{};
                while (read_all(h_pipe, &req, sizeof(req))) {
                    pipe_response resp{};
                    resp.status = static_cast<int32_t>(status_code::ok);

                    op_code op = static_cast<op_code>(req.op);
                    if (op == op_code::client_exit) {
                        --active_clients;
                        break;
                    }

                    int32_t idx = find_record_index(records, req.key);
                    if (idx < 0) {
                        resp.status = static_cast<int32_t>(status_code::not_found);
                        write_all(h_pipe, &resp, sizeof(resp));
                        continue;
                    }

                    record_lock_state& st = locks[req.key];

                    if (op == op_code::read_lock) {
                        if (st.active_writer) {
                            resp.status = static_cast<int32_t>(status_code::denied);
                        }
                        else {
                            ++st.active_readers;
                            resp.record = records[idx];
                        }
                    }
                    else if (op == op_code::write_lock) {
                        if (st.active_writer || st.active_readers > 0) {
                            resp.status = static_cast<int32_t>(status_code::denied);
                        }
                        else {
                            st.active_writer = true;
                            resp.record = records[idx];
                        }
                    }
                    else if (op == op_code::write_commit) {
                        if (!st.active_writer) {
                            resp.status = static_cast<int32_t>(status_code::denied);
                        }
                        else {
                            records[idx] = req.record;
                            records[idx].num = req.key;
                            save_records_to_file(file_name, records);
                            resp.record = records[idx];
                        }
                    }
                    else if (op == op_code::unlock) {
                        if (st.active_writer) {
                            st.active_writer = false;
                        }
                        else if (st.active_readers > 0) {
                            --st.active_readers;
                        }
                    }
                    else {
                        resp.status = static_cast<int32_t>(status_code::bad_request);
                    }

                    write_all(h_pipe, &resp, sizeof(resp));
                }
            }

            FlushFileBuffers(h_pipe);
            DisconnectNamedPipe(h_pipe);
            CloseHandle(h_pipe);
        }

        WaitForMultipleObjects(static_cast<DWORD>(client_processes.size()),
            client_processes.data(), TRUE, INFINITE);
        for (HANDLE proc : client_processes) {
            CloseHandle(proc);
        }
        client_processes.clear();

        print_employees("Modified file contents", records);

        int32_t exit_cmd = -1;
        std::cout << "\nEnter 0 to exit server ";
        if (!(std::cin >> exit_cmd) || exit_cmd != 0) {
            throw std::logic_error("Invalid server exit command");
        }
    }
    catch (const std::exception& ex) {
        std::cerr << "Server error " << ex.what() << "\n";
        for (HANDLE proc : client_processes) {
            if (proc != nullptr) {
                CloseHandle(proc);
            }
        }
        return 1;
    }

    return 0;
}