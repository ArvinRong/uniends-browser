#include "browser-library.h"
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>

int bb10_test_library_failure_line;
#define CHECK(x) do { if (!(x)) { bb10_test_library_failure_line = __LINE__; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
int bb10_test_browser_library(const char *database_path)
{
    BB10BrowserStore *store = 0; BB10LibrarySnapshot *first = 0, *second = 0;
    BB10LibraryView *view; BB10StoreResult store_error; BB10LibraryKind kind;
    uint64_t one, two, three; int64_t time; char url[200], title[200], small[2];
    sqlite3 *lock = 0;
    bb10_test_library_failure_line = 0;
    CHECK(database_path && *database_path);
    CHECK(bb10_store_open(database_path, &store) == BB10_STORE_OK);
    CHECK(bb10_store_bookmark_put(store, "https://bookmark.invalid/", "书签", 10) == BB10_STORE_OK);
    CHECK(bb10_store_visit(store, "https://site.invalid/?q=one", "First", 20, 0) == BB10_STORE_OK);
    CHECK(bb10_store_visit(store, "https://site.invalid/?q=one", "Again", 21, 0) == BB10_STORE_OK);
    CHECK(bb10_store_visit(store, "https://site.invalid/?q=two", "Different", 22, 0) == BB10_STORE_OK);
    CHECK(bb10_store_visit(store, "https://private.invalid/", "Private", 23, 1) == BB10_STORE_OK);

    CHECK(!bb10_library_view_new(0));
    view = bb10_library_view_new(71); CHECK(view);
    CHECK(bb10_library_view_state(view) == BB10_LIBRARY_CLOSED);
    one = bb10_library_view_begin(view, BB10_LIBRARY_BOOKMARKS); CHECK(one);
    CHECK(bb10_library_snapshot_load(store, BB10_LIBRARY_BOOKMARKS, 9, &first, &store_error) == BB10_LIBRARY_OK);
    CHECK(bb10_library_view_complete(view, 71, one, BB10_LIBRARY_BOOKMARKS,
        BB10_LIBRARY_OK, BB10_STORE_OK, first) == BB10_LIBRARY_OK);
    first = 0;
    CHECK(bb10_library_view_copy_row(view, 71, one, 0, url, sizeof(url), title, sizeof(title), &time, &kind) == BB10_LIBRARY_OK);
    CHECK(!strcmp(url, "https://bookmark.invalid/") && !strcmp(title, "书签") && time == 10 && kind == BB10_LIBRARY_BOOKMARKS);
    one = bb10_library_view_begin(view, BB10_LIBRARY_BOOKMARKS); CHECK(one);
    CHECK(bb10_library_snapshot_load(store, BB10_LIBRARY_BOOKMARKS, 9, &first, &store_error) == BB10_LIBRARY_OK);
    two = bb10_library_view_begin(view, BB10_LIBRARY_HISTORY); CHECK(two > one);
    CHECK(bb10_library_snapshot_load(store, BB10_LIBRARY_HISTORY, 9, &second, &store_error) == BB10_LIBRARY_OK);
    CHECK(bb10_library_view_complete(view, 71, one, BB10_LIBRARY_BOOKMARKS,
        BB10_LIBRARY_OK, BB10_STORE_OK, first) == BB10_LIBRARY_STALE);
    first = 0; CHECK(bb10_library_view_state(view) == BB10_LIBRARY_LOADING);
    CHECK(bb10_library_view_complete(view, 71, two, BB10_LIBRARY_HISTORY,
        BB10_LIBRARY_OK, BB10_STORE_OK, second) == BB10_LIBRARY_OK);
    second = 0; CHECK(bb10_library_view_count(view) == 3);
    CHECK(bb10_library_view_copy_row(view, 72, two, 0, url, sizeof(url), title, sizeof(title), &time, &kind) == BB10_LIBRARY_STALE);
    CHECK(bb10_library_view_copy_row(view, 71, one, 0, url, sizeof(url), title, sizeof(title), &time, &kind) == BB10_LIBRARY_STALE);
    CHECK(bb10_library_view_copy_row(view, 71, two, 0, small, sizeof(small), title, sizeof(title), &time, &kind) == BB10_LIBRARY_BUFFER_SMALL);
    CHECK(!small[0] && !title[0]);
    CHECK(bb10_library_view_copy_row(view, 71, two, 0, url, sizeof(url), title, sizeof(title), &time, &kind) == BB10_LIBRARY_OK);
    CHECK(!strcmp(url, "https://site.invalid/?q=two") && !strcmp(title, "Different") && time == 22 && kind == BB10_LIBRARY_HISTORY);
    CHECK(bb10_library_view_copy_row(view, 71, two, 1, url, sizeof(url), title, sizeof(title), &time, &kind) == BB10_LIBRARY_OK);
    CHECK(!strcmp(url, "https://site.invalid/?q=one") && !strcmp(title, "Again") && time == 21);
    /* A copied action survives view close/reentrant signal delivery. Delete
     * deliberately applies to every visit with that exact URL. */
    bb10_library_view_close(view);
    CHECK(!strcmp(url, "https://site.invalid/?q=one"));
    CHECK(bb10_store_remove_visits(store, url) == BB10_STORE_OK);
    three = bb10_library_view_begin(view, BB10_LIBRARY_HISTORY); CHECK(three > two);
    CHECK(bb10_library_snapshot_load(store, BB10_LIBRARY_HISTORY, 9, &second, &store_error) == BB10_LIBRARY_OK);
    CHECK(bb10_library_view_complete(view, 71, three, BB10_LIBRARY_HISTORY,
        BB10_LIBRARY_OK, BB10_STORE_OK, second) == BB10_LIBRARY_OK);
    second = 0; CHECK(bb10_library_view_count(view) == 1);
    CHECK(bb10_library_view_copy_row(view, 71, three, 0, url, sizeof(url), title, sizeof(title), &time, &kind) == BB10_LIBRARY_OK);
    CHECK(!strcmp(url, "https://site.invalid/?q=two"));
    CHECK(bb10_library_view_copy_row(view, 71, three, 1, url, sizeof(url), title, sizeof(title), &time, &kind) == BB10_LIBRARY_INVALID);

    CHECK(bb10_store_clear_visits(store) == BB10_STORE_OK);
    one = bb10_library_view_begin(view, BB10_LIBRARY_HISTORY); CHECK(one > three);
    CHECK(bb10_library_snapshot_load(store, BB10_LIBRARY_HISTORY, 9, &first, &store_error) == BB10_LIBRARY_OK);
    CHECK(bb10_library_view_complete(view, 71, one, BB10_LIBRARY_HISTORY,
        BB10_LIBRARY_OK, BB10_STORE_OK, first) == BB10_LIBRARY_OK);
    first = 0; CHECK(bb10_library_view_state(view) == BB10_LIBRARY_READY && bb10_library_view_count(view) == 0);

    one = bb10_library_view_begin(view, BB10_LIBRARY_BOOKMARKS); CHECK(one > three);
    CHECK(bb10_library_snapshot_load(store, BB10_LIBRARY_BOOKMARKS, 9, &first, &store_error) == BB10_LIBRARY_OK);
    CHECK(bb10_library_view_complete(view, 72, one, BB10_LIBRARY_BOOKMARKS,
        BB10_LIBRARY_OK, BB10_STORE_OK, first) == BB10_LIBRARY_STALE);
    first = 0; CHECK(bb10_library_view_state(view) == BB10_LIBRARY_LOADING);
    CHECK(bb10_library_snapshot_load(store, BB10_LIBRARY_BOOKMARKS, 9, &first, &store_error) == BB10_LIBRARY_OK);
    bb10_library_view_close(view);
    CHECK(bb10_library_view_complete(view, 71, one, BB10_LIBRARY_BOOKMARKS,
        BB10_LIBRARY_OK, BB10_STORE_OK, first) == BB10_LIBRARY_STALE);
    first = 0; CHECK(bb10_library_view_state(view) == BB10_LIBRARY_CLOSED);

    one = bb10_library_view_begin(view, BB10_LIBRARY_BOOKMARKS); CHECK(one);
    CHECK(bb10_library_snapshot_load(store, BB10_LIBRARY_HISTORY, 9, &first, &store_error) == BB10_LIBRARY_OK);
    CHECK(bb10_library_view_complete(view, 71, one, BB10_LIBRARY_BOOKMARKS,
        BB10_LIBRARY_OK, BB10_STORE_OK, first) == BB10_LIBRARY_INVALID);
    first = 0; CHECK(bb10_library_view_state(view) == BB10_LIBRARY_ERROR);
    CHECK(bb10_library_view_error(view, &store_error) == BB10_LIBRARY_INVALID);

    one = bb10_library_view_begin(view, BB10_LIBRARY_BOOKMARKS); CHECK(one);
    CHECK(sqlite3_open(database_path, &lock) == SQLITE_OK);
    CHECK(sqlite3_exec(lock, "BEGIN EXCLUSIVE", 0, 0, 0) == SQLITE_OK);
    CHECK(bb10_library_snapshot_load(store, BB10_LIBRARY_BOOKMARKS, 9, &first, &store_error) == BB10_LIBRARY_STORE_ERROR);
    CHECK(!first && store_error == BB10_STORE_SQL);
    CHECK(bb10_library_view_complete(view, 71, one, BB10_LIBRARY_BOOKMARKS,
        BB10_LIBRARY_STORE_ERROR, store_error, 0) == BB10_LIBRARY_STORE_ERROR);
    CHECK(bb10_library_view_state(view) == BB10_LIBRARY_ERROR);
    CHECK(bb10_library_view_error(view, &store_error) == BB10_LIBRARY_STORE_ERROR && store_error == BB10_STORE_SQL);
    CHECK(sqlite3_exec(lock, "ROLLBACK", 0, 0, 0) == SQLITE_OK && sqlite3_close(lock) == SQLITE_OK);
    /* An external writer could violate limits. Never copy an unbounded field
     * into UI state or expose a partially collected snapshot. */
    CHECK(sqlite3_open(database_path, &lock) == SQLITE_OK);
    CHECK(sqlite3_exec(lock, "INSERT INTO bookmarks VALUES('https://long.invalid/',hex(zeroblob(3000)),99)", 0, 0, 0) == SQLITE_OK);
    CHECK(sqlite3_close(lock) == SQLITE_OK);
    CHECK(bb10_library_snapshot_load(store, BB10_LIBRARY_BOOKMARKS, 9, &first, &store_error) == BB10_LIBRARY_STORE_ERROR);
    CHECK(!first && store_error == BB10_STORE_SQL);
    bb10_library_view_free(view); bb10_store_close(store);
    puts("PASS library snapshots: ordering, stale replies, copied actions, exact history removal and store failure");
    return 0;
}
#ifndef BB10_LIBRARY_TEST_EMBEDDED
int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    return bb10_test_browser_library(argv[1]);
}
#endif
