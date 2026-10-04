#include <windows.h>
#include <iostream>
#include <vector>
#include <cstdint>

struct thread_data {
    const int32_t* arr;
    int32_t size;
    int32_t min_val;
    int32_t max_val;
    int32_t avg_val;
};

typedef int32_t(*calc_avg_func_t)(const int32_t*, int32_t);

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

    std::cout << "Min element " << cur_min << "\n";
    std::cout << "Max element " << cur_max << "\n";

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

    std::cout << "Average value " << data->avg_val << "\n";

    return 0;
}

int main() {
    int32_t size = 0;
    std::cout << "Enter array size ";
    if (!(std::cin >> size) || size <= 0) {
        std::cout << "Invalid size\n";
        return 1;
    }

    std::vector<int32_t> arr(size);
    std::cout << "Enter " << size << " elements: ";
    for (int32_t i = 0; i < size; ++i) {
        std::cin >> arr[i];
    }

    thread_data data;
    data.arr = arr.data();
    data.size = size;
    data.min_val = 0;
    data.max_val = 0;
    data.avg_val = 0;

    HANDLE h_min_max = CreateThread(nullptr, 0, min_max_thread, &data, 0, nullptr);
    if (h_min_max == nullptr) {
        std::cout << "Failed to create min_max thread\n";
        return 1;
    }

    HANDLE h_average = CreateThread(nullptr, 0, average_thread, &data, 0, nullptr);
    if (h_average == nullptr) {
        std::cout << "Failed to create average thread\n";
        CloseHandle(h_min_max);
        return 1;
    }

    WaitForSingleObject(h_min_max, INFINITE);
    WaitForSingleObject(h_average, INFINITE);

    CloseHandle(h_min_max);
    CloseHandle(h_average);

    HMODULE h_lib = LoadLibraryA("array_utils.dll");
    if (h_lib == nullptr) {
        std::cout << "Failed to load array_utils.dll\n";
        return 1;
    }

    calc_avg_func_t calc_avg_fn = reinterpret_cast<calc_avg_func_t>(GetProcAddress(h_lib, "calc_average"));
    if (calc_avg_fn == nullptr) {
        std::cout << "Failed to find calc_average in DLL\n";
        FreeLibrary(h_lib);
        return 1;
    }

    int32_t avg_val = calc_avg_fn(arr.data(), size);
    FreeLibrary(h_lib);

    for (int32_t i = 0; i < size; ++i) {
        if (arr[i] == data.min_val || arr[i] == data.max_val) {
            arr[i] = avg_val;
        }
    }

    std::cout << "Modified array: ";
    for (int32_t i = 0; i < size; ++i) {
        std::cout << arr[i] << " ";
    }
    std::cout << "\n";

    return 0;
}