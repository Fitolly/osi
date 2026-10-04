#pragma once

#include <cstdint>

#ifdef ARRAYUTILS_EXPORTS
#define ARRAYUTILS_API __declspec(dllexport)
#else
#define ARRAYUTILS_API __declspec(dllimport)
#endif

extern "C" ARRAYUTILS_API int32_t calc_average(const int32_t* arr, int32_t size);