#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>

constexpr int32_t k_max_message_len = 20;

struct queue_header {
    int32_t capacity;
    int32_t head;
    int32_t tail;
    int32_t count;
};

struct message_slot {
    char text[k_max_message_len + 1];
};

inline std::string make_sync_name(const std::string& file_name, const std::string& suffix) {
    std::string sanitized = file_name;
    for (char& ch : sanitized) {
        if (ch == '\\' || ch == '/' || ch == ':' || ch == ' ') {
            ch = '_';
        }
    }
    return "Local\\lab4_" + sanitized + "_" + suffix;
}