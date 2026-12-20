#include "bb10-ime-dispatch.h"
#include <string.h>

enum { MAX_PENDING=64, MAX_SCALARS=4096 };
typedef struct {gboolean is_key,is_delete,is_region,is_rich,is_combined;BB10IMEMessage kind;char* text;BB10IMERichText* rich;guint cursor,before,after;guint64 operation,epoch;BB10IMEKey key;} Message;
struct BB10IMEDispatch {
    gint refs;GMutex mutex;GQueue pending;GMainContext* context;GSource* source;
    gboolean open,focused;guint delivery_depth;guint64 generation,producer_revision;BB10IMEDeliver deliver;BB10IMEDeliverRich deliver_rich;BB10IMEDeliverCombined deliver_combined;BB10IMEDeliverKey deliver_key;BB10IMEDeliverDelete deliver_delete;BB10IMEDeliverRegion deliver_region;gpointer data;GDestroyNotify destroy;
};
static void message_free(gpointer data){Message* m=data;if(m->text){volatile char* p=m->text;for(gsize i=0,n=strlen(m->text);i<n;i++)p[i]=0;}g_free(m->text);bb10_ime_rich_text_free(m->rich);g_free(m);}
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
    BB10IMEDeliver deliver=q->deliver;BB10IMEDeliverRich deliver_rich=q->deliver_rich;BB10IMEDeliverCombined deliver_combined=q->deliver_combined;BB10IMEDeliverKey deliver_key=q->deliver_key;BB10IMEDeliverDelete deliver_delete=q->deliver_delete;BB10IMEDeliverRegion deliver_region=q->deliver_region;gpointer user=q->data;g_mutex_unlock(&q->mutex);
    if(m->is_key)deliver_key(&m->key,user);else if(m->is_delete)deliver_delete(m->before,m->after,m->operation,user);else if(m->is_region)deliver_region(m->before,m->text,m->cursor,m->operation,user);else if(m->is_rich)deliver_rich(m->kind,m->rich,user);else if(m->is_combined && deliver_combined){
        /* One receiver owns both views of the copied operation. Its result is
         * not a WebProcess receipt and is intentionally not retried here. */
        (void)deliver_combined(m->kind,m->text,m->cursor,m->rich,user);
    }else {
        deliver(m->kind,m->text,m->cursor,user);
        if(m->is_combined){
            g_mutex_lock(&q->mutex);gboolean current=q->open && q->focused && q->generation==m->epoch;g_mutex_unlock(&q->mutex);
            if(current)deliver_rich(m->kind,m->rich,user);
        }
    }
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
gboolean bb10_ime_dispatch_set_rich_receiver(BB10IMEDispatch* q,BB10IMEDeliverRich deliver){
    g_return_val_if_fail(q && g_main_context_is_owner(q->context),FALSE);
    g_mutex_lock(&q->mutex);gboolean ok=q->open && !q->focused && !q->deliver_rich && deliver;
    if(ok)q->deliver_rich=deliver;
    g_mutex_unlock(&q->mutex);return ok;
}
gboolean bb10_ime_dispatch_set_combined_receiver(BB10IMEDispatch* q,BB10IMEDeliverCombined deliver){
    g_return_val_if_fail(q && g_main_context_is_owner(q->context),FALSE);
    g_mutex_lock(&q->mutex);gboolean ok=q->open && !q->focused && !q->deliver_combined && deliver;
    if(ok)q->deliver_combined=deliver;
    g_mutex_unlock(&q->mutex);return ok;
}
gboolean bb10_ime_dispatch_set_delete_receiver(BB10IMEDispatch* q,BB10IMEDeliverDelete deliver){
    g_return_val_if_fail(q && g_main_context_is_owner(q->context),FALSE);
    g_mutex_lock(&q->mutex);gboolean ok=q->open && !q->focused && !q->deliver_delete && deliver;
    if(ok)q->deliver_delete=deliver;
    g_mutex_unlock(&q->mutex);return ok;
}
gboolean bb10_ime_dispatch_set_region_receiver(BB10IMEDispatch* q,BB10IMEDeliverRegion deliver){
    g_return_val_if_fail(q && g_main_context_is_owner(q->context),FALSE);
    g_mutex_lock(&q->mutex);gboolean ok=q->open && !q->focused && !q->deliver_region && deliver;
    if(ok)q->deliver_region=deliver;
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
static gboolean close_queue(BB10IMEDispatch* q,gboolean require_idle){
    g_return_val_if_fail(q && g_main_context_is_owner(q->context),FALSE);g_mutex_lock(&q->mutex);
    if(require_idle && q->delivery_depth){g_mutex_unlock(&q->mutex);return FALSE;}
    q->open=FALSE;q->focused=FALSE;g_queue_clear_full(&q->pending,message_free);GSource* source=q->source;q->source=NULL;
    GDestroyNotify destroy=NULL;gpointer data_to_free=NULL;
    if(!q->delivery_depth){destroy=q->destroy;data_to_free=q->data;q->destroy=NULL;q->data=NULL;}
    g_mutex_unlock(&q->mutex);
    if(source){g_source_destroy(source);g_source_unref(source);}
    if(destroy)destroy(data_to_free);
    return TRUE;
}
void bb10_ime_dispatch_close(BB10IMEDispatch* q){(void)close_queue(q,FALSE);}
gboolean bb10_ime_dispatch_close_if_idle(BB10IMEDispatch* q){return close_queue(q,TRUE);}
static gboolean enqueue_prepared(BB10IMEDispatch* q,guint64 epoch,Message* m,BB10IMEPrepareCombined prepare,gpointer prepare_data){
    g_mutex_lock(&q->mutex);
    if(!q->open || !q->focused || q->generation!=epoch || (m->is_key && !q->deliver_key) || (m->is_delete && !q->deliver_delete) || (m->is_region && !q->deliver_region) || (m->is_rich && !q->deliver_rich) || (m->is_combined && !q->deliver_rich && !q->deliver_combined) || g_queue_get_length(&q->pending)>=MAX_PENDING){
        g_mutex_unlock(&q->mutex);message_free(m);return FALSE;
    }
    if(prepare){
        if(q->producer_revision==G_MAXUINT64){g_mutex_unlock(&q->mutex);message_free(m);return FALSE;}
        guint64 revision=q->producer_revision+1;
        if(!prepare(m->kind,m->rich,revision,prepare_data)){g_mutex_unlock(&q->mutex);message_free(m);return FALSE;}
        q->producer_revision=revision;m->rich->producer_revision=revision;
    }
    m->epoch=epoch;g_queue_push_tail(&q->pending,m);
    if(!q->source){
        q->source=g_idle_source_new();g_source_set_callback(q->source,drain,bb10_ime_dispatch_ref(q),(GDestroyNotify)bb10_ime_dispatch_unref);
        g_source_attach(q->source,q->context);
    }
    g_mutex_unlock(&q->mutex);return TRUE;
}
static gboolean enqueue(BB10IMEDispatch* q,guint64 epoch,Message* m){return enqueue_prepared(q,epoch,m,NULL,NULL);}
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
gboolean bb10_ime_dispatch_post_rich(BB10IMEDispatch* q,guint64 epoch,BB10IMEMessage kind,const guint32* text,gsize count,const BB10IMESpan* spans,gsize span_count,gint32 relative_cursor){
    if(!q || !epoch || (kind!=BB10_IME_PREEDIT && kind!=BB10_IME_COMMIT))return FALSE;
    BB10IMERichText* rich=bb10_ime_rich_text_copy(text,count,spans,span_count,relative_cursor);if(!rich)return FALSE;
    Message* m=g_new0(Message,1);m->is_rich=TRUE;m->kind=kind;m->rich=rich;return enqueue(q,epoch,m);
}
gboolean bb10_ime_dispatch_post_combined_prepared(BB10IMEDispatch* q,guint64 epoch,BB10IMEMessage kind,const guint32* text,gsize count,guint cursor,const BB10IMESpan* spans,gsize span_count,gint32 relative_cursor,BB10IMEPrepareCombined prepare,gpointer prepare_data){
    if(!q || !epoch || (kind!=BB10_IME_PREEDIT && kind!=BB10_IME_COMMIT) || count>MAX_SCALARS || (!text && count))return FALSE;
    BB10IMERichText* rich=bb10_ime_rich_text_copy(text,count,spans,span_count,relative_cursor);if(!rich)return FALSE;
    GString* utf8=g_string_sized_new(count);guint utf16=0;gboolean boundary=cursor==0;
    for(gsize i=0;i<count;i++){
        gunichar c=rich->text[i];if(!c){g_string_free(utf8,TRUE);bb10_ime_rich_text_free(rich);return FALSE;}
        g_string_append_unichar(utf8,c);utf16+=c>0xffff?2:1;if(cursor==utf16)boundary=TRUE;
    }
    if(kind==BB10_IME_PREEDIT && !boundary){g_string_free(utf8,TRUE);bb10_ime_rich_text_free(rich);return FALSE;}
    Message* m=g_new0(Message,1);m->is_combined=TRUE;m->kind=kind;m->text=g_string_free(utf8,FALSE);m->rich=rich;m->cursor=cursor;
    return enqueue_prepared(q,epoch,m,prepare,prepare_data);
}
gboolean bb10_ime_dispatch_post_combined(BB10IMEDispatch* q,guint64 epoch,BB10IMEMessage kind,const guint32* text,gsize count,guint cursor,const BB10IMESpan* spans,gsize span_count,gint32 relative_cursor)
{return bb10_ime_dispatch_post_combined_prepared(q,epoch,kind,text,count,cursor,spans,span_count,relative_cursor,NULL,NULL);}
gboolean bb10_ime_dispatch_post_key(BB10IMEDispatch* q,guint64 epoch,const BB10IMEKey* key){
    if(!q || !epoch || !key || (key->pressed!=FALSE && key->pressed!=TRUE))return FALSE;
    Message* m=g_new0(Message,1);m->is_key=TRUE;m->key=*key;return enqueue(q,epoch,m);
}
gboolean bb10_ime_dispatch_post_delete(BB10IMEDispatch* q,guint64 epoch,guint before,guint after){
    return bb10_ime_dispatch_post_delete_tagged(q,epoch,before,after,0);
}
gboolean bb10_ime_dispatch_post_delete_tagged(BB10IMEDispatch* q,guint64 epoch,guint before,guint after,guint64 operation){
    if(!q || !epoch || before>4096 || after>4096 || (!before && !after))return FALSE;
    Message* m=g_new0(Message,1);m->is_delete=TRUE;m->before=before;m->after=after;m->operation=operation;return enqueue(q,epoch,m);
}
gboolean bb10_ime_dispatch_post_region(BB10IMEDispatch* q,guint64 epoch,const guint32* text,gsize count){
    return bb10_ime_dispatch_post_region_tagged(q,epoch,text,count,0);
}
gboolean bb10_ime_dispatch_post_region_tagged(BB10IMEDispatch* q,guint64 epoch,const guint32* text,gsize count,guint64 operation){
    /* Limit the first end-to-end experiment to ASCII; offsets are then
     * identical in UTF-8, UTF-16 and WebKit's delete-surrounding request. */
    if(!q || !epoch || !text || !count || count>MAX_SCALARS)return FALSE;
    GString* copy=g_string_sized_new(count);
    for(gsize i=0;i<count;i++){if(text[i]<0x20 || text[i]>0x7e){g_string_free(copy,TRUE);return FALSE;}g_string_append_c(copy,(char)text[i]);}
    Message* m=g_new0(Message,1);m->is_region=TRUE;m->before=(guint)count;m->cursor=(guint)count;m->text=g_string_free(copy,FALSE);m->operation=operation;
    return enqueue(q,epoch,m);
}
gboolean bb10_ime_dispatch_post_unicode_region_tagged(BB10IMEDispatch* q,guint64 epoch,const guint32* text,gsize count,guint64 operation){
    if(!q || !epoch || !text || !count || count>MAX_SCALARS)return FALSE;
    for(gsize i=0;i<count;i++)if(!text[i] || !g_unichar_validate(text[i]))return FALSE;
    GString* copy=g_string_sized_new(count);
    for(gsize i=0;i<count;i++)g_string_append_unichar(copy,text[i]);
    Message* m=g_new0(Message,1);m->is_region=TRUE;m->before=(guint)count;m->cursor=(guint)count;m->text=g_string_free(copy,FALSE);m->operation=operation;
    return enqueue(q,epoch,m);
}
gboolean bb10_ime_dispatch_cancel_queued(BB10IMEDispatch* q,guint64 epoch,guint64 operation){
    if(!q || !epoch || !operation)return FALSE;
    g_mutex_lock(&q->mutex);Message* found=NULL;
    if(q->open && q->focused && q->generation==epoch){
        for(GList* item=q->pending.head;item;item=item->next){Message* m=item->data;
            if(m->operation==operation && (m->is_delete || m->is_region)){found=m;g_queue_delete_link(&q->pending,item);break;}}
    }
    gboolean cancelled=found!=NULL;g_mutex_unlock(&q->mutex);if(found)message_free(found);return cancelled;
}
