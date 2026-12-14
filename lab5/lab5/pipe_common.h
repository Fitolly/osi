#pragma once

#include <cstdint>
#include <string>

constexpr const char* k_pipe_name = "\\\\.\\pipe\\Lab5EmployeePipe";
constexpr int32_t k_name_len = 10;

enum class op_code : int32_t {
    read_lock = 1,
    write_lock = 2,
    write_commit = 3,
    unlock = 4,
    client_exit = 5
};

enum class status_code : int32_t {
    ok = 0,
    not_found = 1,
    denied = 2,
    bad_request = 3
};

struct employee {
    int32_t num;
    char name[k_name_len];
    double hours;
};

struct pipe_request {
    int32_t op;
    int32_t key;
    employee record;
};

struct pipe_response {
    int32_t status;
    employee record;
};