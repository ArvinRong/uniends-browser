#ifndef BB10_BROWSER_LIBRARY_H
#define BB10_BROWSER_LIBRARY_H

#include "browser-store.h"
#include <stddef.h>
#include <stdint.h>

/* Isolated list/presentation contract. A worker loads snapshots using its
 * own single-threaded store; one UI owner manages its view. No functions are
 * internally synchronized and this module never records a navigation. */
typedef enum { BB10_LIBRARY_BOOKMARKS = 1, BB10_LIBRARY_HISTORY = 2 } BB10LibraryKind;
typedef enum {
    BB10_LIBRARY_OK = 0, BB10_LIBRARY_INVALID, BB10_LIBRARY_NO_MEMORY,
    BB10_LIBRARY_STORE_ERROR, BB10_LIBRARY_STALE, BB10_LIBRARY_BUFFER_SMALL
} BB10LibraryResult;
typedef enum { BB10_LIBRARY_CLOSED, BB10_LIBRARY_LOADING, BB10_LIBRARY_READY,
               BB10_LIBRARY_ERROR } BB10LibraryState;
typedef struct BB10LibrarySnapshot BB10LibrarySnapshot;
typedef struct BB10LibraryView BB10LibraryView;

/* Copies SQLite's transient callback data; success transfers a snapshot to
 * the caller, failure sets *out to NULL. store_error is filled when supplied.
 * Execute on the store's owner thread; do not share that handle with UI. */
BB10LibraryResult bb10_library_snapshot_load(BB10BrowserStore *, BB10LibraryKind,
    unsigned limit, BB10LibrarySnapshot **out, BB10StoreResult *store_error);
void bb10_library_snapshot_free(BB10LibrarySnapshot *);

/* The host supplies a nonzero view lifetime never reused in this process;
 * it must deliver a reply only to a live owner, never a freed pointer. */
BB10LibraryView *bb10_library_view_new(uint64_t lifetime);
void bb10_library_view_free(BB10LibraryView *);
/* A new nonzero ticket invalidates prior requests and clears prior rows.
 * 0 signals invalid arguments or ticket exhaustion without changing state. */
uint64_t bb10_library_view_begin(BB10LibraryView *, BB10LibraryKind);
void bb10_library_view_close(BB10LibraryView *);
BB10LibraryState bb10_library_view_state(const BB10LibraryView *);
BB10LibraryResult bb10_library_view_error(const BB10LibraryView *, BB10StoreResult *);
size_t bb10_library_view_count(const BB10LibraryView *);
/* Always takes ownership of snapshot, including stale/invalid completions.
 * Apply on the view owner thread after transferring worker result ownership.
 * A stale reply cannot replace a newer page or reopen a closed one. */
BB10LibraryResult bb10_library_view_complete(BB10LibraryView *, uint64_t lifetime, uint64_t ticket,
    BB10LibraryKind, BB10LibraryResult load_result, BB10StoreResult store_error,
    BB10LibrarySnapshot *snapshot);
/* Copies complete UTF-8 fields into distinct, nonoverlapping caller buffers,
 * never returns SQLite or
 * view-owned pointers. A ticket from an old view cannot select current rows.
 * Buffers include space for NUL; if either is small both are set empty. */
BB10LibraryResult bb10_library_view_copy_row(const BB10LibraryView *, uint64_t lifetime, uint64_t ticket,
    size_t index, char *url, size_t url_size, char *title, size_t title_size,
    int64_t *timestamp_ms, BB10LibraryKind *kind);

#endif
