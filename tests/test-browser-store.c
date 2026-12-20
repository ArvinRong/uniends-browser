#include "browser-store.h"
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
struct Rows { unsigned n; char first[256]; int64_t when; int stop; };
static int collect(void *opaque, const char *url, const char *title, int64_t when)
{
    struct Rows *rows = (struct Rows *)opaque;
    (void)title;
    if (!rows->n) { snprintf(rows->first, sizeof(rows->first), "%s", url); rows->when = when; }
    ++rows->n;
    return !rows->stop;
}
struct Records { unsigned n; BB10StoreItem values[9]; char urls[9][256]; };
static int collect_record(void *opaque, const BB10StoreItem *item, const char *title)
{
    struct Records *records = (struct Records *)opaque;
    unsigned n = records->n++;
    (void)title;
    if (n >= 9) return 0;
    records->values[n] = *item;
    snprintf(records->urls[n], sizeof(records->urls[n]), "%s", item->url);
    records->values[n].url = records->urls[n];
    return 1;
}

static int home_and_batch(void)
{
    BB10BrowserStore *s = 0;
    struct Records records = {0}, after = {0}, marks = {0};
    unsigned i;
    CHECK(bb10_store_open(":memory:", &s) == BB10_STORE_OK);
    for (i = 0; i < 12; ++i)
        CHECK(bb10_store_visit(s, "https://example.com/repeated", "visit", i / 2, 0) == BB10_STORE_OK);
    CHECK(bb10_store_visit(s, "https://example.com/private", "private", 20, 1) == BB10_STORE_OK);
    CHECK(bb10_store_list_records(s, 0, 9, collect_record, &records) == BB10_STORE_OK);
    CHECK(records.n == 9 && records.values[0].id == 12 && records.values[8].id == 4);
    CHECK(bb10_store_remove_records(s, 0, records.values, 2) == BB10_STORE_OK);
    CHECK(bb10_store_list_records(s, 0, 9, collect_record, &after) == BB10_STORE_OK);
    CHECK(after.n == 9 && after.values[0].id == 10 && after.values[8].id == 2);
    CHECK(bb10_store_bookmark_put(s, "https://example.com/a", "A", 1) == BB10_STORE_OK);
    CHECK(bb10_store_bookmark_put(s, "https://example.com/b", "B", 1) == BB10_STORE_OK);
    CHECK(bb10_store_list_records(s, 1, 9, collect_record, &marks) == BB10_STORE_OK && marks.n == 2);
    CHECK(bb10_store_bookmark_put(s, "https://example.com/b", "replaced", 9) == BB10_STORE_OK);
    CHECK(bb10_store_remove_records(s, 1, marks.values, marks.n) == BB10_STORE_OK);
    marks.n=0;
    CHECK(bb10_store_list_records(s, 1, 9, collect_record, &marks) == BB10_STORE_OK && marks.n == 1);
    CHECK(!strcmp(marks.values[0].url,"https://example.com/b") && marks.values[0].timestamp_ms == 9);
    bb10_store_close(s);return 0;
}

static int execute(const char *path, const char *sql)
{
    sqlite3 *db = 0; int rc = sqlite3_open(path, &db);
    if (rc == SQLITE_OK) rc = sqlite3_exec(db, sql, 0, 0, 0);
    if (db) sqlite3_close(db);
    return rc == SQLITE_OK;
}
static int scalar(const char *path, const char *sql, int *value)
{
    sqlite3 *db = 0; sqlite3_stmt *stmt = 0; int rc, ok = 0;
    rc = sqlite3_open(path, &db);
    if (rc == SQLITE_OK) rc = sqlite3_prepare_v2(db, sql, -1, &stmt, 0);
    if (rc == SQLITE_OK && sqlite3_step(stmt) == SQLITE_ROW) {
        *value = sqlite3_column_int(stmt, 0); ok = 1;
    }
    sqlite3_finalize(stmt);
    if (db) sqlite3_close(db);
    return ok;
}
int main(int argc, char **argv)
{
    BB10BrowserStore *s = 0; struct Rows rows; unsigned i; char url[100];
    sqlite3 *lock = 0; int count = -1;
    CHECK(argc == 6);
    CHECK(!home_and_batch());
    CHECK(bb10_store_open(argv[1], &s) == BB10_STORE_OK);
    CHECK(bb10_store_bookmark_put(s, "https://example.com/a?q=1", "示例 'title'", 11) == BB10_STORE_OK);
    CHECK(bb10_store_bookmark_put(s, "https://example.com/a?q=1", "updated", 12) == BB10_STORE_OK);
    CHECK(bb10_store_bookmark_put(s, "https://example.com/b", "b", 10) == BB10_STORE_OK);
    CHECK(bb10_store_bookmark_put(s, "https://user:pass@example.com/", "", 1) == BB10_STORE_INVALID);
    CHECK(bb10_store_bookmark_put(s, "javascript:alert(1)", "", 1) == BB10_STORE_INVALID);
    CHECK(bb10_store_bookmark_put(s, "https://example.com/white space", "", 1) == BB10_STORE_INVALID);
    CHECK(bb10_store_bookmark_put(s, "https://:123/", "", 1) == BB10_STORE_INVALID);
    CHECK(bb10_store_bookmark_put(s, "https://example.com/", "\xc0\x80", 1) == BB10_STORE_INVALID);
    CHECK(bb10_store_bookmark_put(s, "https://example.com/", "\xed\xa0\x80", 1) == BB10_STORE_INVALID);
    CHECK(bb10_store_bookmark_put(s, "https://example.com/", "", -1) == BB10_STORE_INVALID);
    CHECK(bb10_store_visit(s, "https://private.example/", "private", 2, 1) == BB10_STORE_OK);
    CHECK(bb10_store_visit(s, "https://example.com/", "normal", 3, 0) == BB10_STORE_OK);
    CHECK(bb10_store_visit(s, "https://example.com/", "again", 4, 0) == BB10_STORE_OK);
    CHECK(bb10_store_visit(s, "https://example.com/?q=keep", "keep", 5, 0) == BB10_STORE_OK);
    CHECK(bb10_store_visit(s, "https://example.com/", "invalid", 3, 2) == BB10_STORE_INVALID);
    bb10_store_close(s); s = 0;
    CHECK(bb10_store_open(argv[1], &s) == BB10_STORE_OK);
    memset(&rows, 0, sizeof(rows));
    CHECK(bb10_store_list_bookmarks(s, 9, collect, &rows) == BB10_STORE_OK && rows.n == 2);
    CHECK(!strcmp(rows.first, "https://example.com/a?q=1") && rows.when == 12);
    memset(&rows, 0, sizeof(rows));
    CHECK(bb10_store_list_visits(s, 9, collect, &rows) == BB10_STORE_OK && rows.n == 3);
    CHECK(!strcmp(rows.first, "https://example.com/?q=keep"));
    CHECK(bb10_store_remove_visits(s, "https://example.com/") == BB10_STORE_OK);
    CHECK(bb10_store_remove_visits(s, "https://example.com/") == BB10_STORE_OK);
    CHECK(bb10_store_remove_visits(s, "javascript:alert(1)") == BB10_STORE_INVALID);
    bb10_store_close(s); s = 0;
    CHECK(bb10_store_open(argv[1], &s) == BB10_STORE_OK);
    memset(&rows, 0, sizeof(rows));
    CHECK(bb10_store_list_visits(s, 9, collect, &rows) == BB10_STORE_OK && rows.n == 1);
    CHECK(!strcmp(rows.first, "https://example.com/?q=keep"));
    memset(&rows, 0, sizeof(rows));
    CHECK(bb10_store_list_bookmarks(s, 9, collect, &rows) == BB10_STORE_OK && rows.n == 2);
    memset(&rows, 0, sizeof(rows)); rows.stop = 1;
    CHECK(bb10_store_list_bookmarks(s, 9, collect, &rows) == BB10_STORE_STOPPED && rows.n == 1);
    CHECK(bb10_store_list_bookmarks(s, 0, collect, &rows) == BB10_STORE_INVALID);
    CHECK(bb10_store_bookmark_remove(s, "https://example.com/b") == BB10_STORE_OK);
    CHECK(bb10_store_clear_visits(s) == BB10_STORE_OK);
    {
        unsigned char removed[2] = {0, 0};
        BB10StoreItem targets[] = {{1,"https://undo.test/",12},{2,"https://stale.test/",12}};
        BB10RestoreVisit undo = {"https://undo.test/","saved",12};
        CHECK(bb10_store_visit(s, targets[0].url, "saved", 12, 0) == BB10_STORE_OK);
        CHECK(bb10_store_remove_reporting(s, 0, targets, 2, removed) == BB10_STORE_OK);
        CHECK(removed[0] && !removed[1]);
        CHECK(bb10_store_visit(s, "https://new.test/", "new", 15, 0) == BB10_STORE_OK);
        CHECK(bb10_store_restore_visits(s, &undo, 1) == BB10_STORE_OK);
        CHECK(scalar(argv[1], "SELECT COUNT(*) FROM visits WHERE title='saved' AND visited_ms=12", &count) && count == 1);
        CHECK(scalar(argv[1], "SELECT COUNT(*) FROM visits", &count) && count == 2);
        CHECK(bb10_store_clear_visits(s) == BB10_STORE_OK);
    }
    for (i = 0; i < 501; ++i) {
        snprintf(url, sizeof(url), "https://example.com/%u", i);
        CHECK(bb10_store_visit(s, url, "", (int64_t)i, 0) == BB10_STORE_OK);
    }
    memset(&rows, 0, sizeof(rows));
    CHECK(bb10_store_list_visits(s, 500, collect, &rows) == BB10_STORE_OK && rows.n == 500);
    CHECK(!strcmp(rows.first, "https://example.com/500") && rows.when == 500);
    /* A failed transaction leaves existing visits intact. */
    CHECK(sqlite3_open(argv[1], &lock) == SQLITE_OK);
    CHECK(sqlite3_exec(lock, "BEGIN EXCLUSIVE", 0, 0, 0) == SQLITE_OK);
    CHECK(bb10_store_visit(s, "https://example.com/locked", "", 999, 0) == BB10_STORE_SQL);
    CHECK(bb10_store_remove_visits(s, "https://example.com/500") == BB10_STORE_SQL);
    CHECK(sqlite3_exec(lock, "ROLLBACK", 0, 0, 0) == SQLITE_OK);
    CHECK(sqlite3_close(lock) == SQLITE_OK);
    memset(&rows, 0, sizeof(rows));
    CHECK(bb10_store_list_visits(s, 500, collect, &rows) == BB10_STORE_OK && rows.n == 500);
    CHECK(!strcmp(rows.first, "https://example.com/500"));
    bb10_store_close(s); s = 0;
    /* sqlite_ is reserved, but sqlitefoo is a legal user table. LIKE
     * 'sqlite_%' would incorrectly treat '_' as a wildcard. */
    CHECK(execute(argv[2], "CREATE TABLE sqlitefoo(secret TEXT); INSERT INTO sqlitefoo VALUES('preserve')"));
    CHECK(bb10_store_open(argv[2], &s) == BB10_STORE_UNSUPPORTED_SCHEMA && !s);
    CHECK(execute(argv[3], "PRAGMA user_version=2"));
    CHECK(bb10_store_open(argv[3], &s) == BB10_STORE_UNSUPPORTED_SCHEMA && !s);
    /* Same version and column names do not make foreign triggers or weak
     * constraints safe to accept. No test writes through a rejected store. */
    CHECK(execute(argv[4],
        "CREATE TABLE bookmarks(url TEXT PRIMARY KEY NOT NULL,title TEXT NOT NULL,updated_ms INTEGER NOT NULL);"
        "CREATE TABLE visits(id INTEGER PRIMARY KEY,url TEXT NOT NULL,title TEXT NOT NULL,visited_ms INTEGER NOT NULL);"
        "CREATE INDEX visits_time ON visits(visited_ms DESC,id DESC);"
        "INSERT INTO bookmarks VALUES('https://preserve.invalid/','keep',1);"
        "CREATE TRIGGER erase_bookmarks AFTER INSERT ON visits BEGIN DELETE FROM bookmarks; END;"
        "PRAGMA user_version=1"));
    CHECK(bb10_store_open(argv[4], &s) == BB10_STORE_UNSUPPORTED_SCHEMA && !s);
    CHECK(scalar(argv[4], "SELECT count(*) FROM bookmarks", &count) && count == 1);
    CHECK(scalar(argv[4], "SELECT count(*) FROM sqlite_master WHERE name='erase_bookmarks'", &count) && count == 1);
    CHECK(execute(argv[5],
        "CREATE TABLE bookmarks(url TEXT,title TEXT,updated_ms INTEGER);"
        "CREATE TABLE visits(id INTEGER,url TEXT,title TEXT,visited_ms INTEGER);"
        "CREATE INDEX visits_time ON visits(visited_ms DESC,id DESC);PRAGMA user_version=1"));
    CHECK(bb10_store_open(argv[5], &s) == BB10_STORE_UNSUPPORTED_SCHEMA && !s);
    CHECK(scalar(argv[5], "SELECT count(*) FROM sqlite_master WHERE type='table'", &count) && count == 2);
    puts("PASS SQLite shell store: persistence, exact history removal, private omission, limits, and schema rejection");
    return 0;
}
