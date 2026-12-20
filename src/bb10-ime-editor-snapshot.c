#include "bb10-ime-editor-snapshot.h"
#include <stdlib.h>
#include <string.h>

enum { MAX_SURROUNDING_BYTES=16384, MAX_QUERY_UNITS=4096 };
/* This snapshot owns the surrounding text. WebKit publishes UTF-8 byte
 * positions, IMF requests UTF-16 lengths and receives owned scalar arrays.
 * A queued delete is speculative until WebKit publishes its result. */
struct BB10IMEEditorSnapshot {
    gint refs;
    GMutex mutex;
    GThread* owner;
    gboolean active,valid,delete_pending,mutation_sent;
    gunichar* text;
    gsize count,cursor,selection;
    gunichar* prior;
    gsize prior_count,prior_cursor,prior_selection;
    guint64 next_token,pending_token;
};

static void wipe(gunichar* p,gsize count){if(p){volatile gunichar* out=p;for(gsize i=0;i<count;i++)out[i]=0;g_free(p);}}
BB10IMEEditorSnapshot* bb10_ime_editor_snapshot_new(void)
{BB10IMEEditorSnapshot* s=g_new0(BB10IMEEditorSnapshot,1);s->refs=1;s->active=TRUE;s->owner=g_thread_ref(g_thread_self());g_mutex_init(&s->mutex);return s;}
BB10IMEEditorSnapshot* bb10_ime_editor_snapshot_ref(BB10IMEEditorSnapshot* s)
{if(s)g_atomic_int_inc(&s->refs);return s;}
void bb10_ime_editor_snapshot_unref(BB10IMEEditorSnapshot* s)
{if(!s || !g_atomic_int_dec_and_test(&s->refs))return;
    wipe(s->text,s->count);
    wipe(s->prior,s->prior_count);
    g_mutex_clear(&s->mutex);
    g_thread_unref(s->owner);
    g_free(s);
}

static void clear_pending(BB10IMEEditorSnapshot* s)
{
    wipe(s->prior,s->prior_count);
    s->prior=NULL;
    s->prior_count=s->prior_cursor=s->prior_selection=0;
    s->pending_token=0;
    s->delete_pending=s->mutation_sent=FALSE;
}

static void clear_editor(BB10IMEEditorSnapshot* s)
{
    wipe(s->text,s->count);
    s->text=NULL;
    s->count=s->cursor=s->selection=0;
    clear_pending(s);
    s->valid=FALSE;
}

static void invalidate_locked(BB10IMEEditorSnapshot* s)
{
    clear_editor(s);
    s->active=FALSE;
}

void bb10_ime_editor_snapshot_invalidate(BB10IMEEditorSnapshot* s)
{
    if(!s)return;
    g_mutex_lock(&s->mutex);
    invalidate_locked(s);
    g_mutex_unlock(&s->mutex);
}

BB10IMEUpdateResult bb10_ime_editor_snapshot_apply(BB10IMEEditorSnapshot* s,const char* text,gsize bytes,gsize cursor,gsize selection)
{
    if(!s)return BB10_IME_SNAPSHOT_REJECTED;
    g_mutex_lock(&s->mutex);
    if(!s->active)goto reject;
    if(!text || bytes>MAX_SURROUNDING_BYTES || cursor>bytes || selection>bytes ||
       !g_utf8_validate(text,(gssize)bytes,NULL) || !g_utf8_validate(text,(gssize)cursor,NULL) ||
       !g_utf8_validate(text,(gssize)selection,NULL))goto reject;
    glong count=0;
    gunichar* copy=g_utf8_to_ucs4_fast(text,(glong)bytes,&count);
    gsize cursor_index=g_utf8_pointer_to_offset(text,text+cursor);
    gsize selection_index=g_utf8_pointer_to_offset(text,text+selection);
    if(s->delete_pending){
        gboolean expected=(gsize)count==s->count && cursor_index==s->cursor &&
            selection_index==s->selection && (!count || !memcmp(copy,s->text,s->count*sizeof(*copy)));
        gboolean prior=(gsize)count==s->prior_count && cursor_index==s->prior_cursor &&
            selection_index==s->prior_selection && (!count || !memcmp(copy,s->prior,s->prior_count*sizeof(*copy)));
        wipe(copy,(gsize)count);
        if(expected && s->mutation_sent){
            clear_pending(s);
            g_mutex_unlock(&s->mutex);
            return BB10_IME_SNAPSHOT_ACKNOWLEDGED;
        }
        if(prior){
            g_mutex_unlock(&s->mutex);
            return BB10_IME_SNAPSHOT_STALE;
        }
        goto reject;
    }
    wipe(s->text,s->count);
    s->text=copy;
    s->count=(gsize)count;
    s->cursor=cursor_index;
    s->selection=selection_index;
    s->valid=TRUE;
    g_mutex_unlock(&s->mutex);
    return BB10_IME_SNAPSHOT_APPLIED;
reject:
    if(s->mutation_sent)invalidate_locked(s);
    else clear_editor(s);
    g_mutex_unlock(&s->mutex);
    return BB10_IME_SNAPSHOT_REJECTED;
}

static gboolean valid_unit(BB10IMEIndexUnit unit){return unit==BB10_IME_INDEX_SCALARS || unit==BB10_IME_INDEX_UTF16;}
static guint32 width(gunichar c,BB10IMEIndexUnit unit){return unit==BB10_IME_INDEX_UTF16 && c>0xffff?2u:1u;}
gboolean bb10_ime_editor_snapshot_prepare_delete(BB10IMEEditorSnapshot* s,guint64* token)
{
    if(token)*token=0;
    if(!s || !token)return FALSE;
    g_mutex_lock(&s->mutex);
    if(!s->valid || s->delete_pending || s->cursor!=s->selection || !s->cursor || s->text[s->cursor-1]>0xffff || s->next_token==G_MAXUINT64){g_mutex_unlock(&s->mutex);return FALSE;}
    s->prior=g_new(gunichar,s->count);memcpy(s->prior,s->text,s->count*sizeof(*s->text));
    s->prior_count=s->count;s->prior_cursor=s->cursor;s->prior_selection=s->selection;
    memmove(&s->text[s->cursor-1],&s->text[s->cursor],(s->count-s->cursor)*sizeof(*s->text));
    --s->count;--s->cursor;--s->selection;s->text[s->count]=0;
    s->delete_pending=TRUE;s->pending_token=++s->next_token;*token=s->pending_token;g_mutex_unlock(&s->mutex);return TRUE;
}
gboolean bb10_ime_editor_snapshot_finish_delete(BB10IMEEditorSnapshot* s,guint64 token,gboolean accepted)
{
    if(!s || !token || (accepted!=FALSE && accepted!=TRUE))return FALSE;
    g_mutex_lock(&s->mutex);if(!s->delete_pending || s->pending_token!=token){g_mutex_unlock(&s->mutex);return FALSE;}
    if(!accepted && s->mutation_sent){invalidate_locked(s);}
    else if(!accepted){wipe(s->text,s->count);s->text=s->prior;s->count=s->prior_count;s->cursor=s->prior_cursor;s->selection=s->prior_selection;
        s->prior=NULL;s->prior_count=s->prior_cursor=s->prior_selection=0;clear_pending(s);}
    g_mutex_unlock(&s->mutex);return TRUE;
}
gboolean bb10_ime_editor_snapshot_mark_sent(BB10IMEEditorSnapshot* s,guint64 token)
{
    if(!s || !token || !bb10_ime_editor_snapshot_is_owner_thread(s))return FALSE;
    g_mutex_lock(&s->mutex);gboolean ok=s->active && s->valid && s->delete_pending && s->pending_token==token && !s->mutation_sent;
    if(ok)s->mutation_sent=TRUE;
    g_mutex_unlock(&s->mutex);return ok;
}
gboolean bb10_ime_editor_snapshot_is_owner_thread(BB10IMEEditorSnapshot* s)
{return s && g_thread_self()==s->owner;}
gboolean bb10_ime_editor_snapshot_cursor(BB10IMEEditorSnapshot* s,BB10IMEIndexUnit unit,guint32* out)
{
    if(!s || !out || !valid_unit(unit))return FALSE;
    g_mutex_lock(&s->mutex);
    if(!s->valid){g_mutex_unlock(&s->mutex);return FALSE;}
    guint32 result=0;for(gsize i=0;i<s->cursor;i++)result+=width(s->text[i],unit);
    *out=result;g_mutex_unlock(&s->mutex);return TRUE;
}
gboolean bb10_ime_editor_snapshot_text(BB10IMEEditorSnapshot* s,BB10IMEIndexUnit unit,guint32 units,gboolean before,BB10IMEOwnedText** out)
{
    if(out)*out=NULL;
    if(!s || !out || !valid_unit(unit) || units>MAX_QUERY_UNITS || (before!=FALSE && before!=TRUE))return FALSE;
    g_mutex_lock(&s->mutex);if(!s->valid){g_mutex_unlock(&s->mutex);return FALSE;}
    gsize start=s->cursor,end=s->cursor;guint32 used=0;
    while((before ? start>0 : end<s->count)){gsize index=before?start-1:end;guint32 next=width(s->text[index],unit);if(next>units-used)break;used+=next;if(before)--start;else ++end;}
    gsize count=end-start;BB10IMEOwnedText* result=calloc(1,sizeof(*result));uint32_t* buffer=calloc(count+1,sizeof(*buffer));
    if(!result || !buffer){free(result);free(buffer);g_mutex_unlock(&s->mutex);return FALSE;}
    for(gsize i=0;i<count;i++)buffer[i]=s->text[start+i];
    result->text=buffer;result->length=(uint32_t)count;
    *out=result;g_mutex_unlock(&s->mutex);return TRUE;
}
void bb10_ime_owned_text_free(BB10IMEOwnedText* text)
{if(text){if(text->text){volatile uint32_t* p=text->text;for(guint32 i=0;i<text->length;i++)p[i]=0;}free(text->text);free(text->spans);free(text);}}
