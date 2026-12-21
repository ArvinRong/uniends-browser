/* Restore the caller's packing and leave libc++ free to declare its overloads. */
#pragma once
#pragma pack(push)
#include_next <math.h>
#pragma pack(pop)
#ifdef __cplusplus
#undef sin
#undef sinf
#undef sinl
#undef cos
#undef cosf
#undef cosl
#undef sinh
#undef sinhf
#undef sinhl
#undef cosh
#undef coshf
#undef coshl
#undef log
#undef logf
#undef logl
#undef log10
#undef log10f
#undef log10l
#undef log2
#undef log2f
#undef log2l
#endif
