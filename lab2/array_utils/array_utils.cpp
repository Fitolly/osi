#include "pch.h"
#include "array_utils.h"

int32_t calc_average(const int32_t* arr, int32_t size) {
    if (arr == nullptr || size <= 0) {
        return 0;
    }

    int64_t sum = 0;
    for (int32_t i = 0; i < size; ++i) {
        sum += arr[i];
    }

    return static_cast<int32_t>(sum / size);
}