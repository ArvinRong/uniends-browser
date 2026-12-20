#ifndef BB10_ADDRESS_INPUT_H
#define BB10_ADDRESS_INPUT_H

/* Decide what text typed into the address bar means: a web address to open
 * or a search query, and produce the URL to load.
 *
 * Rules (UTF-8 input, surrounding whitespace ignored):
 * - "http://..." or "https://..." is opened as typed.
 * - Any other "scheme:" (javascript:, data:, file:, about:, ...) is never
 *   opened from the address bar; it is searched for as text.
 * - Text containing whitespace is a search.
 * - localhost, an IPv4 address or a bracketed IPv6 address (optionally with
 *   port and path) is opened with http://.
 * - Text whose host part looks like a domain name (labels separated by dots,
 *   last label at least two letters, or non-ASCII for IDN) is opened with
 *   https://.
 * - Everything else is a search.
 *
 * The caller must still parse and validate the result with a real URL
 * parser before loading it. Pure function; no I/O. */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BB10_ADDRESS_NONE = 0,   /* empty input or output buffer too small */
    BB10_ADDRESS_URL = 1,
    BB10_ADDRESS_SEARCH = 2
} BB10AddressKind;

/* search_template must contain exactly one "%s", replaced by the
 * percent-encoded query (for example "https://www.bing.com/search?q=%s").
 * With a NULL template, input that is not an address yields NONE. */
BB10AddressKind bb10_address_resolve(const char* input,const char* search_template,char* url,size_t url_size);

#ifdef __cplusplus
}
#endif

#endif
