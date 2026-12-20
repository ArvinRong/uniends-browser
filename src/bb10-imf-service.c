#include "bb10-imf-service.h"
#include "bb10-ime-session-registry.h"
#include <dlfcn.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

/* The input representation and two callback slots were separately checked
 * against the phone library. Remaining IMF operations are not implemented. */
typedef struct {const guint32* text;guint32 length;const void* spans;guint32 spans_count;} NativeText;
typedef struct {guint32 id,type,pid,component,transaction,unknown20,unknown24,padding;guint64 style;guint32 unknown40,unknown44;} NativeFocus;
typedef struct {guint32 id,type,pid,component,transaction,unknown20,unknown24,words[11];} NativeKey;
G_STATIC_ASSERT(sizeof(void*)!=4 || (sizeof(NativeText)==16 && offsetof(NativeText,spans)==8));
G_STATIC_ASSERT(sizeof(NativeFocus)==48 && offsetof(NativeFocus,style)==32);
G_STATIC_ASSERT(sizeof(NativeKey)==72 && offsetof(NativeKey,words)==28);
G_STATIC_ASSERT(sizeof(NativeText)==sizeof(BB10IMEOwnedText) && offsetof(NativeText,spans)==offsetof(BB10IMEOwnedText,spans));
struct BB10IMFSession {const void* native;guint32 pid,component;guint64 epoch,focus_style;BB10IMEDispatch* queue;gboolean focus_sent,retiring;};
typedef struct {int32_t left,top,right,bottom;} NativeCaret;
typedef struct {void* library;int (*init)(void);const void* (*open)(void*);void (*close)(const void*);int (*dispatch)(void*);int (*cursor_changed)(const void*,const NativeCaret*);} IMFAPI;
static IMFAPI api;
static gsize api_state;
static gint transactions;
/* Shift, Ctrl, Alt plus the three lock bits those same keys report while they
 * are held (sys/keycodes.h KEYMODBIT_*_LOCK: 0x100, 0x200, 0x400). The Screen
 * event spells a held Shift as SHIFT_LOCK on the keys that follow, so a word
 * carrying a lock bit is a real state, not noise to strip. The browser
 * normalizes to the transient bits before sending; this mask keeps the event
 * shape check from rejecting a raw word either way. */
#define IMF_KEY_MODIFIER_MASK 0x707u

static gboolean initialize(void)
{
    if(g_once_init_enter(&api_state)){
        api.library=dlopen("libinput_client.so.1",RTLD_NOW|RTLD_LOCAL);
        if(api.library){
            api.init=(int(*)(void))dlsym(api.library,"imf_client_init");
            api.open=(const void*(*)(void*))dlsym(api.library,"ictrl_open_session");
            api.close=(void(*)(const void*))dlsym(api.library,"ictrl_close_session");
            api.dispatch=(int(*)(void*))dlsym(api.library,"ictrl_dispatch_event");
            api.cursor_changed=(int(*)(const void*,const NativeCaret*))dlsym(api.library,"ictrl_cursor_changed");
        }
        /* Keep this reference and initialization for the test process lifetime:
         * close_session alone does not prove that callbacks have stopped. */
        gboolean ok=api.init && api.open && api.close && api.dispatch && api.init()==0;
        g_once_init_leave(&api_state,ok?1:2);
    }
    return api_state==1;
}
static int32_t receive_text(const void* native,const NativeText* text,int32_t cursor,BB10IMEMessage kind)
{
    if(!native || !text || (text->length && !text->text) || text->length>4096 || cursor<0){
        return -1;
    }
    guint32 identity[2];memcpy(identity,native,sizeof(identity));guint utf16=0;
    for(guint32 i=0;i<text->length;i++){
        guint32 c=text->text[i];if(!c || !g_unichar_validate(c))return -1;utf16+=c>0xffff?2:1;
    }
    /* This argument is not the caret inside the composing string: the device
     * sends 1 for every preedit and every commit, whatever the length. It
     * behaves like an "argument present" flag, so it cannot be validated
     * against the text. Rejecting an empty preedit or an empty commit was a
     * real defect: an empty one is exactly how the input service cancels a
     * composition, and the rejected cancel is why backspace could not remove
     * the last letter and why the candidate bar stayed up. */
    if(cursor!=1)return -1;
    guint offset=kind==BB10_IME_PREEDIT?utf16:0;
    /* Acknowledge queue acceptance. The WebProcess applies edits asynchronously. */
    gboolean accepted=bb10_ime_session_post(identity[0],identity[1],kind,text->text,text->length,offset);
    return accepted?0:-1;
}
static int32_t receive_commit(const void* session,const NativeText* text,int32_t cursor)
{return receive_text(session,text,cursor,BB10_IME_COMMIT);}
static int32_t receive_preedit(const void* session,const NativeText* text,int32_t cursor)
{return receive_text(session,text,cursor,BB10_IME_PREEDIT);}
static int32_t begin_edit(const void* native)
{return 0;}
static int32_t end_edit(const void* native)
{return 0;}
static BB10IMEEditorSnapshot* snapshot_for_native(const void* native)
{
    if(!native)return NULL;
    guint32 identity[2];memcpy(identity,native,sizeof(identity));
    return bb10_ime_session_ref_editor(identity[0],identity[1]);
}
static int32_t snapshot_cursor(const void* native)
{
    BB10IMEEditorSnapshot* editor=snapshot_for_native(native);guint32 cursor=0;
    gboolean available=editor && bb10_ime_editor_snapshot_cursor(editor,BB10_IME_INDEX_UTF16,&cursor);
    if(editor)bb10_ime_editor_snapshot_unref(editor);
    return available?(int32_t)cursor:0;
}
static NativeText* snapshot_text(const void* native,int32_t count,int32_t flags,gboolean before)
{
    BB10IMEEditorSnapshot* editor=snapshot_for_native(native);BB10IMEOwnedText* result=NULL;
    gboolean available=editor && count>=0 && bb10_ime_editor_snapshot_text(editor,BB10_IME_INDEX_UTF16,(guint32)count,before,&result);
    if(editor)bb10_ime_editor_snapshot_unref(editor);
    if(!available)return NULL;
    if(!result->length){bb10_ime_owned_text_free(result);return NULL;}
    return (NativeText*)result;
}
static NativeText* snapshot_before(const void* native,int32_t count,int32_t flags)
{return snapshot_text(native,count,flags,TRUE);}
static NativeText* snapshot_after(const void* native,int32_t count,int32_t flags)
{return snapshot_text(native,count,flags,FALSE);}
static int32_t snapshot_delete(const void* native,int32_t before,int32_t after)
{
    if(!native || before!=1 || after!=0)return -1;
    guint32 identity[2];memcpy(identity,native,sizeof(identity));BB10IMEEditorSnapshot* editor=bb10_ime_session_ref_editor(identity[0],identity[1]);
    guint64 token=0;
    gboolean allowed=editor && bb10_ime_editor_snapshot_prepare_delete(editor,&token);
    gboolean accepted=allowed && bb10_ime_session_post_delete_tagged(identity[0],identity[1],1,0,token);
    if(allowed)bb10_ime_editor_snapshot_finish_delete(editor,token,accepted);
    if(editor)bb10_ime_editor_snapshot_unref(editor);
    return accepted?0:-1;
}
static int32_t receive_key(const void* native,const void* value)
{
    if(!native || !value)return 0;
    guint32 identity[2],header[2];memcpy(identity,native,sizeof(identity));memcpy(header,value,sizeof(header));
    if(header[1]!=1 || (header[0]!=1 && header[0]!=2))return 0;
    NativeKey event;memcpy(&event,value,sizeof(event));
    if(event.pid!=identity[0] || event.component!=identity[1])return 0;
    /* The phone callback selects offset 28 or, when zero, offset 32. The
     * remaining field semantics are unknown; this does not replay to WPE. */
    BB10IMEKey key={0,event.words[0]?event.words[0]:event.words[1],0,header[0]==1,event.transaction};
    gboolean accepted=bb10_ime_session_post_key(identity[0],identity[1],&key);
    return 0;
}
static int focus_event(BB10IMFSession* session,guint32 id)
{
    NativeFocus event;memset(&event,0,sizeof(event));event.id=id;event.type=4;event.pid=session->pid;event.component=session->component;event.transaction=(guint32)g_atomic_int_add(&transactions,1)+1;
    event.style=session->focus_style;
    return api.dispatch(&event);
}
gboolean bb10_imf_session_start_focus(BB10IMFSession* session)
{
    if(!session)return FALSE;
    GMainContext* context=g_main_context_default();if(!g_main_context_acquire(context))return FALSE;
    if(session->retiring){g_main_context_release(context);return FALSE;}
    gboolean ok=session->focus_sent || focus_event(session,1)==0;
    if(ok)session->focus_sent=TRUE;
    g_main_context_release(context);return ok;
}
gboolean bb10_imf_session_reclaim_focus(BB10IMFSession* session)
{
    if(!session)return FALSE;
    GMainContext* context=g_main_context_default();
    if(!g_main_context_acquire(context))return FALSE;
    /* A native auxiliary editor can become the service's target even
     * while WPE still has a live, focused DOM editor. Keep its snapshot
     * and transaction identity when restoring the system's target. */
    gboolean ok=!session->retiring && session->focus_sent && focus_event(session,1)==0;
    g_main_context_release(context);
    return ok;
}
BB10IMFSession* bb10_imf_session_open_web_editor(BB10IMEDeliver deliver,BB10IMEDeliverKey deliver_key,BB10IMEDeliverDelete deliver_delete,gpointer data,GDestroyNotify destroy,BB10IMEEditorSnapshot* editor,gboolean predictive_text)
{
    GMainContext* context=g_main_context_default();
    if(!deliver || (editor && !deliver_delete) || !initialize() || !g_main_context_acquire(context)){if(destroy)destroy(data);return NULL;}
    BB10IMFSession* session=g_new0(BB10IMFSession,1);void* callbacks[26]={0};
    /* Q10's native plain TextField sends zero. The legacy style includes
     * the no-prediction and no-auto-correction flags. */
    session->focus_style=predictive_text?0:0x7c;
    callbacks[2]=(void*)receive_commit;callbacks[18]=(void*)receive_preedit;
    if(editor){
        callbacks[0]=(void*)begin_edit;callbacks[3]=(void*)snapshot_delete;callbacks[4]=(void*)end_edit;callbacks[7]=(void*)snapshot_cursor;
        callbacks[10]=(void*)snapshot_after;callbacks[11]=(void*)snapshot_before;
    }
    if(deliver_key){callbacks[15]=(void*)receive_key;callbacks[16]=(void*)receive_key;}
    session->queue=bb10_ime_dispatch_new(context,deliver,data,destroy);
    if(session->queue && deliver_key && !bb10_ime_dispatch_set_key_receiver(session->queue,deliver_key)){
        bb10_ime_dispatch_close(session->queue);bb10_ime_dispatch_unref(session->queue);g_free(session);g_main_context_release(context);return NULL;
    }
    if(session->queue && deliver_delete && !bb10_ime_dispatch_set_delete_receiver(session->queue,deliver_delete)){
        bb10_ime_dispatch_close(session->queue);bb10_ime_dispatch_unref(session->queue);g_free(session);g_main_context_release(context);return NULL;
    }
    guint64 epoch=session->queue?bb10_ime_dispatch_focus(session->queue):0;
    session->epoch=epoch;
    session->native=epoch?api.open(callbacks):NULL;
    if(session->native){guint32 identity[2];memcpy(identity,session->native,sizeof(identity));session->pid=identity[0];session->component=identity[1];}
    gboolean registered=session->native && session->pid==(guint32)getpid() && bb10_ime_session_register(session->pid,session->component,session->queue,epoch);
    gboolean editor_attached=!editor || (registered && bb10_ime_session_attach_editor(session->pid,session->component,editor));
    if(registered && editor_attached && bb10_imf_session_start_focus(session)){g_main_context_release(context);return session;}
    if(registered)bb10_ime_session_retire(session->pid,session->component);
    if(session->native)api.close(session->native);
    if(session->queue){bb10_ime_dispatch_close(session->queue);bb10_ime_dispatch_unref(session->queue);}
    else if(destroy)destroy(data);
    g_free(session);g_main_context_release(context);return NULL;
}
guint32 bb10_imf_session_next_transaction(void)
{
    guint32 id=(guint32)g_atomic_int_add(&transactions,1)+1;
    if(!id)id=(guint32)g_atomic_int_add(&transactions,1)+1;
    return id;
}
gboolean bb10_imf_session_send_key(BB10IMFSession* session,gboolean pressed,guint32 cap,guint32 symbol,guint32 modifiers,guint32 transaction)
{
    if(!session || !session->focus_sent || (pressed!=FALSE && pressed!=TRUE) || !cap || !transaction || (modifiers & ~IMF_KEY_MODIFIER_MASK)){
        return FALSE;
    }
    GMainContext* context=g_main_context_default();if(!g_main_context_acquire(context))return FALSE;
    if(session->retiring){g_main_context_release(context);return FALSE;}
    NativeKey event;memset(&event,0,sizeof(event));event.id=pressed?1:2;event.type=1;event.pid=session->pid;event.component=session->component;
    event.transaction=transaction;event.words[0]=cap;event.words[1]=symbol;event.words[2]=modifiers;
    /* Native Q10 TextField physical-key events consistently carried 2 in the
     * serialized offset-64 source field. Other metadata is still unproved. */
    event.words[9]=2;
    int result=api.dispatch(&event);g_main_context_release(context);return !result;
}
gboolean bb10_imf_session_close(BB10IMFSession* session)
{
    if(!session)return TRUE;
    GMainContext* context=g_main_context_default();
    if(!g_main_context_acquire(context)){g_warning("IMF close requires owner context");return FALSE;}
    bb10_ime_session_retire(session->pid,session->component);bb10_ime_dispatch_blur(session->queue);
    if(session->focus_sent)focus_event(session,2);
    api.close(session->native);
    bb10_ime_dispatch_close(session->queue);bb10_ime_dispatch_unref(session->queue);
    g_free(session);g_main_context_release(context);return TRUE;
}
