/* Capture the SDK macros before undefining them so C++ member names stay usable. */
#pragma once
#include_next <sys/types.h>
#if defined(__cplusplus) && __cplusplus >= 201103L && defined(major) && defined(minor)
static constexpr int (major)(dev_t dev) { return major(dev); }
static constexpr int (minor)(dev_t dev) { return minor(dev); }
#undef major
#undef minor
#endif
