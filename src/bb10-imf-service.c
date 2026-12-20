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
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
static gint duplicate_fixture_injected;
#endif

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
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_RECEIVE_REJECT kind=%s reason=shape scalars=%u cursor=%d\n",kind==BB10_IME_PREEDIT?"preedit":"commit",text?text->length:0,cursor);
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
    gboolean fixture_start=kind==BB10_IME_PREEDIT && cursor==0 &&
        g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_RELATIVE_CURSOR_FIXTURE") && g_getenv("BB10_RESEARCH_CURSOR_FIXTURE");
    if(cursor!=1 && !fixture_start){
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_RECEIVE_REJECT kind=%s reason=cursor scalars=%u cursor=%d utf16=%u\n",kind==BB10_IME_PREEDIT?"preedit":"commit",text->length,cursor,utf16);
        return -1;
    }
    gboolean combined=g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_RICH_TRACE") && g_getenv("BB10_RESEARCH_IME_COMBINED_FIXTURE");
    gboolean snapshot_atomic=combined && g_getenv("BB10_RESEARCH_IME_PREEDIT_CONTEXT") && g_getenv("BB10_RESEARCH_IME_COMBINED_SNAPSHOT");
    guint offset=kind==BB10_IME_PREEDIT && !fixture_start?utf16:0;
    gboolean accepted=snapshot_atomic?bb10_ime_session_post_combined_snapshot(identity[0],identity[1],kind,text->text,text->length,offset,(const BB10IMESpan*)text->spans,text->spans_count,cursor):combined?bb10_ime_session_post_combined(identity[0],identity[1],kind,text->text,text->length,offset,(const BB10IMESpan*)text->spans,text->spans_count,cursor):bb10_ime_session_post(identity[0],identity[1],kind,text->text,text->length,offset);
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
    /* One controlled duplicate, for the isolated fixed-field test only. The
     * queue deep-copies text/spans and assigns a fresh producer revision. */
    if(accepted && snapshot_atomic && kind==BB10_IME_PREEDIT && text->length &&
       g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_PREEDIT_BARRIER") &&
       g_getenv("BB10_RESEARCH_IME_DUPLICATE_FIXTURE") && g_atomic_int_compare_and_exchange(&duplicate_fixture_injected,0,1)){
        gboolean duplicate=bb10_ime_session_post_combined_snapshot(identity[0],identity[1],kind,text->text,text->length,offset,(const BB10IMESpan*)text->spans,text->spans_count,cursor);
        g_printerr("IMF_DUPLICATE_FIXTURE accepted=%d\n",duplicate);
    }
#endif
    if(combined)g_printerr("IMF_COMBINED_ENQUEUE kind=%s accepted=%d scalars=%u spans=%u atomic_snapshot=%d\n",kind==BB10_IME_PREEDIT?"preedit":"commit",accepted,text->length,text->spans_count,snapshot_atomic);
    else if(g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_RICH_TRACE")){
        gboolean copied=bb10_ime_session_post_rich(identity[0],identity[1],kind,text->text,text->length,(const BB10IMESpan*)text->spans,text->spans_count,cursor);
        g_printerr("IMF_RICH_ENQUEUE kind=%s copied=%d scalars=%u spans=%u\n",kind==BB10_IME_PREEDIT?"preedit":"commit",copied,text->length,text->spans_count);
    }
    if(accepted && !snapshot_atomic && g_getenv("BB10_RESEARCH_IME_PREEDIT_CONTEXT")){
        BB10IMEEditorSnapshot* editor=bb10_ime_session_ref_editor(identity[0],identity[1]);
        gboolean updated=editor && bb10_ime_editor_snapshot_set_preedit(editor,kind==BB10_IME_PREEDIT?text->text:NULL,kind==BB10_IME_PREEDIT?text->length:0);
        if(editor)bb10_ime_editor_snapshot_unref(editor);
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_PREEDIT_CONTEXT accepted=%d updated=%d count=%u\n",accepted,updated,kind==BB10_IME_PREEDIT?text->length:0);
    }
    if(g_getenv("BB10_RESEARCH_SYSTEM_IME_TRACE")){
        /* Case classification only, never the printable value: it is the one
         * property the modifier fixes have to be judged on, and the surrounding
         * byte counts cannot show it. */
        char kase='N';
        if(text->length){guint32 c=text->text[0];kase=g_unichar_isupper(c)?'U':g_unichar_islower(c)?'L':(c<0x80?'A':'O');}
        g_printerr("IMF_CALLBACK kind=%s accepted=%d scalars=%u cursor_arg=%d case=%c\n",kind==BB10_IME_PREEDIT?"preedit":"commit",accepted,text->length,cursor,kase);
    }
    /* Zero means the callback was accepted into this experimental queue, not
     * that the asynchronous WebProcess edit has completed. The latter still
     * needs a correlated result protocol before this can be used for release. */
    return accepted?0:-1;
}
static int32_t receive_commit(const void* session,const NativeText* text,int32_t cursor)
{return receive_text(session,text,cursor,BB10_IME_COMMIT);}
static int32_t receive_preedit(const void* session,const NativeText* text,int32_t cursor)
{return receive_text(session,text,cursor,BB10_IME_PREEDIT);}
gboolean bb10_imf_research_cursor_fixture(guint32 pid,guint32 component,int32_t cursor)
{
    if(!pid || !component || (cursor!=0 && cursor!=1) || !g_getenv("BB10_RESEARCH_KEY_SELFTEST") ||
       !g_getenv("BB10_RESEARCH_IME_RELATIVE_CURSOR_FIXTURE") || !g_getenv("BB10_RESEARCH_CURSOR_FIXTURE"))return FALSE;
    const guint32 identity[2]={pid,component},value[]={'a',0x1f600,'b'};
    const NativeText text={value,3,NULL,0};
    return receive_preedit(identity,&text,cursor)==0;
}
/* A strictly controlled, initially empty single-composition diagnostic. The
 * native input client represents a valid empty spannable as a NULL return.
 * These are not general editor callbacks and must never be enabled in preview. */
static int32_t empty_probe_begin(const void* native)
{if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_BATCH kind=begin valid=%d time=%" G_GINT64_FORMAT "\n",!!native,g_get_monotonic_time());return 0;}
static int32_t empty_probe_end(const void* native)
{if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_BATCH kind=end valid=%d time=%" G_GINT64_FORMAT "\n",!!native,g_get_monotonic_time());return 0;}
static int32_t empty_probe_cursor(const void* native)
{if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_EMPTY_QUERY kind=cursor valid=%d\n",!!native);return 0;}
static NativeText* empty_probe_text(const void* native,int32_t count,int32_t flags)
{(void)count;(void)flags;if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_EMPTY_QUERY kind=text valid=%d\n",!!native);return NULL;}
static BB10IMEEditorSnapshot* snapshot_for_native(const void* native)
{
    if(!native)return NULL;
    guint32 identity[2];memcpy(identity,native,sizeof(identity));
    return bb10_ime_session_ref_editor(identity[0],identity[1]);
}
static gboolean scalar_region_fixture_enabled(void)
{return g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_SEQUENCED_FIXTURE") && g_getenv("BB10_RESEARCH_IME_COMPOSITION_FIXTURE") && g_getenv("BB10_RESEARCH_IME_SCALAR_REGION_FIXTURE");}
static int32_t snapshot_probe_cursor(const void* native)
{
    BB10IMEEditorSnapshot* editor=snapshot_for_native(native);guint32 cursor=0;
    gboolean available=editor && bb10_ime_editor_snapshot_cursor(editor,scalar_region_fixture_enabled()?BB10_IME_INDEX_SCALARS:BB10_IME_INDEX_UTF16,&cursor);
    if(editor)bb10_ime_editor_snapshot_unref(editor);
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_SNAPSHOT_QUERY kind=cursor available=%d position=%u\n",available,cursor);
    return available?(int32_t)cursor:0;
}
static NativeText* snapshot_probe_text(const void* native,int32_t count,int32_t flags,gboolean before)
{
    BB10IMEEditorSnapshot* editor=snapshot_for_native(native);BB10IMEOwnedText* result=NULL;
    gboolean available=editor && count>=0 && bb10_ime_editor_snapshot_text(editor,scalar_region_fixture_enabled()?BB10_IME_INDEX_SCALARS:BB10_IME_INDEX_UTF16,(guint32)count,before,&result);
    if(editor)bb10_ime_editor_snapshot_unref(editor);
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_SNAPSHOT_QUERY kind=%s available=%d requested=%d flags=%d length=%u\n",before?"before":"after",available,count,flags,result?result->length:0);
    if(!available)return NULL;
    if(!result->length){bb10_ime_owned_text_free(result);return NULL;}
    return (NativeText*)result;
}
static NativeText* snapshot_probe_before(const void* native,int32_t count,int32_t flags)
{return snapshot_probe_text(native,count,flags,TRUE);}
static NativeText* snapshot_probe_after(const void* native,int32_t count,int32_t flags)
{return snapshot_probe_text(native,count,flags,FALSE);}
static int32_t snapshot_probe_delete(const void* native,int32_t before,int32_t after)
{
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_SNAPSHOT_DELETE request before=%d after=%d\n",before,after);
    if(!native || before!=1 || after!=0)return -1;
    guint32 identity[2];memcpy(identity,native,sizeof(identity));BB10IMEEditorSnapshot* editor=bb10_ime_session_ref_editor(identity[0],identity[1]);
    gboolean sync=g_getenv("BB10_RESEARCH_IME_SYNC_DELETE")!=NULL;
    gboolean causal=sync && g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_IDENTITY_FENCE") && g_getenv("BB10_RESEARCH_IME_CAUSAL_DELETE");
    gboolean owner=editor && bb10_ime_editor_snapshot_is_owner_thread(editor);
    BB10IMECausalDelete request={0};guint64 token=0;
    gboolean pinyin=causal && scalar_region_fixture_enabled() && g_getenv("BB10_RESEARCH_IME_PINYIN_FIXTURE");
    gboolean generic=causal && scalar_region_fixture_enabled() && g_getenv("BB10_RESEARCH_IME_GENERIC_SCALAR_DELETE_FIXTURE");
    gboolean allowed=editor && (!sync || !owner) && (causal?(generic?bb10_ime_editor_snapshot_prepare_scalar_delete_fixture(editor,&request):pinyin?bb10_ime_editor_snapshot_prepare_pinyin_delete_fixture(editor,&request):bb10_ime_editor_snapshot_prepare_causal_delete(editor,&request)):bb10_ime_editor_snapshot_prepare_delete(editor,&token));
    if(causal && allowed)token=request.token;
    gboolean waiting=allowed && sync && bb10_ime_editor_snapshot_begin_wait(editor,token);
    gboolean accepted=allowed && (!sync || waiting) && bb10_ime_session_post_delete_tagged(identity[0],identity[1],1,0,token);
    bb10_ime_causal_delete_clear(&request);
    if(allowed)bb10_ime_editor_snapshot_finish_delete(editor,token,accepted);
    BB10IMEWaitResult result=BB10_IME_WAIT_FAILED;
    if(waiting){result=bb10_ime_editor_snapshot_wait_delete(editor,token,g_get_monotonic_time()+2000000);accepted=accepted && result==BB10_IME_WAIT_ACKNOWLEDGED;}
    if(result==BB10_IME_WAIT_TIMEOUT){gboolean cancelled=bb10_ime_session_cancel_queued(identity[0],identity[1],token);if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_TIMEOUT_CANCEL queued=%d\n",cancelled);}
    if(result==BB10_IME_WAIT_UNKNOWN && g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_SENT_OUTCOME_UNKNOWN snapshot_inactive=1\n");
    if(editor)bb10_ime_editor_snapshot_unref(editor);
    if(sync && g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_SYNC_DELETE owner=%d waiting=%d result=%d\n",owner,waiting,result);
    if(causal)g_printerr("IMF_CAUSAL_CALLBACK allowed=%d waiting=%d result=%d accepted=%d\n",allowed,waiting,result,accepted);
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_SNAPSHOT_DELETE allowed=%d accepted=%d\n",allowed,accepted);
    return accepted?0:-1;
}
/* Diagnostic only: observe the requested range without pretending it was set. */
static int32_t snapshot_probe_region_trace(const void* native,int32_t start,int32_t end)
{
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_REGION_TRACE valid=%d start=%d end=%d result=-1\n",!!native,start,end);
    return -1;
}
/* Restricted experiment: a complete ASCII range ending at the caret is
 * replaced by an equivalent preedit. This is not a general editor contract. */
static int32_t snapshot_probe_region_apply(const void* native,int32_t start,int32_t end)
{
    if(!native || start<0 || end<=start || !g_getenv("BB10_RESEARCH_IME_SYNC_DELETE"))return -1;
    guint32 identity[2];memcpy(identity,native,sizeof(identity));BB10IMEEditorSnapshot* editor=bb10_ime_session_ref_editor(identity[0],identity[1]);
    gboolean causal=g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_IDENTITY_FENCE") && g_getenv("BB10_RESEARCH_IME_REGION_NATIVE");
    gboolean scalar=causal && scalar_region_fixture_enabled();
    gboolean generic=!scalar && causal && g_getenv("BB10_RESEARCH_IME_SEQUENCED_FIXTURE") && g_getenv("BB10_RESEARCH_IME_COMPOSITION_FIXTURE") && g_getenv("BB10_RESEARCH_IME_ASCII_REGION_FIXTURE");
    gboolean followup=causal && g_getenv("BB10_RESEARCH_IME_SEQUENCED_FIXTURE") && g_getenv("BB10_RESEARCH_IME_COMPOSITION_FIXTURE") && start==0 && end==6;
    gboolean owner=editor && bb10_ime_editor_snapshot_is_owner_thread(editor);BB10IMEOwnedText* text=NULL;BB10IMECausalDelete request={0};guint64 token=0;
    gboolean allowed=editor && !owner && (causal?(scalar?bb10_ime_editor_snapshot_prepare_scalar_region_fixture(editor,(guint32)start,(guint32)end,&request):generic?bb10_ime_editor_snapshot_prepare_ascii_region_fixture(editor,(guint32)start,(guint32)end,&request):followup?bb10_ime_editor_snapshot_prepare_followup_region_fixture(editor,(guint32)start,(guint32)end,&request):bb10_ime_editor_snapshot_prepare_causal_region_fixture(editor,(guint32)start,(guint32)end,&request)):bb10_ime_editor_snapshot_prepare_region(editor,(guint32)start,(guint32)end,&text,&token));
    if(causal && allowed)token=request.token;
    gboolean waiting=allowed && bb10_ime_editor_snapshot_begin_wait(editor,token);
    const guint32 fixed[]={'t','e','s','t'};
    const guint32 fixed_followup[]={'T','e','s','t','h','a'};
    guint32* generic_text=NULL;gsize generic_length=0;
    if(generic && waiting && request.text && request.region_start<request.region_end && request.region_end<=request.length){
        generic_length=request.region_end-request.region_start;generic_text=g_try_new(guint32,generic_length);
        if(generic_text)for(gsize i=0;i<generic_length;i++)generic_text[i]=(guint8)request.text[request.region_start+i];
    }
    glong scalar_count=0;gunichar* scalar_text=scalar && waiting && request.text?g_utf8_to_ucs4(request.text,(glong)request.length,NULL,&scalar_count,NULL):NULL;
    gboolean scalar_valid=scalar_text && scalar_count>=0 && request.region_scalar_start<request.region_scalar_end && request.region_scalar_end<=(guint32)scalar_count;
    gboolean accepted=waiting && (causal?(scalar?scalar_valid && bb10_ime_session_post_unicode_region_tagged(identity[0],identity[1],scalar_text+request.region_scalar_start,request.region_scalar_end-request.region_scalar_start,token):generic?generic_text && bb10_ime_session_post_region_tagged(identity[0],identity[1],generic_text,generic_length,token):bb10_ime_session_post_region_tagged(identity[0],identity[1],followup?fixed_followup:fixed,followup?6:4,token)):bb10_ime_session_post_region_tagged(identity[0],identity[1],text->text,text->length,token));
    if(generic_text){volatile guint32* out=generic_text;for(gsize i=0;i<generic_length;i++)out[i]=0;g_free(generic_text);}
    if(scalar_text){volatile gunichar* out=scalar_text;for(glong i=0;i<=scalar_count;i++)out[i]=0;g_free(scalar_text);}
    bb10_ime_causal_delete_clear(&request);
    if(allowed)bb10_ime_editor_snapshot_finish_delete(editor,token,accepted);
    BB10IMEWaitResult result=BB10_IME_WAIT_FAILED;
    if(waiting){result=bb10_ime_editor_snapshot_wait_delete(editor,token,g_get_monotonic_time()+2000000);accepted=accepted && result==BB10_IME_WAIT_ACKNOWLEDGED;}
    if(result==BB10_IME_WAIT_TIMEOUT){gboolean cancelled=bb10_ime_session_cancel_queued(identity[0],identity[1],token);if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_TIMEOUT_CANCEL queued=%d\n",cancelled);}
    if(result==BB10_IME_WAIT_UNKNOWN && g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_SENT_OUTCOME_UNKNOWN snapshot_inactive=1\n");
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_REGION_APPLY start=%d end=%d owner=%d waiting=%d result=%d accepted=%d\n",start,end,owner,waiting,result,accepted);
    if(causal)g_printerr("IMF_REGION_CAUSAL allowed=%d waiting=%d result=%d accepted=%d\n",allowed,waiting,result,accepted);
    if(text)bb10_ime_owned_text_free(text);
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
    if(g_getenv("BB10_RESEARCH_SYSTEM_IME_TRACE"))g_printerr("IMF_KEY_CALLBACK accepted=%d pressed=%d transaction=%u time=%" G_GINT64_FORMAT "\n",accepted,key.pressed,key.transaction,g_get_monotonic_time());
    return 0;
}
static gint research_key_sequence;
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
gboolean bb10_imf_session_caret_probe(BB10IMFSession* session,int x,int y,int width,int height)
{
    if(!session || !session->focus_sent || !api.cursor_changed || x<0 || y<0 || width<0 || height<=0 || x>720 || y>720 || width>720-x || height>720-y)return FALSE;
    GMainContext* context=g_main_context_default();if(!g_main_context_acquire(context))return FALSE;
    if(session->retiring){g_main_context_release(context);return FALSE;}
    NativeCaret rect={x,y,x+width,y+height};int result=api.cursor_changed(session->native,&rect);
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_CARET_PROBE x=%d y=%d width=%d height=%d result=%d\n",x,y,width,height,result);
    g_main_context_release(context);return result==0;
}
static BB10IMFSession* open_with_editor_internal(BB10IMEDeliver deliver,BB10IMEDeliverKey deliver_key,BB10IMEDeliverDelete deliver_delete,BB10IMEDeliverRegion deliver_region,BB10IMEDeliverRich deliver_rich,BB10IMEDeliverCombined deliver_combined,gpointer data,GDestroyNotify destroy,BB10IMEEditorSnapshot* editor,gboolean predictive_text)
{
    GMainContext* context=g_main_context_default();
    if(!deliver || (editor && !deliver_delete) || !initialize() || !g_main_context_acquire(context)){if(destroy)destroy(data);return NULL;}
    BB10IMFSession* session=g_new0(BB10IMFSession,1);void* callbacks[26]={0};
    /* Q10's native plain TextField sends zero. The legacy style includes
     * the no-prediction and no-auto-correction flags. */
    session->focus_style=predictive_text?0:0x7c;
    callbacks[2]=(void*)receive_commit;callbacks[18]=(void*)receive_preedit;
    if(editor){
        callbacks[0]=(void*)empty_probe_begin;callbacks[3]=(void*)snapshot_probe_delete;callbacks[4]=(void*)empty_probe_end;callbacks[7]=(void*)snapshot_probe_cursor;
        callbacks[10]=(void*)snapshot_probe_after;callbacks[11]=(void*)snapshot_probe_before;
        if(g_getenv("BB10_RESEARCH_IME_REGION_APPLY") && deliver_region)callbacks[17]=(void*)snapshot_probe_region_apply;
        else if(g_getenv("BB10_RESEARCH_IME_REGION_TRACE"))callbacks[17]=(void*)snapshot_probe_region_trace;
    }else if(g_getenv("BB10_RESEARCH_EMPTY_EDITOR_PROBE")){
        callbacks[0]=(void*)empty_probe_begin;callbacks[4]=(void*)empty_probe_end;callbacks[7]=(void*)empty_probe_cursor;
        callbacks[10]=(void*)empty_probe_text;callbacks[11]=(void*)empty_probe_text;
    }
    if(deliver_key){callbacks[15]=(void*)receive_key;callbacks[16]=(void*)receive_key;}
    session->queue=bb10_ime_dispatch_new(context,deliver,data,destroy);
    if(session->queue && deliver_key && !bb10_ime_dispatch_set_key_receiver(session->queue,deliver_key)){
        bb10_ime_dispatch_close(session->queue);bb10_ime_dispatch_unref(session->queue);g_free(session);g_main_context_release(context);return NULL;
    }
    if(session->queue && deliver_delete && !bb10_ime_dispatch_set_delete_receiver(session->queue,deliver_delete)){
        bb10_ime_dispatch_close(session->queue);bb10_ime_dispatch_unref(session->queue);g_free(session);g_main_context_release(context);return NULL;
    }
    if(session->queue && deliver_region && !bb10_ime_dispatch_set_region_receiver(session->queue,deliver_region)){
        bb10_ime_dispatch_close(session->queue);bb10_ime_dispatch_unref(session->queue);g_free(session);g_main_context_release(context);return NULL;
    }
    if(session->queue && deliver_rich && !bb10_ime_dispatch_set_rich_receiver(session->queue,deliver_rich)){
        bb10_ime_dispatch_close(session->queue);bb10_ime_dispatch_unref(session->queue);g_free(session);g_main_context_release(context);return NULL;
    }
    if(session->queue && deliver_combined && !bb10_ime_dispatch_set_combined_receiver(session->queue,deliver_combined)){
        bb10_ime_dispatch_close(session->queue);bb10_ime_dispatch_unref(session->queue);g_free(session);g_main_context_release(context);return NULL;
    }
    guint64 epoch=session->queue?bb10_ime_dispatch_focus(session->queue):0;
    session->epoch=epoch;
    session->native=epoch?api.open(callbacks):NULL;
    if(session->native){guint32 identity[2];memcpy(identity,session->native,sizeof(identity));session->pid=identity[0];session->component=identity[1];}
    gboolean registered=session->native && session->pid==(guint32)getpid() && bb10_ime_session_register(session->pid,session->component,session->queue,epoch);
    gboolean editor_attached=!editor || (registered && bb10_ime_session_attach_editor(session->pid,session->component,editor));
    gboolean claim_ready=TRUE;
#if defined(BB10_RESEARCH_SESSION_CLAIM)
    if(g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_SESSION_CLAIM"))
        claim_ready=registered && editor_attached && editor && bb10_ime_session_claim_enable(session->pid,session->component,epoch)==BB10_CLAIM_OK;
#endif
    gboolean defer_focus=editor && g_getenv("BB10_RESEARCH_IME_FOCUS_REFRESH");
    if(registered && editor_attached && claim_ready && (defer_focus || bb10_imf_session_start_focus(session))){g_main_context_release(context);return session;}
    if(registered)bb10_ime_session_retire(session->pid,session->component);
    if(session->native)api.close(session->native);
    if(session->queue){bb10_ime_dispatch_close(session->queue);bb10_ime_dispatch_unref(session->queue);}
    else if(destroy)destroy(data);
    g_free(session);g_main_context_release(context);return NULL;
}
BB10IMFSession* bb10_imf_session_open_with_editor(BB10IMEDeliver deliver,BB10IMEDeliverKey key,BB10IMEDeliverDelete del,BB10IMEDeliverRegion region,BB10IMEDeliverRich rich,gpointer data,GDestroyNotify destroy,BB10IMEEditorSnapshot* editor)
{return open_with_editor_internal(deliver,key,del,region,rich,NULL,data,destroy,editor,g_getenv("BB10_RESEARCH_IMF_DEFAULT_TEXT_STYLE")!=NULL);}
BB10IMFSession* bb10_imf_session_open_web_editor(BB10IMEDeliver deliver,BB10IMEDeliverKey key,BB10IMEDeliverDelete del,BB10IMEDeliverRegion region,BB10IMEDeliverRich rich,gpointer data,GDestroyNotify destroy,BB10IMEEditorSnapshot* editor,gboolean predictive_text)
{return open_with_editor_internal(deliver,key,del,region,rich,NULL,data,destroy,editor,predictive_text);}
BB10IMFSession* bb10_imf_session_open_with_editor_combined(BB10IMEDeliver deliver,BB10IMEDeliverKey key,BB10IMEDeliverDelete del,BB10IMEDeliverRegion region,BB10IMEDeliverRich rich,BB10IMEDeliverCombined combined,gpointer data,GDestroyNotify destroy,BB10IMEEditorSnapshot* editor)
{return open_with_editor_internal(deliver,key,del,region,rich,combined,data,destroy,editor,g_getenv("BB10_RESEARCH_IMF_DEFAULT_TEXT_STYLE")!=NULL);}
BB10IMFSession* bb10_imf_session_open_with_key(BB10IMEDeliver deliver,BB10IMEDeliverKey deliver_key,gpointer data,GDestroyNotify destroy)
{return bb10_imf_session_open_with_editor(deliver,deliver_key,NULL,NULL,NULL,data,destroy,NULL);}
BB10IMFSession* bb10_imf_session_open(BB10IMEDeliver deliver,gpointer data,GDestroyNotify destroy)
{return bb10_imf_session_open_with_key(deliver,NULL,data,destroy);}
gboolean bb10_imf_session_test_key(BB10IMFSession* session,guint32* down_transaction,guint32* up_transaction)
{
    if(down_transaction)*down_transaction=0;
    if(up_transaction)*up_transaction=0;
    GMainContext* context=g_main_context_default();if(!session || !session->focus_sent || !g_main_context_acquire(context))return FALSE;
    if(session->retiring){g_main_context_release(context);return FALSE;}
    NativeKey event;memset(&event,0,sizeof(event));event.type=1;event.pid=session->pid;event.component=session->component;event.words[0]='a';
    guint32 down_id=(guint32)g_atomic_int_add(&transactions,1)+1,up_id=(guint32)g_atomic_int_add(&transactions,1)+1;
    if(down_transaction)*down_transaction=down_id;
    if(up_transaction)*up_transaction=up_id;
    event.id=1;event.transaction=down_id;int down=api.dispatch(&event);
    event.id=2;event.transaction=up_id;int up=down?-1:api.dispatch(&event);
    g_main_context_release(context);return !down && !up;
}
gboolean bb10_imf_session_test_alt_enter(BB10IMFSession* session,gboolean pressed,guint32* transaction)
{
    if(transaction)*transaction=0;
    if(!session || !session->focus_sent || (pressed!=FALSE && pressed!=TRUE))return FALSE;
    GMainContext* context=g_main_context_default();if(!g_main_context_acquire(context))return FALSE;
    if(session->retiring){g_main_context_release(context);return FALSE;}
    NativeKey event;memset(&event,0,sizeof(event));event.id=pressed?1:2;event.type=1;event.pid=session->pid;event.component=session->component;
    event.transaction=(guint32)g_atomic_int_add(&transactions,1)+1;
    /* Native TextField observation for Alt+Return on this Q10: both key words
     * held the Return cap, and the third had Alt bit 4 on both press and
     * release. Some presses also had bit 0x400 (QNX Alt lock); the Cascades
     * host does not expose that lock state, so do not invent it. Other fields
     * and switching semantics remain unproved. Isolated diagnostic only. */
    event.words[0]=0xf00d;event.words[1]=0xf00d;event.words[2]=4;
    if(transaction)*transaction=event.transaction;
    int result=api.dispatch(&event);g_main_context_release(context);return !result;
}
gboolean bb10_imf_session_test_alt_modifier(BB10IMFSession* session,gboolean pressed,guint32 cap,guint32 modifiers)
{
    if(!session || !session->focus_sent || (pressed!=FALSE && pressed!=TRUE) || (cap!=0xf0e9 && cap!=0xf0ea) || (modifiers & ~IMF_KEY_MODIFIER_MASK))return FALSE;
    GMainContext* context=g_main_context_default();if(!g_main_context_acquire(context))return FALSE;
    if(session->retiring){g_main_context_release(context);return FALSE;}
    NativeKey event;memset(&event,0,sizeof(event));event.id=pressed?1:2;event.type=1;event.pid=session->pid;event.component=session->component;
    event.transaction=(guint32)g_atomic_int_add(&transactions,1)+1;event.words[0]=event.words[1]=cap;event.words[2]=modifiers;
    int result=api.dispatch(&event);g_main_context_release(context);return !result;
}
guint32 bb10_imf_session_next_transaction(void)
{
    guint32 id=(guint32)g_atomic_int_add(&transactions,1)+1;
    if(!id)id=(guint32)g_atomic_int_add(&transactions,1)+1;
    return id;
}
gboolean bb10_imf_session_test_send_key(BB10IMFSession* session,gboolean pressed,guint32 cap,guint32 symbol,guint32 modifiers,guint32 transaction)
{
    if(!session || !session->focus_sent || (pressed!=FALSE && pressed!=TRUE) || !cap || !transaction || (modifiers & ~IMF_KEY_MODIFIER_MASK)){
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_SEND_SKIP reason=%s cap=0x%x mod=0x%x\n",
            !session?"session":!session->focus_sent?"focus":(modifiers & ~IMF_KEY_MODIFIER_MASK)?"modifiers":"shape",cap,modifiers);
        return FALSE;
    }
    GMainContext* context=g_main_context_default();if(!g_main_context_acquire(context))return FALSE;
    if(session->retiring){g_main_context_release(context);return FALSE;}
    NativeKey event;memset(&event,0,sizeof(event));event.id=pressed?1:2;event.type=1;event.pid=session->pid;event.component=session->component;
    event.transaction=transaction;event.words[0]=cap;event.words[1]=symbol;event.words[2]=modifiers;
    /* Native Q10 TextField physical-key events consistently carried 2 in the
     * serialized offset-64 source field. Other metadata is still unproved. */
    event.words[9]=2;
    if(g_getenv("BB10_RESEARCH_IME_EVENT_METADATA")){
        /* Diagnostic hypothesis only: the native trace showed an increasing
         * word and a 64-bit value near CLOCK_MONOTONIC. This is not the
         * original Screen event and must not be used as a production ABI. */
        event.words[3]=(guint32)g_atomic_int_add(&research_key_sequence,1)+1;
        guint64 monotonic_ns=(guint64)g_get_monotonic_time()*1000u;
        event.words[5]=(guint32)monotonic_ns;event.words[6]=(guint32)(monotonic_ns>>32);
    }
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_SEND pressed=%d transaction=%u time=%" G_GINT64_FORMAT "\n",pressed,transaction,g_get_monotonic_time());
    int result=api.dispatch(&event);g_main_context_release(context);return !result;
}
gboolean bb10_imf_session_close(BB10IMFSession* session)
{
    if(!session)return TRUE;
    GMainContext* context=g_main_context_default();
    if(!g_main_context_acquire(context)){g_warning("IMF test close requires owner context");return FALSE;}
    bb10_ime_session_retire(session->pid,session->component);bb10_ime_dispatch_blur(session->queue);
    if(session->focus_sent)focus_event(session,2);
    api.close(session->native);
    bb10_ime_dispatch_close(session->queue);bb10_ime_dispatch_unref(session->queue);
    if(g_getenv("BB10_RESEARCH_SYSTEM_IME_TRACE"))g_printerr("IMF_SESSION closed\n");
    g_free(session);g_main_context_release(context);return TRUE;
}
gboolean bb10_imf_session_identity(BB10IMFSession* session,guint32* pid,guint32* component,guint64* epoch)
{
    if(!session || !pid || !component || !epoch || !g_main_context_is_owner(g_main_context_default()))return FALSE;
    *pid=session->pid;*component=session->component;*epoch=session->epoch;
    return *pid && *component && *epoch;
}
gboolean bb10_imf_session_close_if_idle(BB10IMFSession* session)
{
    if(!session)return TRUE;
    GMainContext* context=g_main_context_default();
    if(!g_main_context_acquire(context))return FALSE;
    session->retiring=TRUE;
    /* Retirement is intentionally irreversible even if a callback is still
     * on the stack: late native callbacks must not enter the old route. */
    bb10_ime_session_retire(session->pid,session->component);
    bb10_ime_dispatch_blur(session->queue);
    if(!bb10_ime_dispatch_close_if_idle(session->queue)){
        g_main_context_release(context);return FALSE;
    }
    if(session->focus_sent)focus_event(session,2);
    api.close(session->native);
    bb10_ime_dispatch_unref(session->queue);
    if(g_getenv("BB10_RESEARCH_SYSTEM_IME_TRACE"))g_printerr("IMF_SESSION idle_closed\n");
    g_free(session);g_main_context_release(context);return TRUE;
}
