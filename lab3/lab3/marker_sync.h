#pragma once

#include <windows.h>
#include <vector>
#include <cstdint>

struct marker_context {
    int32_t id;
    int32_t* arr;
    int32_t arr_size;
    CRITICAL_SECTION* cs;
    HANDLE start_event;
    HANDLE stop_event;
    HANDLE continue_event;
    HANDLE terminate_event;
    bool silent;
};

DWORD WINAPI marker_thread(LPVOID param);
void clear_marker_elements(int32_t* arr, int32_t size, int32_t id);