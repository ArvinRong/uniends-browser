#include "browser-library.h"
#include <stdlib.h>
#include <string.h>

typedef struct { char *url, *title; int64_t timestamp_ms; } BB10LibraryRow;
struct BB10LibrarySnapshot { BB10LibraryKind kind; size_t count, capacity; BB10LibraryRow *rows; };
struct BB10LibraryView {
    uint64_t lifetime, next_ticket, ticket; BB10LibraryKind kind; BB10LibraryState state;
    BB10LibraryResult error; BB10StoreResult store_error; BB10LibrarySnapshot *snapshot;
};
typedef struct { BB10LibrarySnapshot *snapshot; BB10LibraryResult error; } Collector;

static int valid_kind(BB10LibraryKind kind)
{ return kind == BB10_LIBRARY_BOOKMARKS || kind == BB10_LIBRARY_HISTORY; }
static int bounded_length(const char *s, size_t maximum, size_t *length)
{
    size_t n = 0;
    while (n <= maximum && s[n]) ++n;
    if (n > maximum) return 0;
    *length = n; return 1;
}
static char *copy_string(const char *s, size_t length)
{
    char *copy = (char *)malloc(length + 1);
    if (copy) memcpy(copy, s, length + 1);
    return copy;
}
void bb10_library_snapshot_free(BB10LibrarySnapshot *snapshot)
{
    size_t i;
    if (!snapshot) return;
    for (i = 0; i < snapshot->count; ++i) {
        free(snapshot->rows[i].url); free(snapshot->rows[i].title);
    }
    free(snapshot->rows); free(snapshot);
}
static int collect_row(void *user, const char *url, const char *title, int64_t when)
{
    Collector *collector = (Collector *)user; BB10LibraryRow *row; size_t url_length, title_length;
    if (collector->snapshot->count >= collector->snapshot->capacity) return 0;
    if (!bounded_length(url, 8192, &url_length) || !bounded_length(title, 4096, &title_length)) {
        collector->error = BB10_LIBRARY_STORE_ERROR; return 0;
    }
    row = &collector->snapshot->rows[collector->snapshot->count];
    row->url = copy_string(url, url_length); row->title = copy_string(title, title_length);
    if (!row->url || !row->title) {
        free(row->url); free(row->title); row->url = 0; row->title = 0;
        collector->error = BB10_LIBRARY_NO_MEMORY; return 0;
    }
    row->timestamp_ms = when; ++collector->snapshot->count; return 1;
}
BB10LibraryResult bb10_library_snapshot_load(BB10BrowserStore *store, BB10LibraryKind kind,
    unsigned limit, BB10LibrarySnapshot **out, BB10StoreResult *store_error)
{
    BB10LibrarySnapshot *snapshot; BB10StoreResult result; Collector collector;
    if (store_error) *store_error = BB10_STORE_OK;
    if (!out) return BB10_LIBRARY_INVALID;
    *out = 0;
    if (!store || !valid_kind(kind) || !limit || limit > 500) return BB10_LIBRARY_INVALID;
    snapshot = (BB10LibrarySnapshot *)calloc(1, sizeof(*snapshot));
    if (!snapshot) return BB10_LIBRARY_NO_MEMORY;
    snapshot->rows = (BB10LibraryRow *)calloc(limit, sizeof(*snapshot->rows));
    if (!snapshot->rows) { free(snapshot); return BB10_LIBRARY_NO_MEMORY; }
    snapshot->kind = kind; snapshot->capacity = limit;
    collector.snapshot = snapshot; collector.error = BB10_LIBRARY_OK;
    result = kind == BB10_LIBRARY_BOOKMARKS
        ? bb10_store_list_bookmarks(store, limit, collect_row, &collector)
        : bb10_store_list_visits(store, limit, collect_row, &collector);
    if (result != BB10_STORE_OK) {
        bb10_library_snapshot_free(snapshot);
        if (collector.error == BB10_LIBRARY_NO_MEMORY) return BB10_LIBRARY_NO_MEMORY;
        if (collector.error == BB10_LIBRARY_STORE_ERROR) {
            if (store_error) *store_error = BB10_STORE_SQL;
            return BB10_LIBRARY_STORE_ERROR;
        }
        if (store_error) *store_error = result;
        return BB10_LIBRARY_STORE_ERROR;
    }
    *out = snapshot; return BB10_LIBRARY_OK;
}
BB10LibraryView *bb10_library_view_new(uint64_t lifetime)
{
    BB10LibraryView *view;
    if (!lifetime) return 0;
    view = (BB10LibraryView *)calloc(1, sizeof(*view));
    if (view) view->lifetime = lifetime;
    return view;
}
void bb10_library_view_free(BB10LibraryView *view)
{ if (view) { bb10_library_snapshot_free(view->snapshot); free(view); } }
uint64_t bb10_library_view_begin(BB10LibraryView *view, BB10LibraryKind kind)
{
    if (!view || !valid_kind(kind) || view->next_ticket == UINT64_MAX) return 0;
    bb10_library_snapshot_free(view->snapshot); view->snapshot = 0;
    view->ticket = ++view->next_ticket; view->kind = kind; view->state = BB10_LIBRARY_LOADING;
    view->error = BB10_LIBRARY_OK; view->store_error = BB10_STORE_OK;
    return view->ticket;
}
void bb10_library_view_close(BB10LibraryView *view)
{
    if (!view) return;
    bb10_library_snapshot_free(view->snapshot); view->snapshot = 0;
    view->ticket = 0; view->state = BB10_LIBRARY_CLOSED;
    view->error = BB10_LIBRARY_OK; view->store_error = BB10_STORE_OK;
}
BB10LibraryState bb10_library_view_state(const BB10LibraryView *view)
{ return view ? view->state : BB10_LIBRARY_CLOSED; }
BB10LibraryResult bb10_library_view_error(const BB10LibraryView *view, BB10StoreResult *store_error)
{
    if (store_error) *store_error = view ? view->store_error : BB10_STORE_OK;
    return view ? view->error : BB10_LIBRARY_INVALID;
}
size_t bb10_library_view_count(const BB10LibraryView *view)
{ return view && view->state == BB10_LIBRARY_READY ? view->snapshot->count : 0; }
BB10LibraryResult bb10_library_view_complete(BB10LibraryView *view, uint64_t lifetime,
    uint64_t ticket, BB10LibraryKind kind, BB10LibraryResult result,
    BB10StoreResult store_error, BB10LibrarySnapshot *snapshot)
{
    if (!view || !lifetime || view->lifetime != lifetime || !ticket ||
        view->ticket != ticket || view->state != BB10_LIBRARY_LOADING) {
        bb10_library_snapshot_free(snapshot); return BB10_LIBRARY_STALE;
    }
    if (view->kind != kind || (result == BB10_LIBRARY_OK && (!snapshot || snapshot->kind != kind || store_error != BB10_STORE_OK)) ||
        (result != BB10_LIBRARY_OK && (snapshot || (result != BB10_LIBRARY_NO_MEMORY &&
         result != BB10_LIBRARY_STORE_ERROR && result != BB10_LIBRARY_INVALID))) ||
        (result == BB10_LIBRARY_STORE_ERROR && store_error == BB10_STORE_OK)) {
        bb10_library_snapshot_free(snapshot); view->state = BB10_LIBRARY_ERROR;
        view->error = BB10_LIBRARY_INVALID; view->store_error = BB10_STORE_OK; return BB10_LIBRARY_INVALID;
    }
    if (result != BB10_LIBRARY_OK) {
        view->state = BB10_LIBRARY_ERROR; view->error = result;
        view->store_error = result == BB10_LIBRARY_STORE_ERROR ? store_error : BB10_STORE_OK;
        return result;
    }
    view->snapshot = snapshot; view->state = BB10_LIBRARY_READY; return BB10_LIBRARY_OK;
}
BB10LibraryResult bb10_library_view_copy_row(const BB10LibraryView *view, uint64_t lifetime,
    uint64_t ticket, size_t index, char *url, size_t url_size, char *title, size_t title_size,
    int64_t *timestamp_ms, BB10LibraryKind *kind)
{
    const BB10LibraryRow *row; size_t url_length, title_length;
    if (url && url_size) url[0] = '\0';
    if (title && title_size) title[0] = '\0';
    if (timestamp_ms) *timestamp_ms = 0;
    if (kind) *kind = 0;
    if (!url || !url_size || !title || !title_size || url == title || !timestamp_ms || !kind)
        return BB10_LIBRARY_INVALID;
    if (!view || !lifetime || view->lifetime != lifetime || !ticket || view->ticket != ticket ||
        view->state != BB10_LIBRARY_READY) return BB10_LIBRARY_STALE;
    if (index >= view->snapshot->count) return BB10_LIBRARY_INVALID;
    row = &view->snapshot->rows[index]; url_length = strlen(row->url); title_length = strlen(row->title);
    if (url_length >= url_size || title_length >= title_size) return BB10_LIBRARY_BUFFER_SMALL;
    memcpy(url, row->url, url_length + 1); memcpy(title, row->title, title_length + 1);
    *timestamp_ms = row->timestamp_ms; *kind = view->kind; return BB10_LIBRARY_OK;
}
