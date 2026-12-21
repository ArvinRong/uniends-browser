/* Keep QNX C declarations global. libc++ supplies its own std wrappers. */
#pragma once
#include_next <sys/cdefs.h>
#ifdef __cplusplus
#undef _STD_USING
#define _GLOBAL_USING 1
#undef _CSTD
#undef _C_STD_BEGIN
#undef _C_STD_END
#define _CSTD ::
#define _C_STD_BEGIN
#define _C_STD_END
#undef _STD
#undef _STD_BEGIN
#undef _STD_END
#define _STD ::
#define _STD_BEGIN
#define _STD_END
#define _HAS_C9X 1
#define _HAS_GENERIC_TEMPLATES 0
#endif
