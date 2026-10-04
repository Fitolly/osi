#include "pch.h"
#include "array_utils.h"

void replace_min_max(int32_t* arr, int32_t size, int32_t min_val, int32_t max_val, int32_t avg_val) {
    if (arr == nullptr || size <= 0) {
        return;
    }

    for (int32_t i = 0; i < size; ++i) {
        if (arr[i] == min_val || arr[i] == max_val) {
            arr[i] = avg_val;
        }
    }
}