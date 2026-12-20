#ifndef BB10_BROWSER_STORE_H
#define BB10_BROWSER_STORE_H

#include <stdint.h>

/* Single-threaded, application-private SQLite store. See README before use. */
typedef struct BB10BrowserStore BB10BrowserStore;
typedef enum {
    BB10_STORE_OK = 0, BB10_STORE_INVALID, BB10_STORE_SQL,
    BB10_STORE_UNSUPPORTED_SCHEMA, BB10_STORE_STOPPED
} BB10StoreResult;

/* Strings are UTF-8 and owned by SQLite, valid only during the callback.
 * The callback must not call any function on this store. Return 0 to stop. */
typedef int (*BB10StoreEntry)(void *user, const char *url, const char *title,
                             int64_t timestamp_ms);

/* On failure *out is NULL. Database belongs exclusively to this application. */
BB10StoreResult bb10_store_open(const char *path, BB10BrowserStore **out);
void bb10_store_close(BB10BrowserStore *store);

/* URL must be a normalized http(s) URL with an authority and no userinfo.
 * Timestamp is non-negative UTC milliseconds, supplied by the host. */
BB10StoreResult bb10_store_bookmark_put(BB10BrowserStore *, const char *url,
                                        const char *title, int64_t timestamp_ms);
BB10StoreResult bb10_store_bookmark_remove(BB10BrowserStore *, const char *url);
BB10StoreResult bb10_store_visit(BB10BrowserStore *, const char *url,
                                  const char *title, int64_t timestamp_ms,
                                  int is_private);
BB10StoreResult bb10_store_list_bookmarks(BB10BrowserStore *, unsigned limit,
                                          BB10StoreEntry, void *user);
BB10StoreResult bb10_store_list_visits(BB10BrowserStore *, unsigned limit,
                                       BB10StoreEntry, void *user);
/* Stable identity for a displayed bookmark or individual visit. Include URL
 * and time when removing because SQLite may reuse a deleted rowid. */
typedef struct { int64_t id; const char *url; int64_t timestamp_ms; } BB10StoreItem;
typedef int (*BB10StoreRecord)(void *, const BB10StoreItem *, const char *title);
BB10StoreResult bb10_store_list_records(BB10BrowserStore *, int bookmarks, unsigned limit,
                                       BB10StoreRecord, void *user);
BB10StoreResult bb10_store_remove_records(BB10BrowserStore *, int bookmarks,
                                          const BB10StoreItem *items, unsigned count);
/* removed[i] is meaningful after a successful commit; stale identities report zero. */
BB10StoreResult bb10_store_remove_reporting(BB10BrowserStore *, int bookmarks,
                                           const BB10StoreItem *, unsigned count, unsigned char *removed);
typedef struct { const char *url, *title; int64_t timestamp_ms; } BB10RestoreVisit;
BB10StoreResult bb10_store_restore_visits(BB10BrowserStore *, const BB10RestoreVisit *, unsigned count);
/* Deletes all history entries matching this exact normalized URL, including
 * query and fragment. Bookmarks and other URLs are not changed. */
BB10StoreResult bb10_store_remove_visits(BB10BrowserStore *, const char *url);
BB10StoreResult bb10_store_clear_visits(BB10BrowserStore *);

#endif
