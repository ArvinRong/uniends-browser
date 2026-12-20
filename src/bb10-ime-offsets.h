#ifndef BB10_IME_OFFSETS_H
#define BB10_IME_OFFSETS_H
#include <glib.h>

/* Convert boundaries in one validated UTF-8 string. UTF-16 counts code
 * units, scalar counts Unicode code points, and byte counts UTF-8 bytes.
 * Boundaries inside an encoded character or surrogate pair are rejected. */
gboolean bb10_ime_byte_to_offsets(const char* text, gsize bytes, gsize byte,
                                  gsize* scalar, gsize* utf16);
gboolean bb10_ime_utf16_to_byte(const char* text, gsize bytes, gsize utf16,
                                gsize* byte);
gboolean bb10_ime_scalar_to_byte(const char* text, gsize bytes, gsize scalar,
                                 gsize* byte);
#endif
