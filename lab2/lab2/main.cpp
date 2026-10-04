#include <windows.h>
#include <iostream>
#include <vector>
#include <cstdint>

struct thread_data {
    int32_t* arr;
    int32_t size;
    int32_t min_val;
    int32_t max_val;
    int32_t avg_val;
    CRITICAL_SECTION* cs;
};

typedef void (*replace_func_t)(int32_t*, int32_t, int32_t, int32_t, int32_t);

DWORD WINAPI min_max_thread(LPVOID param) {
    thread_data* data = static_cast<thread_data*>(param);

    int32_t cur_min = data->arr[0];
    int32_t cur_max = data->arr[0];

    for (int32_t i = 1; i < data->size; ++i) {
        if (data->arr[i] < cur_min) {
            cur_min = data->arr[i];
        }
        Sleep(7);

        if (data->arr[i] > cur_max) {
            cur_max = data->arr[i];
        }
        Sleep(7);
    }

    data->min_val = cur_min;
    data->max_val = cur_max;

    EnterCriticalSection(data->cs);
    std::cout << "Min element: " << cur_min << "\n";
    std::cout << "Max element: " << cur_max << "\n";
    LeaveCriticalSection(data->cs);

    return 0;
}

DWORD WINAPI average_thread(LPVOID param) {
    thread_data* data = static_cast<thread_data*>(param);

    int64_t sum = 0;
    for (int32_t i = 0; i < data->size; ++i) {
        sum += data->arr[i];
        Sleep(12);
    }

    data->avg_val = static_cast<int32_t>(sum / data->size);

    EnterCriticalSection(data->cs);
    std::cout << "Average value: " << data->avg_val << "\n";
    LeaveCriticalSection(data->cs);

    return 0;
}

int main() {
    int32_t size = 0;
    std::cout << "Enter array size: ";
    if (!(std::cin >> size) || size <= 0) {
        std::cout << "Invalid size\n";
        return 1;
    }

    std::vector<int32_t> arr(size);
    std::cout << "Enter " << size << " elements: ";
    for (int32_t i = 0; i < size; ++i) {
        std::cin >> arr[i];
    }

    CRITICAL_SECTION cs;
    InitializeCriticalSection(&cs);

    thread_data data;
    data.arr = arr.data();
    data.size = size;
    data.min_val = 0;
    data.max_val = 0;
    data.avg_val = 0;
    data.cs = &cs;

    HANDLE h_min_max = CreateThread(nullptr, 0, min_max_thread, &data, 0, nullptr);
    if (h_min_max == nullptr) {
        std::cout << "Failed to create min_max thread\n";
        DeleteCriticalSection(&cs);
        return 1;
    }

    HANDLE h_average = CreateThread(nullptr, 0, average_thread, &data, 0, nullptr);
    if (h_average == nullptr) {
        std::cout << "Failed to create average thread\n";
        CloseHandle(h_min_max);
        DeleteCriticalSection(&cs);
        return 1;
    }

    WaitForSingleObject(h_min_max, INFINITE);
    WaitForSingleObject(h_average, INFINITE);

    CloseHandle(h_min_max);
    CloseHandle(h_average);
    DeleteCriticalSection(&cs);

    HMODULE h_lib = LoadLibraryA("array_utils.dll");
    if (h_lib == nullptr) {
        std::cout << "Failed to load array_utils.dll\n";
        return 1;
    }

    replace_func_t replace_fn = reinterpret_cast<replace_func_t>(GetProcAddress(h_lib, "replace_min_max"));
    if (replace_fn == nullptr) {
        std::cout << "Failed to find replace_min_max in DLL\n";
        FreeLibrary(h_lib);
        return 1;
    }

    replace_fn(arr.data(), size, data.min_val, data.max_val, data.avg_val);
    FreeLibrary(h_lib);

    std::cout << "Modified array: ";
    for (int32_t i = 0; i < size; ++i) {
        std::cout << arr[i] << " ";
    }
    std::cout << "\n";

    return 0;
}