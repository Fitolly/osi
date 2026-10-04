#pragma once

#include <cstdint>

#ifdef ARRAYUTILS_EXPORTS
#define ARRAYUTILS_API __declspec(dllexport)
#else
#define ARRAYUTILS_API __declspec(dllimport)
#endif

extern "C" ARRAYUTILS_API void replace_min_max(int32_t* arr, int32_t size, int32_t min_val, int32_t max_val, int32_t avg_val);