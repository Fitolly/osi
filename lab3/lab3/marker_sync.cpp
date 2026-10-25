#include "marker_sync.h"
#include <iostream>
#include <cstdlib>

void clear_marker_elements(int32_t* arr, int32_t size, int32_t id) {
    if (arr == nullptr || size <= 0) {
        return;
    }
    for (int32_t i = 0; i < size; ++i) {
        if (arr[i] == id) {
            arr[i] = 0;
        }
    }
}

DWORD WINAPI marker_thread(LPVOID param) {
    marker_context* ctx = static_cast<marker_context*>(param);

    WaitForSingleObject(ctx->start_event, INFINITE);
    srand(static_cast<uint32_t>(ctx->id));

    int32_t marked_count = 0;
    HANDLE wait_events[2] = { ctx->continue_event, ctx->terminate_event };

    while (true) {
        int32_t idx = rand() % ctx->arr_size;

        EnterCriticalSection(ctx->cs);
        if (ctx->arr[idx] == 0) {
            Sleep(5);
            ctx->arr[idx] = ctx->id;
            ++marked_count;
            Sleep(5);
            LeaveCriticalSection(ctx->cs);
        }
        else {
            if (!ctx->silent) {
                std::cout << "Marker " << ctx->id
                    << " | Marked: " << marked_count
                    << " | Blocked at index: " << idx << "\n";
            }
            LeaveCriticalSection(ctx->cs);

            SetEvent(ctx->stop_event);

            DWORD wait_res = WaitForMultipleObjects(2, wait_events, FALSE, INFINITE);
            if (wait_res == WAIT_OBJECT_0 + 1) {
                EnterCriticalSection(ctx->cs);
                clear_marker_elements(ctx->arr, ctx->arr_size, ctx->id);
                LeaveCriticalSection(ctx->cs);
                break;
            }
        }
    }

    return 0;
}