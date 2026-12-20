#ifndef BB10_CLIPBOARD_H
#define BB10_CLIPBOARD_H

/* Bridge between WebKit's clipboard formats and the BB10 system clipboard
 * (libclipboard: one buffer per MIME type, shared with other apps).
 *
 * Mirrors the BB10 stock WebKit (PasteboardBlackBerry.cpp): a copy writes
 * text/plain and, when available, text/html and the page URL as text/url;
 * reading offers text/plain and text/html. WebKit asks for
 * "text/plain;charset=utf-8", which maps to the system's text/plain.
 *
 * The system calls are injected so the logic can be tested without a
 * device. Single-threaded: use from the WebKit UI process main thread. */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void* context;
    /* set returns >=0 on success; get returns the byte count (0 or
     * negative: none) and a malloc'd buffer freed with free(); present
     * returns >0 when the type exists. The libclipboard adapter must convert:
     * is_clipboard_format_present() returns 0 when PRESENT and -1 otherwise,
     * and get_clipboard_data() returns (unsigned)-1 on error. */
    int (*set)(void* context,const char* type,unsigned size,const char* buffer);
    int (*get)(void* context,const char* type,char** buffer);
    int (*empty)(void* context);
    int (*present)(void* context,const char* type);
    uint64_t (*write_time)(void* context);
} BB10ClipboardBackend;

/* Largest buffer accepted in either direction (bytes). */
#define BB10_CLIPBOARD_MAX_BYTES (16u*1024u*1024u)

typedef struct {
    const BB10ClipboardBackend* backend;
    uint64_t seen_write_time; /* system write time already reflected in WebKit */
    int has_seen;
} BB10Clipboard;

void bb10_clipboard_init(BB10Clipboard*,const BB10ClipboardBackend*);

/* Replace the system clipboard with a copy from the page. text is required
 * (UTF-8); html and url are optional. Returns 1 on success, 0 on failure
 * (invalid arguments, oversized or non-UTF-8 text, or a system error); on a
 * failed write the system clipboard may be left empty. */
int bb10_clipboard_publish(BB10Clipboard*,const char* text,size_t text_length,const char* html,size_t html_length,const char* url);

/* If the system clipboard changed since it was last reflected (another app
 * copied, or this is the first check), fill formats with up to capacity
 * WebKit format names (static strings) and return their count; return -1
 * when nothing changed. A changed but empty clipboard returns 0. */
int bb10_clipboard_poll_formats(BB10Clipboard*,const char** formats,int capacity);

/* Read one WebKit format from the system clipboard. Returns 1 and a
 * malloc'd, NUL-terminated buffer the caller frees with free() (length
 * excludes the NUL), or 0 when the format is unknown, absent, empty,
 * oversized or not valid UTF-8. Trailing NULs written by other apps are
 * not part of the data. */
int bb10_clipboard_read(BB10Clipboard*,const char* format,char** data,size_t* length);

/* System type for a WebKit format name, or NULL if unsupported. */
const char* bb10_clipboard_system_type(const char* format);

#ifdef __cplusplus
}
#endif

#endif
