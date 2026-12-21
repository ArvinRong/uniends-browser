/* The target exports both C functions but omits their C++ declarations. */
#pragma once
#include_next <wchar.h>
#ifdef __cplusplus
extern "C" float wcstof(const wchar_t*, wchar_t**);
extern "C" long double wcstold(const wchar_t*, wchar_t**);
#endif
