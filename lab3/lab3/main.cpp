#include "marker_sync.h"
#include <iostream>
#include <vector>
#include <cstdint>

void print_array(const std::vector<int32_t>& arr) {
    std::cout << "Array: ";
    for (int32_t val : arr) {
        std::cout << val << " ";
    }
    std::cout << "\n";
}

int main() {
    int32_t arr_size = 0;
    std::cout << "Enter array size: ";
    if (!(std::cin >> arr_size) || arr_size <= 0) {
        std::cout << "Invalid array size\n";
        return 1;
    }

    std::vector<int32_t> arr(arr_size, 0);

    int32_t marker_count = 0;
    std::cout << "Enter number of marker threads: ";
    if (!(std::cin >> marker_count) || marker_count <= 0) {
        std::cout << "Invalid marker count\n";
        return 1;
    }

    CRITICAL_SECTION cs;
    InitializeCriticalSection(&cs);

    HANDLE start_event = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    std::vector<HANDLE> threads(marker_count, nullptr);
    std::vector<HANDLE> stop_events(marker_count, nullptr);
    std::vector<HANDLE> continue_events(marker_count, nullptr);
    std::vector<HANDLE> terminate_events(marker_count, nullptr);
    std::vector<marker_context> contexts(marker_count);
    std::vector<bool> is_active(marker_count, true);

    for (int32_t i = 0; i < marker_count; ++i) {
        stop_events[i] = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        continue_events[i] = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        terminate_events[i] = CreateEventA(nullptr, FALSE, FALSE, nullptr);

        contexts[i].id = i + 1;
        contexts[i].arr = arr.data();
        contexts[i].arr_size = arr_size;
        contexts[i].cs = &cs;
        contexts[i].start_event = start_event;
        contexts[i].stop_event = stop_events[i];
        contexts[i].continue_event = continue_events[i];
        contexts[i].terminate_event = terminate_events[i];
        contexts[i].silent = false;

        threads[i] = CreateThread(nullptr, 0, marker_thread, &contexts[i], 0, nullptr);
    }

    SetEvent(start_event);

    int32_t active_count = marker_count;
    while (active_count > 0) {
        std::vector<HANDLE> active_stops;
        for (int32_t i = 0; i < marker_count; ++i) {
            if (is_active[i]) {
                active_stops.push_back(stop_events[i]);
            }
        }

        WaitForMultipleObjects(static_cast<DWORD>(active_stops.size()), active_stops.data(), TRUE, INFINITE);

        print_array(arr);

        int32_t target_id = 0;
        while (true) {
            std::cout << "Enter marker ID to terminate (1.." << marker_count << "): ";
            if (std::cin >> target_id && target_id >= 1 && target_id <= marker_count && is_active[target_id - 1]) {
                break;
            }
            std::cout << "Invalid or already terminated marker ID. Try again.\n";
            std::cin.clear();
            std::cin.ignore(10000, '\n');
        }

        int32_t idx = target_id - 1;
        SetEvent(terminate_events[idx]);
        WaitForSingleObject(threads[idx], INFINITE);
        is_active[idx] = false;
        --active_count;

        print_array(arr);

        for (int32_t i = 0; i < marker_count; ++i) {
            if (is_active[i]) {
                SetEvent(continue_events[i]);
            }
        }
    }

    for (int32_t i = 0; i < marker_count; ++i) {
        CloseHandle(threads[i]);
        CloseHandle(stop_events[i]);
        CloseHandle(continue_events[i]);
        CloseHandle(terminate_events[i]);
    }
    CloseHandle(start_event);
    DeleteCriticalSection(&cs);

    std::cout << "All marker threads terminated.\n";
    return 0;
}