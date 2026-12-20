#include "bb10-ime-session-registry.h"
#include <string.h>

typedef struct {
    BB10IMEDispatch* queue;
    unsigned deliveries, destroyed;
} Receiver;

static gpointer producer(gpointer unused)
{
    (void)unused;
    guint32 chars[] = {0x4f60, 0x1f600};
    g_assert_false(bb10_ime_session_post(7,9,BB10_IME_PREEDIT,chars,2,2));
    g_assert_true(bb10_ime_session_post(7,9,BB10_IME_PREEDIT,chars,2,3));
    chars[0] = 'x';
    g_assert_true(bb10_ime_session_post(7,9,BB10_IME_COMMIT,chars,1,0));
    return NULL;
}

static void receive(BB10IMEMessage kind,const char* text,guint cursor,gpointer data)
{
    Receiver* r=data;
    g_assert_cmpint(kind,==,BB10_IME_PREEDIT);
    g_assert_cmpstr(text,==,"\xe4\xbd\xa0\xf0\x9f\x98\x80");
    g_assert_cmpuint(cursor,==,3);
    ++r->deliveries;
    /* Closing during a callback must discard the queued commit but leave
     * receiver data alive until this delivery returns. */
    g_assert_true(bb10_ime_session_retire(7,9));
    bb10_ime_dispatch_close(r->queue);
    g_assert_cmpuint(r->destroyed,==,0);
}

static void destroy_receiver(gpointer data)
{
    ++((Receiver*)data)->destroyed;
}

int main(void)
{
    GMainContext* loop=g_main_context_new();
    g_assert_true(g_main_context_acquire(loop));
    Receiver r={0};
    r.queue=bb10_ime_dispatch_new(loop,receive,&r,destroy_receiver);
    guint64 epoch=bb10_ime_dispatch_focus(r.queue);
    g_assert_true(bb10_ime_session_register(7,9,r.queue,epoch));
    BB10IMEEditorSnapshot* s=bb10_ime_editor_snapshot_new();
    g_assert_true(bb10_ime_session_attach_editor(7,9,s));
    const char text[]="a\xf0\x9f\x98\x80" "b";
    guint32 cursor=0;
    g_assert_cmpint(bb10_ime_editor_snapshot_apply(s,text,6,2,2),==,BB10_IME_SNAPSHOT_REJECTED);
    g_assert_cmpint(bb10_ime_editor_snapshot_apply(s,text,6,6,6),==,BB10_IME_SNAPSHOT_APPLIED);
    g_assert_true(bb10_ime_editor_snapshot_cursor(s,BB10_IME_INDEX_UTF16,&cursor));
    g_assert_cmpuint(cursor,==,4);
    BB10IMEOwnedText* part=NULL;
    g_assert_true(bb10_ime_editor_snapshot_text(s,BB10_IME_INDEX_UTF16,2,TRUE,&part));
    g_assert_cmpuint(part->length,==,1);
    g_assert_cmpuint(part->text[0],==,'b');
    bb10_ime_owned_text_free(part);
    guint64 token=0;
    g_assert_true(bb10_ime_editor_snapshot_prepare_delete(s,&token));
    g_assert_true(bb10_ime_editor_snapshot_finish_delete(s,token,FALSE));
    g_assert_true(bb10_ime_editor_snapshot_prepare_delete(s,&token));
    g_assert_true(bb10_ime_editor_snapshot_finish_delete(s,token,TRUE));
    g_assert_true(bb10_ime_editor_snapshot_mark_sent(s,token));
    g_assert_cmpint(bb10_ime_editor_snapshot_apply(s,text,6,6,6),==,BB10_IME_SNAPSHOT_STALE);
    g_assert_cmpint(bb10_ime_editor_snapshot_apply(s,text,5,5,5),==,BB10_IME_SNAPSHOT_ACKNOWLEDGED);
    g_assert_false(bb10_ime_editor_snapshot_prepare_delete(s,&token));
    g_thread_join(g_thread_new("producer",producer,NULL));
    g_assert_true(g_main_context_iteration(loop,FALSE));
    g_assert_cmpuint(r.deliveries,==,1);
    g_assert_cmpuint(r.destroyed,==,1);
    g_assert_false(bb10_ime_session_post(7,9,BB10_IME_COMMIT,NULL,0,0));
    g_assert_false(bb10_ime_editor_snapshot_cursor(s,BB10_IME_INDEX_UTF16,&cursor));
    bb10_ime_editor_snapshot_unref(s);
    bb10_ime_dispatch_unref(r.queue);
    g_main_context_release(loop);
    g_main_context_unref(loop);
    return 0;
}
