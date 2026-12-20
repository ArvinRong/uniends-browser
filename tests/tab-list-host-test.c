#include "bb10-tab-list.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void test_initial_and_add(void)
{
    BB10TabList* l = bb10_tab_list_new();
    CHECK(l && bb10_tab_list_count(l) == 1 && bb10_tab_list_active(l) == 0);
    unsigned first = bb10_tab_list_id(l, 0);
    CHECK(first != 0 && bb10_tab_list_home(l, 0) == 1);
    CHECK(!strcmp(bb10_tab_list_title(l, 0), "") && !strcmp(bb10_tab_list_address(l, 0), ""));
    size_t n = 9;
    CHECK(bb10_tab_list_session(l, 0, &n) == NULL && n == 0);
    for (int i = 1; i < BB10_TAB_MAX; i++)
        CHECK(bb10_tab_list_add(l) == i && bb10_tab_list_active(l) == i);
    CHECK(bb10_tab_list_add(l) == -1 && bb10_tab_list_count(l) == BB10_TAB_MAX); /* full */
    for (int i = 0; i < BB10_TAB_MAX; i++)
        for (int j = i + 1; j < BB10_TAB_MAX; j++)
            CHECK(bb10_tab_list_id(l, i) != bb10_tab_list_id(l, j));
    CHECK(bb10_tab_list_id(l, 0) == first);
    bb10_tab_list_free(l);
}

static void test_page_and_session(void)
{
    BB10TabList* l = bb10_tab_list_new();
    CHECK(bb10_tab_list_set_page(l, 0, "标题 A", "https://a.example/"));
    CHECK(!strcmp(bb10_tab_list_title(l, 0), "标题 A") && !strcmp(bb10_tab_list_address(l, 0), "https://a.example/"));
    CHECK(bb10_tab_list_set_page(l, 0, NULL, NULL) && !strcmp(bb10_tab_list_title(l, 0), ""));
    CHECK(!bb10_tab_list_set_page(l, 1, "x", "y") && !bb10_tab_list_set_page(l, -1, "x", "y"));
    const char blob[] = { 1, 2, 0, 3, 4 };
    CHECK(bb10_tab_list_set_session(l, 0, blob, sizeof(blob)));
    size_t n = 0; const void* got = bb10_tab_list_session(l, 0, &n);
    CHECK(got && got != blob && n == sizeof(blob) && !memcmp(got, blob, n)); /* copied */
    CHECK(!bb10_tab_list_set_session(l, 0, blob, BB10_TAB_SESSION_MAX + 1)); /* rejected, old kept */
    got = bb10_tab_list_session(l, 0, &n); CHECK(got && n == sizeof(blob));
    CHECK(bb10_tab_list_set_session(l, 0, NULL, 0) && bb10_tab_list_session(l, 0, &n) == NULL && n == 0);
    CHECK(!bb10_tab_list_set_session(l, 3, blob, 1));
    CHECK(bb10_tab_list_set_home(l, 0, 0) && bb10_tab_list_home(l, 0) == 0 && !bb10_tab_list_set_home(l, 5, 1));
    /* Long text is cut at a UTF-8 boundary. */
    char* longer = malloc(BB10_TAB_TEXT_MAX + 10);
    memset(longer, 'a', BB10_TAB_TEXT_MAX - 1);
    memcpy(longer + BB10_TAB_TEXT_MAX - 1, "\xe4\xb8\xad", 3); /* straddles the limit */
    longer[BB10_TAB_TEXT_MAX + 2] = '\0';
    CHECK(bb10_tab_list_set_page(l, 0, longer, ""));
    CHECK(strlen(bb10_tab_list_title(l, 0)) == BB10_TAB_TEXT_MAX - 1);
    free(longer);
    bb10_tab_list_free(l);
}

static void test_close_and_activate(void)
{
    BB10TabList* l = bb10_tab_list_new();
    bb10_tab_list_set_page(l, 0, "t0", "u0");
    bb10_tab_list_add(l); bb10_tab_list_set_page(l, 1, "t1", "u1");
    bb10_tab_list_add(l); bb10_tab_list_set_page(l, 2, "t2", "u2");
    CHECK(bb10_tab_list_active(l) == 2);
    CHECK(bb10_tab_list_activate(l, 1) && bb10_tab_list_active(l) == 1);
    CHECK(!bb10_tab_list_activate(l, 3) && !bb10_tab_list_activate(l, -1) && bb10_tab_list_active(l) == 1);
    /* Closing the active middle tab: the next one takes its place. */
    CHECK(bb10_tab_list_close(l, 1) == 1 && bb10_tab_list_count(l) == 2 && !strcmp(bb10_tab_list_title(l, 1), "t2"));
    /* Closing a tab before the active one keeps the same tab active. */
    CHECK(bb10_tab_list_close(l, 0) == 0 && !strcmp(bb10_tab_list_title(l, 0), "t2"));
    /* Closing the only tab leaves one fresh empty tab with a new id. */
    unsigned old = bb10_tab_list_id(l, 0);
    CHECK(bb10_tab_list_close(l, 0) == 0 && bb10_tab_list_count(l) == 1 && bb10_tab_list_id(l, 0) != old);
    CHECK(!strcmp(bb10_tab_list_title(l, 0), "") && bb10_tab_list_home(l, 0) == 1);
    CHECK(bb10_tab_list_close(l, 1) == -1 && bb10_tab_list_close(l, -1) == -1);
    /* Closing the active last tab activates the previous one. */
    bb10_tab_list_add(l); bb10_tab_list_add(l);
    CHECK(bb10_tab_list_active(l) == 2 && bb10_tab_list_close(l, 2) == 1);
    /* Closing a tab after the active one does not move the active tab. */
    bb10_tab_list_add(l); bb10_tab_list_activate(l, 0);
    CHECK(bb10_tab_list_close(l, 2) == 0 && bb10_tab_list_count(l) == 2);
    bb10_tab_list_free(l);
}

static void test_null(void)
{
    CHECK(bb10_tab_list_count(NULL) == 0 && bb10_tab_list_active(NULL) == -1 && bb10_tab_list_id(NULL, 0) == 0);
    CHECK(bb10_tab_list_add(NULL) == -1 && bb10_tab_list_close(NULL, 0) == -1 && !bb10_tab_list_activate(NULL, 0));
    CHECK(!strcmp(bb10_tab_list_title(NULL, 0), "") && bb10_tab_list_session(NULL, 0, NULL) == NULL);
    bb10_tab_list_free(NULL);
}

int main(void)
{
    test_initial_and_add();
    test_page_and_session();
    test_close_and_activate();
    test_null();
    if (failures) { fprintf(stderr, "%d failure(s)\n", failures); return EXIT_FAILURE; }
    puts("PASS tab list host test");
    return EXIT_SUCCESS;
}
