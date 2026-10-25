#include "pch.h"
#include "../lab3/marker_sync.h"
#include "../lab3/marker_sync.cpp"
#include <vector>
#include <cstdint>

TEST(MarkerLogicTest, ClearElementsTest) {
    std::vector<int32_t> arr = { 1, 2, 1, 3, 2, 1 };
    clear_marker_elements(arr.data(), static_cast<int32_t>(arr.size()), 1);

    std::vector<int32_t> expected = { 0, 2, 0, 3, 2, 0 };
    EXPECT_EQ(arr, expected);
}

TEST(MarkerThreadTest, SingleMarkerBlocksAndTerminates) {
    const int32_t size = 5;
    std::vector<int32_t> arr(size, 0);

    CRITICAL_SECTION cs;
    InitializeCriticalSection(&cs);

    HANDLE start_ev = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    HANDLE stop_ev = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    HANDLE cont_ev = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    HANDLE term_ev = CreateEventA(nullptr, FALSE, FALSE, nullptr);

    marker_context ctx{ 1, arr.data(), size, &cs, start_ev, stop_ev, cont_ev, term_ev, true };
    HANDLE h_thread = CreateThread(nullptr, 0, marker_thread, &ctx, 0, nullptr);

    SetEvent(start_ev);
    DWORD wait_stop = WaitForSingleObject(stop_ev, 5000);
    EXPECT_EQ(wait_stop, WAIT_OBJECT_0);

    bool has_ones = false;
    for (int32_t val : arr) {
        if (val == 1) {
            has_ones = true;
        }
    }
    EXPECT_TRUE(has_ones);

    SetEvent(term_ev);
    DWORD wait_end = WaitForSingleObject(h_thread, 5000);
    EXPECT_EQ(wait_end, WAIT_OBJECT_0);

    for (int32_t val : arr) {
        EXPECT_EQ(val, 0);
    }

    CloseHandle(h_thread);
    CloseHandle(start_ev);
    CloseHandle(stop_ev);
    CloseHandle(cont_ev);
    CloseHandle(term_ev);
    DeleteCriticalSection(&cs);
}

TEST(MarkerThreadTest, TwoMarkersSynchronizationCycle) {
    const int32_t size = 6;
    std::vector<int32_t> arr(size, 0);

    CRITICAL_SECTION cs;
    InitializeCriticalSection(&cs);

    HANDLE start_ev = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    HANDLE stop_evs[2] = { CreateEventA(nullptr, FALSE, FALSE, nullptr), CreateEventA(nullptr, FALSE, FALSE, nullptr) };
    HANDLE cont_evs[2] = { CreateEventA(nullptr, FALSE, FALSE, nullptr), CreateEventA(nullptr, FALSE, FALSE, nullptr) };
    HANDLE term_evs[2] = { CreateEventA(nullptr, FALSE, FALSE, nullptr), CreateEventA(nullptr, FALSE, FALSE, nullptr) };

    marker_context ctx1{ 1, arr.data(), size, &cs, start_ev, stop_evs[0], cont_evs[0], term_evs[0], true };
    marker_context ctx2{ 2, arr.data(), size, &cs, start_ev, stop_evs[1], cont_evs[1], term_evs[1], true };

    HANDLE threads[2];
    threads[0] = CreateThread(nullptr, 0, marker_thread, &ctx1, 0, nullptr);
    threads[1] = CreateThread(nullptr, 0, marker_thread, &ctx2, 0, nullptr);

    SetEvent(start_ev);
    DWORD wait_both = WaitForMultipleObjects(2, stop_evs, TRUE, 5000);
    EXPECT_EQ(wait_both, WAIT_OBJECT_0);

    SetEvent(term_evs[0]);
    WaitForSingleObject(threads[0], 5000);

    for (int32_t val : arr) {
        EXPECT_NE(val, 1);
    }

    SetEvent(cont_evs[1]);
    DWORD wait_second = WaitForSingleObject(stop_evs[1], 5000);
    EXPECT_EQ(wait_second, WAIT_OBJECT_0);

    SetEvent(term_evs[1]);
    WaitForSingleObject(threads[1], 5000);

    for (int32_t val : arr) {
        EXPECT_EQ(val, 0);
    }

    for (int32_t i = 0; i < 2; ++i) {
        CloseHandle(threads[i]);
        CloseHandle(stop_evs[i]);
        CloseHandle(cont_evs[i]);
        CloseHandle(term_evs[i]);
    }
    CloseHandle(start_ev);
    DeleteCriticalSection(&cs);
}