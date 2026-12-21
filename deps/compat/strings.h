/* The SDK inline helpers need C declarations even on the string.h -> strings.h path. */
#pragma once
#ifdef __cplusplus
#include_next <string.h>
#endif
#include_next <strings.h>
