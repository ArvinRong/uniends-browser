/* WPE editor adapter. Session callbacks are delivered on the owning GLib context. */
#include "bb10-ime-offsets.h"
#include "bb10-imf-service.h"
#include "bb10-ime-key-ledger.h"
#include "bb10-ime-chord.h"
#include <stdbool.h>
#include <string.h>
#include <sys/keycodes.h>
G_STATIC_ASSERT(BB10IMENumLock==KEYMOD_NUM_LOCK);
typedef struct _BB10WPEInputMethod {
    WPEInputMethodContext parent;
    gchar* text;
    guint cursor, generation;
    gboolean focused, active, web_editor_predictive;
    BB10IMFSession* native_session;
    BB10IMEKeyLedger* key_ledger;
    BB10IMEEditorSnapshot* editor;
    unsigned shifted_literal_cap;
    BB10IMEPunctuation punctuation;
} BB10WPEInputMethod;
typedef struct _BB10WPEInputMethodClass { WPEInputMethodContextClass parent; } BB10WPEInputMethodClass;
G_DEFINE_TYPE(BB10WPEInputMethod,bb10_wpe_input_method,WPE_TYPE_INPUT_METHOD_CONTEXT)
static int bb10_ime_update(WPEInputMethodContext*,const char*,unsigned);
static int bb10_ime_commit(WPEInputMethodContext*,const char*);
typedef struct {GWeakRef context;} NativeReceiver;
static void native_receiver_free(gpointer data){NativeReceiver* receiver=data;g_weak_ref_clear(&receiver->context);g_free(receiver);}
static void native_receiver_deliver(BB10IMEMessage kind,const char* text,guint cursor,gpointer data)
{
    NativeReceiver* receiver=data;WPEInputMethodContext* context=g_weak_ref_get(&receiver->context);if(!context)return;
    if(kind==BB10_IME_PREEDIT)bb10_ime_update(context,text,cursor);else bb10_ime_commit(context,text);
    g_object_unref(context);
}
static void native_receiver_key(const BB10IMEKey* key,gpointer data)
{
    NativeReceiver* receiver=data;WPEInputMethodContext* context=g_weak_ref_get(&receiver->context);if(!context)return;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(ime->focused){
        BB10IMEOriginalKey original;
        gboolean replay=bb10_ime_key_ledger_take(ime->key_ledger,key->transaction,key->symbol,key->pressed,&original);
        if(replay){
            WPEView* view=wpe_input_method_context_get_view(context);
            if(view)bb10_wpe_replay_qnx_key(view,original.pressed,original.cap,original.symbol,original.modifiers);
        }}
    g_object_unref(context);
}
static void native_receiver_delete(guint before,guint after,guint64 operation,gpointer data)
{
    NativeReceiver* receiver=data;WPEInputMethodContext* context=g_weak_ref_get(&receiver->context);if(!context)return;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(ime->focused && before==1 && !after && ime->editor && bb10_ime_editor_snapshot_mark_sent(ime->editor,operation)){
        g_signal_emit_by_name(context,"delete-surrounding",-1,1u);
    }
    g_object_unref(context);
}
static void ime_preedit(WPEInputMethodContext* context,char** text,GList** underlines,guint* cursor)
{
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(text)*text=g_strdup(ime->text ? ime->text : "");
    if(underlines){
        *underlines=NULL;
    }
    if(cursor)*cursor=ime->cursor;
}
static void ime_clear(BB10WPEInputMethod* ime)
{
    gboolean had=ime->active;ime->active=FALSE;ime->cursor=0;g_clear_pointer(&ime->text,g_free);ime->generation++;
    if(had)g_signal_emit_by_name(ime,"preedit-finished");
}
static gboolean ime_web_editor_predictive(WPEInputMethodContext* context)
{
    WPEInputPurpose purpose=wpe_input_method_context_get_input_purpose(context);
    WPEInputHints hints=wpe_input_method_context_get_input_hints(context);
    if(hints & WPE_INPUT_HINT_PRIVATE)return FALSE;
    return purpose==WPE_INPUT_PURPOSE_FREE_FORM || purpose==WPE_INPUT_PURPOSE_ALPHA ||
        purpose==WPE_INPUT_PURPOSE_NAME || purpose==WPE_INPUT_PURPOSE_SEARCH;
}
static void ime_focus_in(WPEInputMethodContext* context) {
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;if(ime->focused)return;
    if(ime->native_session){if(!bb10_imf_session_close(ime->native_session))return;ime->native_session=NULL;}
    if(ime->editor){
        bb10_ime_editor_snapshot_invalidate(ime->editor);
        bb10_ime_editor_snapshot_unref(ime->editor);
    }
    ime->focused=TRUE;
    bb10_ime_key_ledger_clear(ime->key_ledger);
    NativeReceiver* receiver=g_new0(NativeReceiver,1);
    g_weak_ref_init(&receiver->context,context);
    ime->editor=bb10_ime_editor_snapshot_new();
    bb10_ime_editor_snapshot_apply(ime->editor,"",0,0,0);
    ime->web_editor_predictive=ime_web_editor_predictive(context);
    ime->native_session=bb10_imf_session_open_web_editor(native_receiver_deliver,native_receiver_key,
        native_receiver_delete,receiver,native_receiver_free,ime->editor,ime->web_editor_predictive);
}
static void ime_focus_out(WPEInputMethodContext* context)
{
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    ime->focused=FALSE;
    ime->shifted_literal_cap=0;
    memset(&ime->punctuation,0,sizeof(ime->punctuation));
    bb10_ime_key_ledger_clear(ime->key_ledger);
    if(ime->editor)bb10_ime_editor_snapshot_invalidate(ime->editor);
    gboolean closed=!ime->native_session || bb10_imf_session_close(ime->native_session);
    if(closed)ime->native_session=NULL;
    /* Retiring the native route can reveal an in-flight unknown after the
     * first invalidation. Keep the snapshot if close must be retried. */
    if(ime->editor && closed){
        bb10_ime_editor_snapshot_unref(ime->editor);ime->editor=NULL;
    }
    ime_clear(ime);
}
static void ime_reset(WPEInputMethodContext* context) { ime_clear((BB10WPEInputMethod*)context); }
static void ime_finalize(GObject* object)
{BB10WPEInputMethod* ime=(BB10WPEInputMethod*)object;if(ime->editor)bb10_ime_editor_snapshot_invalidate(ime->editor);if(ime->native_session)bb10_imf_session_close(ime->native_session);if(ime->editor)bb10_ime_editor_snapshot_unref(ime->editor);bb10_ime_key_ledger_free(ime->key_ledger);g_free(ime->text);G_OBJECT_CLASS(bb10_wpe_input_method_parent_class)->finalize(object);}
static void ime_set_surrounding(WPEInputMethodContext* context,const gchar* text,guint length,guint cursor,guint selection)
{
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;if(!ime->focused || !ime->editor || !text)return;
    gsize bytes=length;if(length==G_MAXUINT){const char* end=memchr(text,0,16385);if(!end)return;bytes=(gsize)(end-text);}
    bb10_ime_editor_snapshot_apply(ime->editor,text,bytes,cursor,selection);
}
static void bb10_wpe_input_method_class_init(BB10WPEInputMethodClass* klass)
{
    G_OBJECT_CLASS(klass)->finalize=ime_finalize;
    WPEInputMethodContextClass* context=WPE_INPUT_METHOD_CONTEXT_CLASS(klass);
    context->get_preedit_string=ime_preedit;context->focus_in=ime_focus_in;context->focus_out=ime_focus_out;context->set_surrounding=ime_set_surrounding;context->reset=ime_reset;
}
static void ime_web_editor_type_changed(WPEInputMethodContext* context,GParamSpec* spec,gpointer data)
{
    (void)spec;(void)data;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(!ime->focused || !ime->editor || !ime->native_session ||
        ime->web_editor_predictive==ime_web_editor_predictive(context))return;
    /* WebKit can switch directly between two editable elements without a
     * focus-out. Retire the old candidate session before using a new style. */
    ime_focus_out(context);
    ime_focus_in(context);
}
static void bb10_wpe_input_method_init(BB10WPEInputMethod* ime) {ime->key_ledger=bb10_ime_key_ledger_new();g_signal_connect(ime,"notify::input-purpose",G_CALLBACK(ime_web_editor_type_changed),NULL);g_signal_connect(ime,"notify::input-hints",G_CALLBACK(ime_web_editor_type_changed),NULL);}
static WPEInputMethodContext* bb10_ime_new(WPEView* view)
{return WPE_INPUT_METHOD_CONTEXT(g_object_new(bb10_wpe_input_method_get_type(),"view",view,NULL));}
static gboolean bb10_ime_reclaim_focus(WPEInputMethodContext* context)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()))return FALSE;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    return ime->focused && bb10_imf_session_reclaim_focus(ime->native_session);
}
static int bb10_ime_update(WPEInputMethodContext* context,const char* text,unsigned cursor)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) || !text || !g_utf8_validate(text,-1,NULL))return 0;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;if(!ime->focused)return 0;
    gsize byte=0;if(!bb10_ime_utf16_to_byte(text,strlen(text),cursor,&byte))return 0;
    g_object_ref(ime);gboolean start=!ime->active;ime->active=TRUE;g_free(ime->text);ime->text=g_strdup(text);ime->cursor=cursor;guint generation=++ime->generation;
    if(start)g_signal_emit_by_name(ime,"preedit-started");
    if(ime->active && ime->generation==generation)g_signal_emit_by_name(ime,"preedit-changed");
    g_object_unref(ime);return 1;
}
static int bb10_ime_commit(WPEInputMethodContext* context,const char* text)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) || !text || !g_utf8_validate(text,-1,NULL))return 0;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;if(!ime->focused)return 0;
    g_object_ref(ime);gboolean had=ime->active;ime->active=FALSE;ime->cursor=0;g_clear_pointer(&ime->text,g_free);guint generation=++ime->generation;
    g_signal_emit_by_name(ime,"committed",text);
    if(had && ime->generation==generation)g_signal_emit_by_name(ime,"preedit-finished");
    g_object_unref(ime);return 1;
}
/* Shift plus a printable key must produce the shifted character. The input
 * service does not do that: it treats a Latin letter as pinyin input and
 * answers with the lowercase scalar regardless of the modifier word we send
 * (device log: Shift+s arrived as cap=0x73 sym=0x53 with mod=0x100/norm=0x1
 * and the field received "s"). The Screen event already carries the shifted
 * scalar in `symbol`, so deliver the pair to WebKit directly and keep the key
 * away from the service: sending it to both would insert the character twice.
 *
 * The same rule covers Alt literals outside predictive fields. In ordinary
 * text, the active input method gets first choice of punctuation width. */
static gboolean bb10_ime_shifted_literal(unsigned cap,unsigned symbol,unsigned qnx_modifiers)
{
    if(qnx_modifiers & 0x2u)return FALSE;
    gboolean shift=(qnx_modifiers & 0x1u)!=0,alt=(qnx_modifiers & 0x4u)!=0;
    if(!shift && !alt)return FALSE;
    /* Alt is the printed alternate character on this keyboard and the device
     * resolves it for us (log: Alt+j arrived as cap=0x6a sym=0x3b, i.e. ';',
     * Alt+d as cap=0x64 sym=0x35). Trust that scalar only when it really
     * differs from the plain key, so a bare Alt or Alt+Return keeps its chord
     * meaning instead of turning into text. */
    if(!shift && symbol==cap)return FALSE;
    if(cap>=0xf0e1u && cap<=0xf0eau)return FALSE;
    switch(cap){
    case KEYCODE_RETURN:case KEYCODE_BACKSPACE:case KEYCODE_DELETE:case KEYCODE_TAB:case KEYCODE_ESCAPE:
    case KEYCODE_LEFT:case KEYCODE_RIGHT:case KEYCODE_UP:case KEYCODE_DOWN:case KEYCODE_HOME:case KEYCODE_END:
    case KEYCODE_PG_UP:case KEYCODE_PG_DOWN:return FALSE;
    default:break;
    }
    return symbol>=0x20u && symbol!=0x7fu && g_unichar_validate(symbol) && !g_unichar_iscntrl(symbol);
}
static int bb10_ime_physical_key(WPEInputMethodContext* context,int pressed,unsigned cap,unsigned symbol,unsigned qnx_modifiers,unsigned wpe_modifiers)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) || (pressed!=0 && pressed!=1))return 0;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(!ime->focused || !ime->native_session)return 0;
    /* A release must follow the same route as its press even when the user
     * lets go of Shift first, or WebKit keeps a latched modifier. */
    unsigned punctuation=bb10_ime_punctuation(&ime->punctuation,ime->web_editor_predictive,
        pressed,cap,symbol,qnx_modifiers&KEYMOD_ALT,qnx_modifiers&KEYMOD_CTRL);
    if(punctuation){
        symbol=punctuation;
        /* Preserve the actual layer for IMF. The Classic's long-Alt layer
         * carries NUM_LOCK alone. Only strip modifiers for DOM replay. */
        wpe_modifiers&=~(WPE_MODIFIER_KEYBOARD_SHIFT|WPE_MODIFIER_KEYBOARD_ALT);
    }
    const gboolean sym_key=bb10_ime_is_sym(cap,symbol);
    if(sym_key)symbol=BB10KeySym;
    gboolean shifted=!sym_key && !punctuation && bb10_ime_shifted_literal(cap,symbol,qnx_modifiers);
    if(!pressed && ime->shifted_literal_cap && ime->shifted_literal_cap==cap){
        shifted=TRUE;ime->shifted_literal_cap=0;
    }
    if(shifted){
        WPEView* view=wpe_input_method_context_get_view(context);
        /* The alternate character is already resolved in `symbol`, so Alt must
         * not ride along: WebKit would treat the event as an accelerator and
         * insert nothing (this is why Alt+letter typed nothing while the
         * lowercase letter was correctly shifted). Shift stays, because WebKit
         * derives the uppercase text from it. */
        unsigned literal_modifiers=wpe_modifiers & ~4u;
        gboolean delivered=view?!!bb10_wpe_replay_qnx_key(view,pressed,cap,symbol,literal_modifiers):FALSE;
        if(pressed && delivered)ime->shifted_literal_cap=cap;
        return delivered?1:0;
    }
    GMainContext* owner=g_main_context_default();if(!g_main_context_acquire(owner))return 0;
    guint32 transaction=bb10_imf_session_next_transaction();BB10IMEOriginalKey original={cap,symbol,wpe_modifiers,pressed};
    if(!bb10_ime_key_ledger_add(ime->key_ledger,transaction,&original)){
        g_main_context_release(owner);return 0;
    }
    /* A callback may arrive synchronously, but its delivery is queued on this
     * owning main context; register the original before dispatch. */
    unsigned native_symbol=(cap==0xf00d && symbol==13) || (cap==0xf008 && symbol==8) ? cap : symbol;
    if(!bb10_imf_session_send_key(ime->native_session,pressed,cap,native_symbol,qnx_modifiers,transaction)){
        bb10_ime_key_ledger_discard(ime->key_ledger,transaction);g_main_context_release(owner);return 0;
    }
    /* The service acknowledges every key-up but turns ordinary key-downs into
     * text without calling back (measured: 123 up-callbacks against 25
     * down-callbacks, and every down-callback was a modifier). A Ctrl or Alt
     * chord is not text, so the service has nothing to compose from it and no
     * callback ever returns it: the shortcut simply died. Deliver those keys to
     * WebKit here and retire the ledger entry, so a late callback cannot
     * deliver the same key twice. Modifier keys themselves and the reserved
     * Alt+Return chord stay on the service path. */
    else if(sym_key){
        /* Acknowledgements for this system command are not text. The
         * selected character arrives separately through the commit callback. */
        bb10_ime_key_ledger_discard(ime->key_ledger,transaction);
    }
    else if(!punctuation && pressed && (qnx_modifiers & 0x6u) && cap!=0xf00d && !(cap>=0xf0e1 && cap<=0xf0ea)){
        WPEView* view=wpe_input_method_context_get_view(context);
        if(view)bb10_wpe_replay_qnx_key(view,1,cap,symbol,wpe_modifiers);
        bb10_ime_key_ledger_discard(ime->key_ledger,transaction);
    }
    g_main_context_release(owner);return 1;
}
