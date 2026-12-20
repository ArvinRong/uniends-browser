#include "bb10-ime-composition-barrier.h"

int main(void)
{
    BB10CompositionBarrier b;g_assert_true(bb10_composition_barrier_init(&b,17));
    g_assert_cmpuint(bb10_composition_barrier_issue(&b,18),==,0);
    guint64 first=bb10_composition_barrier_issue(&b,17),second=bb10_composition_barrier_issue(&b,17);
    g_assert_cmpuint(first,==,1);g_assert_cmpuint(second,==,2);
    g_assert_false(bb10_composition_barrier_mark_sent(&b,17,second));
    g_assert_true(bb10_composition_barrier_mark_sent(&b,17,first));g_assert_true(bb10_composition_barrier_mark_sent(&b,17,second));
    /* A newer publication while the second update is pending cannot establish
       whether it describes the old or the new composition. */
    g_assert_cmpint(bb10_composition_barrier_publication(&b,17,14),==,BB10_COMPOSITION_DEFER);
    g_assert_cmpint(bb10_composition_barrier_reply(&b,17,second,16,TRUE),==,BB10_COMPOSITION_DEFER);
    g_assert_cmpint(bb10_composition_barrier_reply(&b,17,first,15,TRUE),==,BB10_COMPOSITION_CURRENT);
    g_assert_cmpint(bb10_composition_barrier_publication(&b,17,15),==,BB10_COMPOSITION_STALE);
    g_assert_cmpint(bb10_composition_barrier_publication(&b,17,17),==,BB10_COMPOSITION_VERIFY);
    g_assert_cmpuint(bb10_composition_barrier_issue(&b,17),==,0);
    g_assert_cmpint(bb10_composition_barrier_verify_publication(&b,17,17,TRUE),==,BB10_COMPOSITION_CURRENT);
    g_assert_cmpint(bb10_composition_barrier_reply(&b,17,first,15,TRUE),==,BB10_COMPOSITION_STALE);
    g_assert_cmpint(bb10_composition_barrier_publication(&b,18,18),==,BB10_COMPOSITION_INVALID);
    g_assert_cmpuint(bb10_composition_barrier_issue(&b,17),==,3);
    g_assert_true(bb10_composition_barrier_mark_sent(&b,17,3));
    g_assert_cmpint(bb10_composition_barrier_reply(&b,17,3,19,FALSE),==,BB10_COMPOSITION_INVALID);
    g_assert_true(b.retired);g_assert_cmpuint(bb10_composition_barrier_issue(&b,17),==,0);
    g_assert_true(bb10_composition_barrier_init(&b,19));first=bb10_composition_barrier_issue(&b,19);second=bb10_composition_barrier_issue(&b,19);
    g_assert_true(bb10_composition_barrier_mark_sent(&b,19,first));g_assert_true(bb10_composition_barrier_mark_sent(&b,19,second));
    g_assert_cmpint(bb10_composition_barrier_reply(&b,19,second,20,TRUE),==,BB10_COMPOSITION_DEFER);
    g_assert_cmpint(bb10_composition_barrier_reply(&b,19,first,21,TRUE),==,BB10_COMPOSITION_INVALID);g_assert_true(b.retired);
    g_assert_true(bb10_composition_barrier_init(&b,21));first=bb10_composition_barrier_issue(&b,21);
    g_assert_true(bb10_composition_barrier_mark_sent(&b,21,first));
    g_assert_cmpint(bb10_composition_barrier_publication(&b,21,22),==,BB10_COMPOSITION_DEFER);
    g_assert_cmpint(bb10_composition_barrier_reply(&b,21,first,21,TRUE),==,BB10_COMPOSITION_VERIFY);
    g_assert_cmpuint(bb10_composition_barrier_issue(&b,21),==,0);
    g_assert_cmpint(bb10_composition_barrier_verify_publication(&b,21,21,TRUE),==,BB10_COMPOSITION_STALE);
    g_assert_cmpint(bb10_composition_barrier_verify_publication(&b,21,22,FALSE),==,BB10_COMPOSITION_INVALID);g_assert_true(b.retired);
    g_assert_true(bb10_composition_barrier_init(&b,22));first=bb10_composition_barrier_issue(&b,22);second=bb10_composition_barrier_issue(&b,22);
    g_assert_true(bb10_composition_barrier_mark_sent(&b,22,first));g_assert_cmpint(bb10_composition_barrier_cancel_unsent(&b,22,second),==,BB10_COMPOSITION_DEFER);
    g_assert_cmpint(bb10_composition_barrier_reply(&b,22,first,23,TRUE),==,BB10_COMPOSITION_VERIFY);
    g_assert_cmpuint(bb10_composition_barrier_issue(&b,22),==,0);g_assert_cmpint(bb10_composition_barrier_verify_publication(&b,22,24,TRUE),==,BB10_COMPOSITION_CURRENT);
    g_assert_cmpint(bb10_composition_barrier_reply(&b,22,second,25,TRUE),==,BB10_COMPOSITION_INVALID);g_assert_true(b.retired);
    g_assert_true(bb10_composition_barrier_init(&b,23));
    first=bb10_composition_barrier_issue(&b,23);g_assert_true(bb10_composition_barrier_mark_sent(&b,23,first));
    g_assert_cmpint(bb10_composition_barrier_cancel_unsent(&b,23,first),==,BB10_COMPOSITION_INVALID);g_assert_true(b.retired);
    g_assert_true(bb10_composition_barrier_init(&b,24));
    for(guint i=0;i<BB10_COMPOSITION_MAX_CANCELLED;i++){
        first=bb10_composition_barrier_issue(&b,24);g_assert_cmpint(bb10_composition_barrier_cancel_unsent(&b,24,first),==,BB10_COMPOSITION_VERIFY);
        g_assert_cmpint(bb10_composition_barrier_verify_publication(&b,24,i+1,TRUE),==,BB10_COMPOSITION_CURRENT);
    }
    first=bb10_composition_barrier_issue(&b,24);g_assert_cmpint(bb10_composition_barrier_cancel_unsent(&b,24,first),==,BB10_COMPOSITION_INVALID);g_assert_true(b.retired);
    g_assert_true(bb10_composition_barrier_init(&b,20));
    for(guint i=0;i<BB10_COMPOSITION_MAX_PENDING;i++)g_assert_cmpuint(bb10_composition_barrier_issue(&b,20),==,i+1);
    g_assert_cmpuint(bb10_composition_barrier_issue(&b,20),==,0);g_assert_true(b.retired);
    /* Producer and queue ticket domains must not be inferred from equal
     * counters. Register real revisions, including gaps, without fabricating
     * an operation for the omitted numbers. */
    g_assert_true(bb10_composition_barrier_init(&b,25));
    g_assert_false(bb10_composition_barrier_issue_revision(&b,26,41));
    g_assert_false(bb10_composition_barrier_issue_revision(&b,25,0));
    g_assert_true(bb10_composition_barrier_issue_revision(&b,25,41));
    g_assert_false(bb10_composition_barrier_issue_revision(&b,25,41));
    g_assert_false(bb10_composition_barrier_issue_revision(&b,25,40));
    g_assert_true(bb10_composition_barrier_issue_revision(&b,25,45));
    g_assert_cmpuint(b.count,==,2);
    g_assert_true(bb10_composition_barrier_mark_sent(&b,25,41));
    g_assert_true(bb10_composition_barrier_mark_sent(&b,25,45));
    g_assert_cmpint(bb10_composition_barrier_publication(&b,25,100),==,BB10_COMPOSITION_DEFER);
    g_assert_cmpint(bb10_composition_barrier_reply(&b,25,45,102,TRUE),==,BB10_COMPOSITION_DEFER);
    g_assert_cmpint(bb10_composition_barrier_reply(&b,25,41,101,TRUE),==,BB10_COMPOSITION_CURRENT);
    g_assert_cmpuint(b.confirmed_revision,==,45);
    g_assert_cmpuint(bb10_composition_barrier_issue(&b,25),==,46);
    g_print("PASS experimental composition reply correlation; no WebProcess or IMF integration\n");return 0;
}
