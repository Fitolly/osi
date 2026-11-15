#pragma once

#include <cstdint>
#include <string>

constexpr int32_t k_max_message_len = 20;

constexpr const char* k_mutex_name = "Local\\Lab4FileMutex";
constexpr const char* k_empty_sem_name = "Local\\Lab4EmptySlots";
constexpr const char* k_full_sem_name = "Local\\Lab4FullSlots";
constexpr const char* k_ready_event_prefix = "Local\\Lab4SenderReady_";

struct queue_header {
    int32_t read_pos;
    int32_t write_pos;
    int32_t capacity;
};

inline std::string make_ready_event_name(int32_t sender_index) {
    return std::string(k_ready_event_prefix) + std::to_string(sender_index);
}