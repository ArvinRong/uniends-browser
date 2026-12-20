#include "bb10-ime-dispatch.h"
#include <string.h>

enum { MAX_PENDING=64, MAX_SCALARS=4096 };
typedef struct {gboolean is_key,is_delete;BB10IMEMessage kind;char* text;guint cursor,before,after;guint64 operation,epoch;BB10IMEKey key;} Message;
struct BB10IMEDispatch {
    gint refs;GMutex mutex;GQueue pending;GMainContext* context;GSource* source;
    gboolean open,focused;guint delivery_depth;guint64 generation;BB10IMEDeliver deliver;BB10IMEDeliverKey deliver_key;BB10IMEDeliverDelete deliver_delete;gpointer data;GDestroyNotify destroy;
};
static void message_free(gpointer data){Message* m=data;if(m->text){volatile char* p=m->text;for(gsize i=0,n=strlen(m->text);i<n;i++)p[i]=0;}g_free(m->text);g_free(m);}
BB10IMEDispatch* bb10_ime_dispatch_ref(BB10IMEDispatch* q){g_atomic_int_inc(&q->refs);return q;}
void bb10_ime_dispatch_unref(BB10IMEDispatch* q){
    if(!q || !g_atomic_int_dec_and_test(&q->refs))return;
    g_assert(!q->open && !q->source && !q->destroy && g_queue_is_empty(&q->pending));
    g_main_context_unref(q->context);g_mutex_clear(&q->mutex);g_free(q);
}
static gboolean drain(gpointer data){
    BB10IMEDispatch* q=data;g_mutex_lock(&q->mutex);
    if(!q->open || g_queue_is_empty(&q->pending)){
        GSource* source=q->source;q->source=NULL;g_mutex_unlock(&q->mutex);
        if(source)g_source_unref(source);
        return G_SOURCE_REMOVE;
    }
    Message* m=g_queue_pop_head(&q->pending);++q->delivery_depth;bb10_ime_dispatch_ref(q);
    BB10IMEDeliver deliver=q->deliver;BB10IMEDeliverKey deliver_key=q->deliver_key;BB10IMEDeliverDelete deliver_delete=q->deliver_delete;gpointer user=q->data;g_mutex_unlock(&q->mutex);
    if(m->is_key)deliver_key(&m->key,user);
    else if(m->is_delete)deliver_delete(m->before,m->after,m->operation,user);
    else deliver(m->kind,m->text,m->cursor,user);
    message_free(m);
    g_mutex_lock(&q->mutex);--q->delivery_depth;GDestroyNotify destroy=NULL;gpointer data_to_free=NULL;
    if(!q->open && !q->delivery_depth){destroy=q->destroy;data_to_free=q->data;q->destroy=NULL;q->data=NULL;}
    g_mutex_unlock(&q->mutex);if(destroy)destroy(data_to_free);
    bb10_ime_dispatch_unref(q);return G_SOURCE_CONTINUE;
}
BB10IMEDispatch* bb10_ime_dispatch_new(GMainContext* context,BB10IMEDeliver deliver,gpointer data,GDestroyNotify destroy){
    if(!context || !deliver)return NULL;
    BB10IMEDispatch* q=g_new0(BB10IMEDispatch,1);
    q->refs=1;g_mutex_init(&q->mutex);g_queue_init(&q->pending);q->context=g_main_context_ref(context);
    q->open=TRUE;q->deliver=deliver;q->data=data;q->destroy=destroy;return q;
}
gboolean bb10_ime_dispatch_set_key_receiver(BB10IMEDispatch* q,BB10IMEDeliverKey deliver){
    g_return_val_if_fail(q && g_main_context_is_owner(q->context),FALSE);
    g_mutex_lock(&q->mutex);gboolean ok=q->open && !q->focused && !q->deliver_key && deliver;
    if(ok)q->deliver_key=deliver;
    g_mutex_unlock(&q->mutex);return ok;
}
gboolean bb10_ime_dispatch_set_delete_receiver(BB10IMEDispatch* q,BB10IMEDeliverDelete deliver){
    g_return_val_if_fail(q && g_main_context_is_owner(q->context),FALSE);
    g_mutex_lock(&q->mutex);gboolean ok=q->open && !q->focused && !q->deliver_delete && deliver;
    if(ok)q->deliver_delete=deliver;
    g_mutex_unlock(&q->mutex);return ok;
}
guint64 bb10_ime_dispatch_focus(BB10IMEDispatch* q){
    g_return_val_if_fail(q && g_main_context_is_owner(q->context),0);g_mutex_lock(&q->mutex);
    if(!q->open || q->generation==G_MAXUINT64){g_mutex_unlock(&q->mutex);return 0;}
    ++q->generation;q->focused=TRUE;g_queue_clear_full(&q->pending,message_free);guint64 epoch=q->generation;g_mutex_unlock(&q->mutex);return epoch;
}
void bb10_ime_dispatch_blur(BB10IMEDispatch* q){
    g_return_if_fail(q && g_main_context_is_owner(q->context));g_mutex_lock(&q->mutex);
    q->focused=FALSE;g_queue_clear_full(&q->pending,message_free);g_mutex_unlock(&q->mutex);
}
void bb10_ime_dispatch_close(BB10IMEDispatch* q){
    g_return_if_fail(q && g_main_context_is_owner(q->context));g_mutex_lock(&q->mutex);
    q->open=FALSE;q->focused=FALSE;g_queue_clear_full(&q->pending,message_free);GSource* source=q->source;q->source=NULL;
    GDestroyNotify destroy=NULL;gpointer data_to_free=NULL;
    if(!q->delivery_depth){destroy=q->destroy;data_to_free=q->data;q->destroy=NULL;q->data=NULL;}
    g_mutex_unlock(&q->mutex);
    if(source){g_source_destroy(source);g_source_unref(source);}
    if(destroy)destroy(data_to_free);
    return;
}
static gboolean enqueue(BB10IMEDispatch* q,guint64 epoch,Message* m){
    g_mutex_lock(&q->mutex);
    if(!q->open || !q->focused || q->generation!=epoch || (m->is_key && !q->deliver_key) || (m->is_delete && !q->deliver_delete) || g_queue_get_length(&q->pending)>=MAX_PENDING){
        g_mutex_unlock(&q->mutex);message_free(m);return FALSE;
    }
    m->epoch=epoch;g_queue_push_tail(&q->pending,m);
    if(!q->source){
        q->source=g_idle_source_new();g_source_set_callback(q->source,drain,bb10_ime_dispatch_ref(q),(GDestroyNotify)bb10_ime_dispatch_unref);
        g_source_attach(q->source,q->context);
    }
    g_mutex_unlock(&q->mutex);return TRUE;
}
gboolean bb10_ime_dispatch_post(BB10IMEDispatch* q,guint64 epoch,BB10IMEMessage kind,const guint32* text,gsize count,guint cursor){
    if(!q || !epoch || (kind!=BB10_IME_PREEDIT && kind!=BB10_IME_COMMIT) || count>MAX_SCALARS || (!text && count))return FALSE;
    GString* copy=g_string_sized_new(count);guint utf16=0;gboolean boundary=(cursor==0);
    for(gsize i=0;i<count;i++){
        gunichar c=text[i];if(!c || !g_unichar_validate(c)){g_string_free(copy,TRUE);return FALSE;}
        char out[6];gint n=g_unichar_to_utf8(c,out);g_string_append_len(copy,out,n);utf16+=c>0xffff?2:1;if(cursor==utf16)boundary=TRUE;
    }
    if(kind==BB10_IME_PREEDIT && !boundary){g_string_free(copy,TRUE);return FALSE;}
    Message* m=g_new0(Message,1);m->kind=kind;m->text=g_string_free(copy,FALSE);m->cursor=cursor;
    return enqueue(q,epoch,m);
}
gboolean bb10_ime_dispatch_post_key(BB10IMEDispatch* q,guint64 epoch,const BB10IMEKey* key){
    if(!q || !epoch || !key || (key->pressed!=FALSE && key->pressed!=TRUE))return FALSE;
    Message* m=g_new0(Message,1);m->is_key=TRUE;m->key=*key;return enqueue(q,epoch,m);
}
gboolean bb10_ime_dispatch_post_delete_tagged(BB10IMEDispatch* q,guint64 epoch,guint before,guint after,guint64 operation){
    if(!q || !epoch || before>4096 || after>4096 || (!before && !after))return FALSE;
    Message* m=g_new0(Message,1);m->is_delete=TRUE;m->before=before;m->after=after;m->operation=operation;return enqueue(q,epoch,m);
}
