#include "bb10-script-dialog.h"
#include <stdio.h>
#include <stdlib.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static unsigned show(BB10ScriptDialogPolicy* p, int type, int expect_offer)
{
    unsigned serial = 0;
    int offer = -1;
    CHECK(bb10_script_dialog_offer(p, type, &serial, &offer) == BB10_SCRIPT_DIALOG_SHOW);
    CHECK(serial != 0);
    CHECK(offer == expect_offer);
    return serial;
}

static void test_suppress_offered_from_fourth(void)
{
    BB10ScriptDialogPolicy p;
    bb10_script_dialog_policy_init(&p);
    for (int i = 0; i < 3; ++i)
        CHECK(bb10_script_dialog_answer(&p, show(&p, BB10_SCRIPT_DIALOG_ALERT, 0), 1));
    CHECK(!p.suppressed); /* suppress not offered, so the flag is ignored */
    unsigned s = show(&p, BB10_SCRIPT_DIALOG_CONFIRM, 1);
    CHECK(bb10_script_dialog_answer(&p, s, 0));
    s = show(&p, BB10_SCRIPT_DIALOG_PROMPT, 1);
    CHECK(bb10_script_dialog_answer(&p, s, 1));
    CHECK(p.suppressed);
    unsigned serial = 99;
    int offer = 99;
    for (int t = BB10_SCRIPT_DIALOG_ALERT; t <= BB10_SCRIPT_DIALOG_PROMPT; ++t)
        CHECK(bb10_script_dialog_offer(&p, t, &serial, &offer) == BB10_SCRIPT_DIALOG_DEFAULT && serial == 0 && offer == 0);
    /* beforeunload is never suppressed or counted. */
    s = show(&p, BB10_SCRIPT_DIALOG_BEFORE_UNLOAD, 0);
    CHECK(bb10_script_dialog_answer(&p, s, 1));
    CHECK(p.page_count == BB10_SCRIPT_DIALOG_SUPPRESS_AFTER + 1);
}

static void test_page_change_resets(void)
{
    BB10ScriptDialogPolicy p;
    bb10_script_dialog_policy_init(&p);
    for (int i = 0; i < 3; ++i)
        bb10_script_dialog_answer(&p, show(&p, BB10_SCRIPT_DIALOG_ALERT, 0), 0);
    bb10_script_dialog_answer(&p, show(&p, BB10_SCRIPT_DIALOG_ALERT, 1), 1);
    CHECK(p.suppressed);
    bb10_script_dialog_page_changed(&p);
    CHECK(!p.suppressed && p.page_count == 0);
    bb10_script_dialog_answer(&p, show(&p, BB10_SCRIPT_DIALOG_ALERT, 0), 0);
    /* A pending dialog survives a page change and stays answerable. */
    unsigned s = show(&p, BB10_SCRIPT_DIALOG_CONFIRM, 0);
    bb10_script_dialog_page_changed(&p);
    CHECK(p.pending_serial == s);
    CHECK(bb10_script_dialog_answer(&p, s, 0));
}

static void test_stale_and_duplicate(void)
{
    BB10ScriptDialogPolicy p;
    bb10_script_dialog_policy_init(&p);
    unsigned first = show(&p, BB10_SCRIPT_DIALOG_CONFIRM, 0);
    unsigned serial = 7;
    int offer = 7;
    CHECK(bb10_script_dialog_offer(&p, BB10_SCRIPT_DIALOG_ALERT, &serial, &offer) == BB10_SCRIPT_DIALOG_REJECT);
    CHECK(serial == 0 && offer == 0 && p.pending_serial == first);
    CHECK(!bb10_script_dialog_answer(&p, 0, 0));
    CHECK(!bb10_script_dialog_answer(&p, first + 1, 0));
    CHECK(bb10_script_dialog_answer(&p, first, 0));
    CHECK(!bb10_script_dialog_answer(&p, first, 0)); /* duplicate answer */
    unsigned second = show(&p, BB10_SCRIPT_DIALOG_ALERT, 0);
    CHECK(second != first);
    CHECK(!bb10_script_dialog_answer(&p, first, 0)); /* late answer to old dialog */
    CHECK(bb10_script_dialog_abandon(&p) == second);
    CHECK(bb10_script_dialog_abandon(&p) == 0);
    CHECK(!bb10_script_dialog_answer(&p, second, 0)); /* answer after abandon */
}

static void test_invalid_input(void)
{
    BB10ScriptDialogPolicy p;
    bb10_script_dialog_policy_init(&p);
    unsigned serial = 5;
    int offer = 5;
    CHECK(bb10_script_dialog_offer(&p, 0, &serial, &offer) == BB10_SCRIPT_DIALOG_REJECT && serial == 0 && offer == 0);
    CHECK(bb10_script_dialog_offer(&p, 5, &serial, &offer) == BB10_SCRIPT_DIALOG_REJECT);
    CHECK(bb10_script_dialog_offer(&p, BB10_SCRIPT_DIALOG_ALERT, NULL, &offer) == BB10_SCRIPT_DIALOG_REJECT);
    CHECK(bb10_script_dialog_offer(NULL, BB10_SCRIPT_DIALOG_ALERT, &serial, &offer) == BB10_SCRIPT_DIALOG_REJECT);
    CHECK(p.pending_serial == 0 && p.page_count == 0);
    CHECK(!bb10_script_dialog_answer(NULL, 1, 0));
    CHECK(bb10_script_dialog_abandon(NULL) == 0);
    bb10_script_dialog_page_changed(NULL);
    bb10_script_dialog_policy_init(NULL);
}

static void test_serial_wraps_past_zero(void)
{
    BB10ScriptDialogPolicy p;
    bb10_script_dialog_policy_init(&p);
    p.next_serial = 0xffffffffu;
    unsigned a = show(&p, BB10_SCRIPT_DIALOG_ALERT, 0);
    CHECK(a == 0xffffffffu);
    bb10_script_dialog_answer(&p, a, 0);
    unsigned b = show(&p, BB10_SCRIPT_DIALOG_ALERT, 0);
    CHECK(b == 1);
}

int main(void)
{
    test_suppress_offered_from_fourth();
    test_page_change_resets();
    test_stale_and_duplicate();
    test_invalid_input();
    test_serial_wraps_past_zero();
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    puts("PASS script dialog policy host test");
    return EXIT_SUCCESS;
}
