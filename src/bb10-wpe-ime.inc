/* Research composition bridge with an opt-in experimental BB10 IMF session.
 * Every call and signal is confined to the owning private GLib context. */
#include "bb10-ime-offsets.h"
#include "bb10-imf-service.h"
#include "bb10-ime-key-ledger.h"
#if defined(BB10_RESEARCH_SESSION_CLAIM)
#include "bb10-ime-session-registry.h"
#endif
#include <dlfcn.h>
#include <stdbool.h>
#include <string.h>
#include <sys/keycodes.h>
typedef struct _IdentityRebind IdentityRebind;
typedef struct _BB10WPEInputMethod { WPEInputMethodContext parent; gchar* text; gchar* sequence_document; guint cursor; gboolean focused,active,panel_requested,caret_valid,caret_dirty,rebind_running,rebind_unsafe,active_synthesis,retire_claim_failed,web_editor_predictive; int caret_x,caret_y,caret_width,caret_height; guint generation,active_operation_generation,key_callbacks,key_match,rebind_attempts,rebind_pending,rich_callbacks,rich_changed,rich_unconverted,fixture_style;guint64 identity_serial,focus_epoch,sequence_latest,sequence_process,active_producer_revision;guint32 fixture_down,fixture_up,fixture_key,fixture_fallback; BB10IMEOperationIdentity active_operation_identity; BB10IMFSession* native_session; BB10IMEKeyLedger* key_ledger; BB10IMEEditorSnapshot* editor;IdentityRebind* rebind_task;unsigned shifted_literal_cap; } BB10WPEInputMethod;
typedef struct _BB10WPEInputMethodClass { WPEInputMethodContextClass parent; } BB10WPEInputMethodClass;
G_DEFINE_TYPE(BB10WPEInputMethod,bb10_wpe_input_method,WPE_TYPE_INPUT_METHOD_CONTEXT)
static int bb10_ime_update(WPEInputMethodContext*,const char*,unsigned);
static int bb10_ime_commit(WPEInputMethodContext*,const char*);
static gboolean ime_sequence_enabled(void)
{return g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_SEQUENCED_FIXTURE");}
static gboolean ime_composition_enabled(void)
{return ime_sequence_enabled() && g_getenv("BB10_RESEARCH_IME_COMPOSITION_FIXTURE");}
static void ime_causal_reply(WPEInputMethodContext* context,guint64 token,guint64 node,guint64 epoch,guint64 process,const gchar* document,guint result,gpointer data)
{
    (void)data;BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(!g_getenv("BB10_RESEARCH_KEY_SELFTEST") || !g_getenv("BB10_RESEARCH_IME_CAUSAL_DELETE") || !ime->editor || ime_sequence_enabled())return;
    if(result!=BB10_IME_CAUSAL_REJECTED && result!=BB10_IME_CAUSAL_APPLIED && result!=BB10_IME_CAUSAL_UNCERTAIN)return;
    gboolean correlated=bb10_ime_editor_snapshot_complete_causal_delete(ime->editor,token,node,epoch,process,document,(BB10IMECausalResult)result);
    g_printerr("IMF_CAUSAL_COMPLETE correlated=%d result=%u\n",correlated,result);
    if(bb10_ime_editor_snapshot_has_unknown(ime->editor))ime->rebind_unsafe=TRUE;
}
static void ime_causal_reply_sequenced(WPEInputMethodContext* context,guint64 token,guint64 node,guint64 epoch,guint64 process,const gchar* document,guint result,guint64 serial,gpointer data)
{
    (void)data;BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(!ime_sequence_enabled() || !ime->editor || (result!=BB10_IME_CAUSAL_REJECTED && result!=BB10_IME_CAUSAL_APPLIED && result!=BB10_IME_CAUSAL_UNCERTAIN))return;
    gboolean correlated=bb10_ime_editor_snapshot_complete_causal_delete_sequenced(ime->editor,token,node,epoch,process,document,(BB10IMECausalResult)result,serial);
    if(correlated && serial && serial!=G_MAXUINT64 && serial>ime->sequence_latest)ime->sequence_latest=serial;
    g_printerr("IMF_SEQUENCED_COMPLETE correlated=%d result=%u serial=%llu\n",correlated,result,(unsigned long long)serial);
    if(bb10_ime_editor_snapshot_has_unknown(ime->editor))ime->rebind_unsafe=TRUE;
}
typedef struct {GWeakRef context;} NativeReceiver;
static void native_receiver_free(gpointer data){NativeReceiver* receiver=data;g_weak_ref_clear(&receiver->context);g_free(receiver);}
static gboolean ime_fence_blocks(BB10WPEInputMethod* ime)
{return g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_IDENTITY_FENCE") && (!ime || !ime->focused || ime->rebind_unsafe || !bb10_ime_editor_snapshot_is_bound(ime->editor) || (g_getenv("BB10_RESEARCH_IME_CAUSAL_DELETE") && !bb10_ime_editor_snapshot_has_document(ime->editor)));}
static guint64 bb10_ime_active_revision(WPEInputMethodContext* context)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) || !g_getenv("BB10_RESEARCH_KEY_SELFTEST") || !g_getenv("BB10_RESEARCH_IME_TAGGED_DELIVERY"))return 0;
    return ((BB10WPEInputMethod*)context)->active_producer_revision;
}
/* Only the synchronous synthesis call may borrow this operation's identity. */
static gboolean bb10_ime_copy_active_identity(WPEInputMethodContext* context,guint64 revision,guint64* node,guint64* epoch,guint64* process,gchar* document,gsize size,guint32* native_pid,guint32* component,guint64* dispatch_epoch)
{
    if(node)*node=0;
    if(epoch)*epoch=0;
    if(process)*process=0;
    if(document && size)document[0]=0;
    if(native_pid)*native_pid=0;
    if(component)*component=0;
    if(dispatch_epoch)*dispatch_epoch=0;
    if(!node || !epoch || !process || !document || size<37 || !native_pid || !component || !dispatch_epoch || !revision ||
       !g_getenv("BB10_RESEARCH_KEY_SELFTEST") || !g_getenv("BB10_RESEARCH_IME_OPERATION_IDENTITY") ||
       !context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()))return FALSE;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;const BB10IMEOperationIdentity* identity=&ime->active_operation_identity;
    if(!ime->focused || !ime->active_operation_generation || ime->generation!=ime->active_operation_generation || ime->active_producer_revision!=revision || !identity->node || !identity->focus_epoch || !identity->process || !identity->native_pid || !identity->dispatch_epoch || identity->document[36])return FALSE;
    for(guint i=0;i<36;i++)if((i==8 || i==13 || i==18 || i==23)?identity->document[i]!='-':!g_ascii_isxdigit(identity->document[i]))return FALSE;
    *node=identity->node;*epoch=identity->focus_epoch;*process=identity->process;*native_pid=identity->native_pid;*component=identity->native_component;*dispatch_epoch=identity->dispatch_epoch;memcpy(document,identity->document,37);return TRUE;
}
static gboolean bb10_ime_note_synthesis(WPEInputMethodContext* context,guint64 revision)
{
    if(!revision || bb10_ime_active_revision(context)!=revision)return FALSE;
    ((BB10WPEInputMethod*)context)->active_synthesis=TRUE;return TRUE;
}
static void native_receiver_deliver(BB10IMEMessage kind,const char* text,guint cursor,gpointer data)
{
    NativeReceiver* receiver=data;WPEInputMethodContext* context=g_weak_ref_get(&receiver->context);if(!context)return;
    if(ime_fence_blocks((BB10WPEInputMethod*)context)){g_object_unref(context);return;}
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_DELIVER kind=%s scalars=%ld cursor_utf16=%u\n",kind==BB10_IME_PREEDIT?"preedit":"commit",(long)g_utf8_strlen(text,-1),cursor);
    if(kind==BB10_IME_PREEDIT)bb10_ime_update(context,text,cursor);else bb10_ime_commit(context,text);
    g_object_unref(context);
}
static void native_receiver_rich(BB10IMEMessage kind,const BB10IMERichText* text,gpointer data)
{
    NativeReceiver* receiver=data;WPEInputMethodContext* context=g_weak_ref_get(&receiver->context);if(!context)return;
    if(g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_COMBINED_FIXTURE") && ime_fence_blocks((BB10WPEInputMethod*)context)){g_object_unref(context);return;}
    if(g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_RICH_TRACE") && text){
        guint changed=0,unconverted=0,composed=0;
        for(gsize i=0;i<text->span_count;i++){changed+=!!(text->spans[i].attributes&0x040u);unconverted+=!!(text->spans[i].attributes&0x100u);composed+=!!(text->spans[i].attributes&0x001u);}
        BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;++ime->rich_callbacks;ime->rich_changed+=changed;ime->rich_unconverted+=unconverted;
        g_printerr("IMF_RICH_DELIVER kind=%s scalars=%u spans=%u changed=%u unconverted=%u composed=%u relative_cursor=%d index_bounds_candidates=%u producer_revision=%llu\n",kind==BB10_IME_PREEDIT?"preedit":"commit",(unsigned)text->length,(unsigned)text->span_count,changed,unconverted,composed,text->relative_cursor,text->span_index_candidates,(unsigned long long)text->producer_revision);
    }
    g_object_unref(context);
}
static gboolean native_receiver_combined(BB10IMEMessage kind,const char* text,guint cursor,const BB10IMERichText* rich,gpointer data)
{
    NativeReceiver* receiver=data;WPEInputMethodContext* context=g_weak_ref_get(&receiver->context);if(!context)return FALSE;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(rich && g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_OPERATION_IDENTITY"))
        g_printerr("IMF_OPERATION_IDENTITY revision=%llu node=%llu epoch=%llu process=%llu document_present=%d native_pid=%u component=%u dispatch_epoch=%llu\n",(unsigned long long)rich->producer_revision,(unsigned long long)rich->operation_identity.node,(unsigned long long)rich->operation_identity.focus_epoch,(unsigned long long)rich->operation_identity.process,!!rich->operation_identity.document[0],(unsigned)rich->operation_identity.native_pid,(unsigned)rich->operation_identity.native_component,(unsigned long long)rich->operation_identity.dispatch_epoch);
    if(ime_fence_blocks(ime)){g_printerr("IMF_TAGGED_DELIVERY revision=%llu result=blocked\n",(unsigned long long)(rich?rich->producer_revision:0));g_object_unref(context);return FALSE;}
    guint generation=ime->generation;
    guint64 previous_revision=ime->active_producer_revision;guint previous_operation_generation=ime->active_operation_generation;gboolean previous_synthesis=ime->active_synthesis;BB10IMEOperationIdentity previous_identity=ime->active_operation_identity;
    ime->active_producer_revision=rich?rich->producer_revision:0;ime->active_operation_generation=generation==G_MAXUINT?0:generation+1;ime->active_synthesis=FALSE;
    if(rich)ime->active_operation_identity=rich->operation_identity;else memset(&ime->active_operation_identity,0,sizeof(ime->active_operation_identity));
    gboolean forwarded=rich && rich->producer_revision && generation!=G_MAXUINT &&
        (kind==BB10_IME_PREEDIT?bb10_ime_update(context,text,cursor):kind==BB10_IME_COMMIT?bb10_ime_commit(context,text):0);
    gboolean synthesis=ime->active_synthesis;ime->active_producer_revision=previous_revision;ime->active_operation_generation=previous_operation_generation;ime->active_synthesis=previous_synthesis;ime->active_operation_identity=previous_identity;
    gboolean current=forwarded && ime->generation==generation+1 && !ime_fence_blocks(ime) &&
        (kind==BB10_IME_PREEDIT?(ime->active && ime->text && !strcmp(ime->text,text) && ime->cursor==cursor):!ime->active);
    if(!current){ime->rebind_unsafe=TRUE;if(ime->editor)bb10_ime_editor_snapshot_invalidate(ime->editor);}
    else native_receiver_rich(kind,rich,data);
    g_printerr("IMF_TAGGED_DELIVERY revision=%llu result=%s synthesis=%d\n",(unsigned long long)(rich?rich->producer_revision:0),current?"filter_handoff":"unknown",synthesis);
    g_object_unref(context);return current;
}
static void native_receiver_key(const BB10IMEKey* key,gpointer data)
{
    NativeReceiver* receiver=data;WPEInputMethodContext* context=g_weak_ref_get(&receiver->context);if(!context)return;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(ime->focused && !ime_fence_blocks(ime)){++ime->key_callbacks;gboolean fixture_value=key->symbol==ime->fixture_key || key->symbol==ime->fixture_fallback;
        if(fixture_value && key->pressed && ime->fixture_down && key->transaction==ime->fixture_down)ime->key_match|=1;
        if(fixture_value && !key->pressed && ime->fixture_up && key->transaction==ime->fixture_up)ime->key_match|=2;
        BB10IMEOriginalKey original;
        gboolean replay=g_getenv("BB10_RESEARCH_IMF_PHYSICAL_KEYS") && bb10_ime_key_ledger_take(ime->key_ledger,key->transaction,key->symbol,key->pressed,&original);
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_DELIVER key pressed=%d matched=%d pending=%u\n",key->pressed,replay,bb10_ime_key_ledger_size(ime->key_ledger));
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
    if(g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_IDENTITY_FENCE") && g_getenv("BB10_RESEARCH_IME_CAUSAL_DELETE")){
        const char* signal_name=ime_sequence_enabled()?"bb10-research-sequenced-delete":"bb10-research-causal-delete";
        BB10IMECausalDelete request={0};guint signal=g_signal_lookup(signal_name,G_OBJECT_TYPE(context));
        if(ime->focused && !ime->rebind_unsafe && before==1 && !after && ime->editor &&
           bb10_ime_editor_snapshot_copy_causal_delete(ime->editor,operation,&request)){
            if(!signal || !g_signal_has_handler_pending(context,signal,0,TRUE))bb10_ime_editor_snapshot_finish_delete(ime->editor,operation,FALSE);
            else if(bb10_ime_editor_snapshot_mark_sent(ime->editor,operation)){
                gboolean sent=FALSE;g_signal_emit_by_name(context,signal_name,request.token,request.node,request.focus_epoch,request.process,request.document,request.text,request.cursor,request.selection,&sent);
                g_printerr("IMF_CAUSAL_DISPATCH sent=%d\n",sent);
                if(!sent && ime->editor)bb10_ime_editor_snapshot_complete_causal_delete(ime->editor,request.token,request.node,request.focus_epoch,request.process,request.document,BB10_IME_CAUSAL_UNCERTAIN);
                if(ime->editor && bb10_ime_editor_snapshot_has_unknown(ime->editor))ime->rebind_unsafe=TRUE;
            }
        }
        bb10_ime_causal_delete_clear(&request);g_object_unref(context);return;
    }
    if(ime->focused && before==1 && !after && ime->editor && bb10_ime_editor_snapshot_mark_sent(ime->editor,operation)){
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_DELIVER delete before=1 after=0\n");
        g_signal_emit_by_name(context,"delete-surrounding",-1,1u);
    }
    g_object_unref(context);
}
static void native_receiver_region(guint before,const char* text,guint cursor,guint64 operation,gpointer data)
{
    NativeReceiver* receiver=data;WPEInputMethodContext* context=g_weak_ref_get(&receiver->context);if(!context)return;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_IDENTITY_FENCE") && g_getenv("BB10_RESEARCH_IME_REGION_NATIVE")){
        gboolean scalar=ime_composition_enabled() && g_getenv("BB10_RESEARCH_IME_SCALAR_REGION_FIXTURE");
        gboolean generic=!scalar && ime_composition_enabled() && g_getenv("BB10_RESEARCH_IME_ASCII_REGION_FIXTURE");
        const char* signal_name=scalar?"bb10-research-unicode-region":generic?"bb10-research-ascii-region":ime_sequence_enabled()?"bb10-research-sequenced-region":"bb10-research-causal-region";
        BB10IMECausalDelete request={0};guint signal=g_signal_lookup(signal_name,G_OBJECT_TYPE(context));
        gboolean fixed_initial=before==4 && cursor==4 && text && !strcmp(text,"test");
        gboolean fixed_followup=ime_composition_enabled() && before==6 && cursor==6 && text && !strcmp(text,"Testha");
        if(ime->focused && !ime->rebind_unsafe && (scalar || generic || fixed_initial || fixed_followup) && ime->editor &&
           bb10_ime_editor_snapshot_copy_causal_delete(ime->editor,operation,&request)){
            gboolean valid_generic=!generic || (text && request.text && request.region_start<request.region_end && request.region_end<=request.length && before==request.region_end-request.region_start && cursor==before && strlen(text)==before && !memcmp(text,request.text+request.region_start,before));
            gboolean valid_scalar=!scalar;
            if(scalar && text && request.text && g_utf8_validate(request.text,request.length,NULL) && request.region_scalar_start<request.region_scalar_end && before==request.region_scalar_end-request.region_scalar_start && cursor==before){
                glong count=g_utf8_strlen(request.text,request.length);
                if(count>=0 && request.region_scalar_end<=(guint32)count){
                    const char* first=g_utf8_offset_to_pointer(request.text,request.region_scalar_start);const char* last=g_utf8_offset_to_pointer(request.text,request.region_scalar_end);
                    gsize bytes=(gsize)(last-first);valid_scalar=strlen(text)==bytes && !memcmp(text,first,bytes);
                }
            }
            if(!valid_generic || !valid_scalar || !signal || !g_signal_has_handler_pending(context,signal,0,TRUE))bb10_ime_editor_snapshot_finish_delete(ime->editor,operation,FALSE);
            else if(bb10_ime_editor_snapshot_mark_sent(ime->editor,operation)){
                gboolean sent=FALSE;
                if(generic || scalar)g_signal_emit_by_name(context,signal_name,request.token,request.node,request.focus_epoch,request.process,request.document,request.text,request.cursor,request.selection,request.region_start,request.region_end,&sent);
                else g_signal_emit_by_name(context,signal_name,request.token,request.node,request.focus_epoch,request.process,request.document,request.text,request.cursor,request.selection,&sent);
                g_printerr("IMF_REGION_CAUSAL_DISPATCH sent=%d\n",sent);
                if(!sent && ime->editor)bb10_ime_editor_snapshot_complete_causal_delete(ime->editor,request.token,request.node,request.focus_epoch,request.process,request.document,BB10_IME_CAUSAL_UNCERTAIN);
                if(ime->editor && bb10_ime_editor_snapshot_has_unknown(ime->editor))ime->rebind_unsafe=TRUE;
            }
        }
        bb10_ime_causal_delete_clear(&request);g_object_unref(context);return;
    }
    gboolean started=FALSE,claimed=FALSE;
    if(ime->focused && before && before<=4096 && text && cursor==before && ime->editor && (claimed=bb10_ime_editor_snapshot_mark_sent(ime->editor,operation))){
        guint generation=ime->generation;
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_DELIVER region length=%u\n",before);
        g_signal_emit_by_name(context,"delete-surrounding",-(gint)before,before);
        if(ime->focused && ime->generation==generation)started=bb10_ime_update(context,text,cursor);
    }
    if(claimed && !started && ime->editor)bb10_ime_editor_snapshot_invalidate(ime->editor);
    g_object_unref(context);
}
static void ime_preedit(WPEInputMethodContext* context,char** text,GList** underlines,guint* cursor)
{
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(text)*text=g_strdup(ime->text ? ime->text : "");
    if(underlines){
        *underlines=NULL;
        if(ime->fixture_style && g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_STYLE_FIXTURE") &&
           ime->text && !strcmp(ime->text,"a\xf0\x9f\x98\x80" "b")){
            WPEInputMethodUnderline* underline=wpe_input_method_underline_new(0,4);
            WPEColor color=ime->fixture_style==1?(WPEColor){1,0,0,1}:(WPEColor){0,0,1,1};
            wpe_input_method_underline_set_color(underline,&color);*underlines=g_list_append(NULL,underline);
        }
    }
    if(cursor)*cursor=ime->cursor;
}
static void ime_clear(BB10WPEInputMethod* ime)
{
    gboolean had=ime->active;ime->active=FALSE;ime->cursor=0;ime->fixture_style=0;g_clear_pointer(&ime->text,g_free);ime->generation++;
    if(had)g_signal_emit_by_name(ime,"preedit-finished");
}
static void ime_research_show_panel(BB10WPEInputMethod* ime)
{
    if(ime->panel_requested || !g_getenv("BB10_RESEARCH_IME_PANEL_PROBE"))return;
    void* bps=dlopen("libbps.so.3",RTLD_NOW|RTLD_LOCAL);
    void (*options)(int,int,bool)=bps?(void(*)(int,int,bool))dlsym(bps,"virtualkeyboard_change_options_v2"):NULL;
    void (*show)(void)=bps?(void(*)(void))dlsym(bps,"virtualkeyboard_show"):NULL;
    if(options)options(0,0,false);
    if(show)show();
    ime->panel_requested=!!show;
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_PANEL_PROBE bps=%d options=%d show=%d\n",!!bps,!!options,!!show);
    if(bps)dlclose(bps);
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
    if(ime->editor){bb10_ime_editor_snapshot_invalidate(ime->editor);if(bb10_ime_editor_snapshot_has_unknown(ime->editor))ime->rebind_unsafe=TRUE;bb10_ime_editor_snapshot_unref(ime->editor);ime->editor=NULL;}
    ime->focused=TRUE;if(ime->focus_epoch==G_MAXUINT64)ime->rebind_unsafe=TRUE;else ++ime->focus_epoch;ime->panel_requested=FALSE;bb10_ime_key_ledger_clear(ime->key_ledger);if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("BB10 IME context focus-in\n");
    if(g_getenv("BB10_RESEARCH_SYSTEM_IME") && !ime->native_session &&
       !(ime->rebind_unsafe && g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_IDENTITY_FENCE"))){
        NativeReceiver* receiver=g_new0(NativeReceiver,1);g_weak_ref_init(&receiver->context,context);
        ime->key_callbacks=0;ime->key_match=0;ime->rich_callbacks=ime->rich_changed=ime->rich_unconverted=0;ime->fixture_down=ime->fixture_up=ime->fixture_key=ime->fixture_fallback=0;
        if(g_getenv("BB10_RESEARCH_SNAPSHOT_EDITOR_PROBE")){
            ime->editor=bb10_ime_editor_snapshot_new();
            if(g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_IDENTITY_FENCE") && !bb10_ime_editor_snapshot_require_identity(ime->editor)){
                bb10_ime_editor_snapshot_unref(ime->editor);ime->editor=NULL;native_receiver_free(receiver);ime->focused=FALSE;return;
            }
            if(ime_sequence_enabled() && !bb10_ime_editor_snapshot_require_publication_order(ime->editor)){
                bb10_ime_editor_snapshot_unref(ime->editor);ime->editor=NULL;native_receiver_free(receiver);ime->focused=FALSE;return;
            }
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
            if(g_getenv("BB10_RESEARCH_IME_PREEDIT_BARRIER") &&
               (!g_getenv("BB10_RESEARCH_KEY_SELFTEST") || !g_getenv("BB10_RESEARCH_IME_SESSION_CLAIM") || !g_getenv("BB10_RESEARCH_IME_OPERATION_IDENTITY") || !g_getenv("BB10_RESEARCH_IME_POST_KEYDOWN_GUARD") || !ime_composition_enabled() ||
                !bb10_ime_editor_snapshot_enable_preedit_barrier(ime->editor))){
                bb10_ime_editor_snapshot_unref(ime->editor);ime->editor=NULL;native_receiver_free(receiver);ime->focused=FALSE;return;
            }
#endif
            if(!g_getenv("BB10_RESEARCH_IME_FOCUS_REFRESH"))bb10_ime_editor_snapshot_update(ime->editor,"",0,0,0);
        }
        if(ime->editor && g_getenv("BB10_RESEARCH_BROWSER_SHELL")){
            ime->web_editor_predictive=ime_web_editor_predictive(context);
            ime->native_session=bb10_imf_session_open_web_editor(native_receiver_deliver,native_receiver_key,native_receiver_delete,native_receiver_region,native_receiver_rich,receiver,native_receiver_free,ime->editor,ime->web_editor_predictive);
        }else
            ime->native_session=ime->editor?(g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_TAGGED_DELIVERY")?bb10_imf_session_open_with_editor_combined(native_receiver_deliver,native_receiver_key,native_receiver_delete,native_receiver_region,native_receiver_rich,native_receiver_combined,receiver,native_receiver_free,ime->editor):bb10_imf_session_open_with_editor(native_receiver_deliver,native_receiver_key,native_receiver_delete,native_receiver_region,native_receiver_rich,receiver,native_receiver_free,ime->editor)):g_getenv("BB10_RESEARCH_IMF_KEY_FIXTURE")?bb10_imf_session_open_with_key(native_receiver_deliver,native_receiver_key,receiver,native_receiver_free):bb10_imf_session_open(native_receiver_deliver,receiver,native_receiver_free);
        if(g_getenv("BB10_RESEARCH_SYSTEM_IME_TRACE"))g_printerr("IMF_SESSION open=%d\n",!!ime->native_session);
        if(ime->native_session && !g_getenv("BB10_RESEARCH_IME_FOCUS_REFRESH"))ime_research_show_panel(ime);
    }
}
static void ime_focus_out(WPEInputMethodContext* context)
{
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    ime->focused=FALSE;if(ime->focus_epoch==G_MAXUINT64)ime->rebind_unsafe=TRUE;else ++ime->focus_epoch;
    ime->caret_valid=ime->caret_dirty=FALSE;bb10_ime_key_ledger_clear(ime->key_ledger);
    if(ime->editor){bb10_ime_editor_snapshot_invalidate(ime->editor);if(bb10_ime_editor_snapshot_has_unknown(ime->editor))ime->rebind_unsafe=TRUE;}
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("BB10 IME context focus-out\n");
    gboolean closed=!ime->native_session || bb10_imf_session_close(ime->native_session);
    if(closed)ime->native_session=NULL;
    /* Retiring the native route can reveal an in-flight unknown after the
     * first invalidation. Keep the snapshot if close must be retried. */
    if(ime->editor && closed){
        gboolean unknown=bb10_ime_editor_snapshot_has_unknown(ime->editor);
        if(unknown)ime->rebind_unsafe=TRUE;
        if(g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_FOCUS_REBIND_GUARD unknown=%d blocked=%d\n",unknown,ime->rebind_unsafe);
        bb10_ime_editor_snapshot_unref(ime->editor);ime->editor=NULL;
    }
    ime_clear(ime);
}
/* Test-only half of process-death handoff. The caller must independently
 * authenticate the terminated WebProcess identity; observing a different
 * publication is not such proof. The old object stays permanently fenced. */
static int bb10_ime_retire_assumed_dead_process(WPEInputMethodContext* context,guint64 process)
{
#if !defined(BB10_RESEARCH_SESSION_CLAIM)
    (void)context;(void)process;return 0;
#else
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) || !process ||
       !g_getenv("BB10_RESEARCH_KEY_SELFTEST") || !g_getenv("BB10_RESEARCH_IME_PROCESS_DEATH_HANDOFF") ||
       !g_getenv("BB10_RESEARCH_IME_SESSION_CLAIM"))return 0;
    GMainContext* owner=g_main_context_default();if(!g_main_context_acquire(owner))return 2;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(!ime->sequence_process || ime->sequence_process!=process){g_main_context_release(owner);return 0;}
    if(ime->retire_claim_failed){g_main_context_release(owner);return 0;}
    ime->rebind_unsafe=TRUE;
    if(ime->rebind_running || ime->rebind_pending || ime->active_operation_generation){g_main_context_release(owner);return 2;}
    if(ime->focused){ime->focused=FALSE;if(ime->focus_epoch!=G_MAXUINT64)++ime->focus_epoch;}
    ime->caret_valid=ime->caret_dirty=FALSE;bb10_ime_key_ledger_clear(ime->key_ledger);
    if(ime->native_session){
        guint32 pid=0,component=0;guint64 epoch=0;
        if(!bb10_imf_session_identity(ime->native_session,&pid,&component,&epoch)){g_main_context_release(owner);return 2;}
        if(!bb10_imf_session_close_if_idle(ime->native_session)){g_main_context_release(owner);return 2;}
        ime->native_session=NULL;
        /* The caller guarantees the exact process died and its page queue was
         * abandoned. The old native route is permanently tombstoned; late
         * replies become STALE and cannot address a fresh claim session. */
        int result=bb10_ime_session_claim_release(pid,component,epoch);
        g_printerr("IMF_DEATH_HANDOFF claim_release=%d\n",result);
        if(result!=BB10_CLAIM_OK){ime->retire_claim_failed=TRUE;g_main_context_release(owner);return 0;}
    }
    /* Keep the old editor and any unknown outcome until the old object dies;
     * a caller must create and bind an entirely new input context. */
    if(ime->editor)bb10_ime_editor_snapshot_invalidate(ime->editor);
    g_main_context_release(owner);return 1;
#endif
}
static void ime_reset(WPEInputMethodContext* context) { if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("BB10 IME context reset\n");ime_clear((BB10WPEInputMethod*)context); }
static void ime_finalize(GObject* object)
{BB10WPEInputMethod* ime=(BB10WPEInputMethod*)object;if(ime->editor)bb10_ime_editor_snapshot_invalidate(ime->editor);if(ime->native_session)bb10_imf_session_close(ime->native_session);if(ime->editor)bb10_ime_editor_snapshot_unref(ime->editor);bb10_ime_key_ledger_free(ime->key_ledger);g_free(ime->text);g_free(ime->sequence_document);G_OBJECT_CLASS(bb10_wpe_input_method_parent_class)->finalize(object);}
static void ime_research_send_caret(BB10WPEInputMethod* ime)
{
    if(ime->focused && ime->native_session && ime->caret_valid && ime->caret_dirty && g_getenv("BB10_RESEARCH_IME_CARET_PROBE") &&
       bb10_imf_session_caret_probe(ime->native_session,ime->caret_x,ime->caret_y,ime->caret_width,ime->caret_height))ime->caret_dirty=FALSE;
}
static void ime_set_cursor_area(WPEInputMethodContext* context,int x,int y,int width,int height)
{
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    /* Only the known, top-left, unrotated 720x720 Q10 self-test fixture uses
     * this identity transform; other windows/rotations need real mapping. */
    if(!ime->focused || !g_getenv("BB10_RESEARCH_IME_CARET_PROBE") || !g_getenv("BB10_RESEARCH_KEY_SELFTEST") || x<0 || y<0 || width<0 || height<=0 || x>720 || y>720 || width>720-x || height>720-y){ime->caret_valid=FALSE;return;}
    ime->caret_x=x;ime->caret_y=y;ime->caret_width=width;ime->caret_height=height;ime->caret_valid=TRUE;ime->caret_dirty=TRUE;
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_CARET_CACHE x=%d y=%d width=%d height=%d\n",x,y,width,height);
    ime_research_send_caret(ime);
}
static void ime_apply_surrounding_full(WPEInputMethodContext* context,guint64 serial,const gchar* text,guint length,guint cursor,guint selection,const gchar* composition,gboolean composition_valid)
{
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;if(!ime->focused || !ime->editor || !text)return;
    if(ime_sequence_enabled() && !serial)return;
    const char* composition_end=composition_valid && composition?memchr(composition,0,16385):NULL;
    if(ime_composition_enabled() && !composition_end){g_printerr("IMF_COMPOSITION_FENCE invalid=1\n");ime->rebind_unsafe=TRUE;bb10_ime_editor_snapshot_invalidate(ime->editor);return;}
    gsize bytes=length;if(length==G_MAXUINT){const char* end=memchr(text,0,16385);if(!end)return;bytes=(gsize)(end-text);}
    BB10IMEUpdateResult result=ime_composition_enabled()?bb10_ime_editor_snapshot_apply_sequenced_composition(ime->editor,serial,text,bytes,cursor,selection,composition,(gsize)(composition_end-composition)):ime_sequence_enabled()?bb10_ime_editor_snapshot_apply_sequenced(ime->editor,serial,text,bytes,cursor,selection):bb10_ime_editor_snapshot_apply(ime->editor,text,bytes,cursor,selection);
    if(bb10_ime_editor_snapshot_has_unknown(ime->editor)){if(ime_composition_enabled())g_printerr("IMF_COMPOSITION_FENCE conflict=1\n");ime->rebind_unsafe=TRUE;}
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_SURROUNDING result=%d bytes=%u cursor=%u selection=%u\n",result,(unsigned)bytes,cursor,selection);
    if(result!=BB10_IME_SNAPSHOT_REJECTED && (!ime_sequence_enabled() || result!=BB10_IME_SNAPSHOT_STALE) && g_getenv("BB10_RESEARCH_IME_FOCUS_REFRESH") && ime->native_session){
        gboolean started=bb10_imf_session_start_focus(ime->native_session);
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_FOCUS_AFTER_SURROUNDING started=%d\n",started);
        if(started){ime_research_show_panel(ime);ime_research_send_caret(ime);}
    }
}
static void ime_apply_surrounding(WPEInputMethodContext* context,guint64 serial,const gchar* text,guint length,guint cursor,guint selection)
{ime_apply_surrounding_full(context,serial,text,length,cursor,selection,NULL,FALSE);}
static void ime_set_surrounding(WPEInputMethodContext* context,const gchar* text,guint length,guint cursor,guint selection)
{ime_apply_surrounding(context,0,text,length,cursor,selection);}
struct _IdentityRebind {GWeakRef context;guint64 serial,node,epoch,focus_epoch,process,publication_serial;gchar* document;gchar* text;gchar* composition;gboolean composition_valid;guint length,cursor,selection;};
static void ime_rebind_clear_text(IdentityRebind* task)
{if(task->text){volatile gchar* p=task->text;for(guint i=0;i<task->length;i++)p[i]=0;g_free(task->text);task->text=NULL;task->length=0;}if(task->composition){gsize n=strlen(task->composition);volatile gchar* p=task->composition;for(gsize i=0;i<n;i++)p[i]=0;g_free(task->composition);task->composition=NULL;}}
static void ime_rebind_free(gpointer data)
{
    IdentityRebind* task=data;WPEInputMethodContext* context=g_weak_ref_get(&task->context);
    if(context){BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;if(ime->rebind_task==task){ime->rebind_task=NULL;ime->rebind_pending=0;}g_object_unref(context);}
    ime_rebind_clear_text(task);g_free(task->document);g_weak_ref_clear(&task->context);g_free(task);
}
static gboolean ime_rebind_idle(gpointer data)
{
    IdentityRebind* task=data;WPEInputMethodContext* context=g_weak_ref_get(&task->context);if(!context)return G_SOURCE_REMOVE;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;if(ime->rebind_task==task){ime->rebind_task=NULL;ime->rebind_pending=0;}
    if(!ime->focused || ime->rebind_running || ime->rebind_unsafe || task->serial!=ime->identity_serial || task->focus_epoch!=ime->focus_epoch || ime->rebind_attempts>=4){g_object_unref(context);return G_SOURCE_REMOVE;}
    ++ime->rebind_attempts;ime->rebind_running=TRUE;
    ime_focus_out(context);ime_focus_in(context);
    gboolean current=ime->focused && ime->native_session && ime->editor && task->serial==ime->identity_serial;
    BB10IMEIdentityResult bound=current?bb10_ime_editor_snapshot_observe_identity(ime->editor,task->node,task->epoch):BB10_IME_IDENTITY_REJECTED;
    if(bound==BB10_IME_IDENTITY_BOUND && g_getenv("BB10_RESEARCH_IME_CAUSAL_DELETE") && !bb10_ime_editor_snapshot_observe_document(ime->editor,task->process,task->document))bound=BB10_IME_IDENTITY_REJECTED;
    if(bound==BB10_IME_IDENTITY_BOUND)ime_apply_surrounding_full(context,task->publication_serial,task->text,task->length,task->cursor,task->selection,task->composition,task->composition_valid);
    else if(ime->editor)bb10_ime_editor_snapshot_invalidate(ime->editor);
    ime->rebind_running=FALSE;
    g_printerr("IMF_IDENTITY_REBIND attempt=%u current=%d bound=%d session=%d\n",ime->rebind_attempts,current,bound,!!ime->native_session);
    g_object_unref(context);return G_SOURCE_REMOVE;
}
static void ime_schedule_rebind(WPEInputMethodContext* context,guint64 serial,guint64 node,guint64 epoch,guint64 process,guint64 publication_serial,const gchar* document,const gchar* text,guint length,guint cursor,guint selection,const gchar* composition,gboolean composition_valid)
{
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(ime->rebind_unsafe || ime->rebind_attempts>=4 || length>16384 || (g_getenv("BB10_RESEARCH_IME_CAUSAL_DELETE") && (!process || !document)))return;
    if(ime_composition_enabled() && (!composition_valid || !composition || !memchr(composition,0,16385))){ime->rebind_unsafe=TRUE;if(ime->editor)bb10_ime_editor_snapshot_invalidate(ime->editor);return;}
    IdentityRebind* task=ime->rebind_task;gboolean is_new=!task;
    if(is_new){task=g_new0(IdentityRebind,1);g_weak_ref_init(&task->context,context);ime->rebind_task=task;ime->rebind_pending=1;}else {ime_rebind_clear_text(task);g_clear_pointer(&task->document,g_free);}
    task->serial=serial;task->node=node;task->epoch=epoch;task->focus_epoch=ime->focus_epoch;task->process=process;task->publication_serial=publication_serial;task->document=g_strdup(document);
    task->composition=composition_valid?g_strdup(composition):NULL;task->composition_valid=composition_valid;
    task->text=g_malloc((gsize)length+1);memcpy(task->text,text,length);task->text[length]=0;task->length=length;task->cursor=cursor;task->selection=selection;
    if(is_new){GSource* source=g_idle_source_new();g_source_set_callback(source,ime_rebind_idle,task,ime_rebind_free);g_source_attach(source,g_main_context_default());g_source_unref(source);}
}
/* Observation only: the payload comes from one EditorState. This does not
 * publish or authorize an editing snapshot; navigation and process ownership
 * are not yet represented. Never log the text itself. */
static void ime_observe_editor_identity_common(WPEInputMethodContext* context,guint64 node,guint64 epoch,guint64 process,guint64 publication_serial,const gchar* document,const gchar* text,guint length,guint cursor,guint selection,const gchar* composition,gboolean composition_valid)
{
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(!g_getenv("BB10_RESEARCH_KEY_SELFTEST") || !g_getenv("BB10_RESEARCH_IME_IDENTITY_TRACE"))return;
    gboolean valid=text && cursor<=length && selection<=length && g_utf8_validate(text,length,NULL) && g_utf8_validate(text,cursor,NULL) && g_utf8_validate(text,selection,NULL);
    if(ime->identity_serial==G_MAXUINT64)ime->rebind_unsafe=TRUE;else ++ime->identity_serial;
    guint64 serial=ime->identity_serial;
    g_printerr("IMF_IDENTITY_BRIDGE node=%llu focus_epoch=%llu focused=%d valid=%d bytes=%u cursor=%u selection=%u\n",(unsigned long long)node,(unsigned long long)epoch,ime->focused,valid,length,cursor,selection);
    if(ime->focused && ime->editor && g_getenv("BB10_RESEARCH_IME_IDENTITY_FENCE")){
        BB10IMEIdentityResult result=bb10_ime_editor_snapshot_observe_identity(ime->editor,valid?node:0,valid?epoch:0);
        if((result==BB10_IME_IDENTITY_BOUND || result==BB10_IME_IDENTITY_MATCHED) && g_getenv("BB10_RESEARCH_IME_CAUSAL_DELETE") && !bb10_ime_editor_snapshot_observe_document(ime->editor,process,document))result=BB10_IME_IDENTITY_RETIRED;
        /* In the causal fixture this is a complete, identity-bound editor
         * publication. WPE can suppress its separate surrounding callback
         * when only post-layout (not visual) data is available. */
        if(valid && !ime->rebind_unsafe && g_getenv("BB10_RESEARCH_IME_CAUSAL_DELETE") &&
           (result==BB10_IME_IDENTITY_BOUND || result==BB10_IME_IDENTITY_MATCHED))
            ime_apply_surrounding_full(context,publication_serial,text,length,cursor,selection,composition,composition_valid);
        g_printerr("IMF_IDENTITY_FENCE result=%d\n",result);
        if(result==BB10_IME_IDENTITY_RETIRED)bb10_ime_key_ledger_clear(ime->key_ledger);
        if(bb10_ime_editor_snapshot_has_unknown(ime->editor)){ime->rebind_unsafe=TRUE;g_printerr("IMF_IDENTITY_REBIND disabled_unknown=1\n");}
        if((result==BB10_IME_IDENTITY_RETIRED || result==BB10_IME_IDENTITY_REJECTED) && valid && node && epoch && g_getenv("BB10_RESEARCH_IME_IDENTITY_REBIND"))
            ime_schedule_rebind(context,serial,node,epoch,process,publication_serial,document,text,length,cursor,selection,composition,composition_valid);
    }
    else if(ime->rebind_running && valid && node && epoch && g_getenv("BB10_RESEARCH_IME_IDENTITY_REBIND"))ime_schedule_rebind(context,serial,node,epoch,process,publication_serial,document,text,length,cursor,selection,composition,composition_valid);
}
static void ime_observe_editor_identity(WPEInputMethodContext* context,guint64 node,guint64 epoch,guint64 process,const gchar* document,const gchar* text,guint length,guint cursor,guint selection,gpointer data)
{(void)data;if(!ime_sequence_enabled())ime_observe_editor_identity_common(context,node,epoch,process,0,document,text,length,cursor,selection,NULL,FALSE);}
static void ime_observe_sequenced_common(WPEInputMethodContext* context,guint64 node,guint64 epoch,guint64 process,guint64 serial,const gchar* document,const gchar* text,guint length,guint cursor,guint selection,const gchar* composition,gboolean composition_valid)
{
    if(!ime_sequence_enabled() || !serial || serial==G_MAXUINT64)return;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    /* A process change can reset the counter. Never compare counters across
     * processes or silently retain the old editor while rebinding. */
    if(process && ime->sequence_process && process!=ime->sequence_process){
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_SEQUENCE_FENCE reason=process_changed previous=%" G_GUINT64_FORMAT " current=%" G_GUINT64_FORMAT "\n",ime->sequence_process,process);
        ime->rebind_unsafe=TRUE;if(ime->editor)bb10_ime_editor_snapshot_invalidate(ime->editor);return;
    }
    if(process && document && *document && ime->sequence_document && strcmp(document,ime->sequence_document)){
        ime->rebind_unsafe=TRUE;if(ime->editor)bb10_ime_editor_snapshot_invalidate(ime->editor);return;
    }
    if(serial<=ime->sequence_latest)return;
    if(process)ime->sequence_process=process;
    if(process && document && *document && !ime->sequence_document)ime->sequence_document=g_strdup(document);
    ime->sequence_latest=serial;
    ime_observe_editor_identity_common(context,node,epoch,process,serial,document,text,length,cursor,selection,composition,composition_valid);
}
static void ime_observe_sequenced_identity(WPEInputMethodContext* context,guint64 node,guint64 epoch,guint64 process,guint64 serial,const gchar* document,const gchar* text,guint length,guint cursor,guint selection,gpointer data)
{(void)data;if(!ime_composition_enabled())ime_observe_sequenced_common(context,node,epoch,process,serial,document,text,length,cursor,selection,NULL,FALSE);}
static void ime_observe_verified_composition(WPEInputMethodContext* context,guint64 node,guint64 epoch,guint64 process,guint64 serial,const gchar* document,const gchar* text,guint length,guint cursor,guint selection,const gchar* composition,gboolean composition_valid,gpointer data)
{(void)data;if(ime_composition_enabled())ime_observe_sequenced_common(context,node,epoch,process,serial,document,text,length,cursor,selection,composition,composition_valid);}
static void bb10_wpe_input_method_class_init(BB10WPEInputMethodClass* klass)
{
    G_OBJECT_CLASS(klass)->finalize=ime_finalize;
    WPEInputMethodContextClass* context=WPE_INPUT_METHOD_CONTEXT_CLASS(klass);
    context->get_preedit_string=ime_preedit;context->focus_in=ime_focus_in;context->focus_out=ime_focus_out;context->set_cursor_area=ime_set_cursor_area;context->set_surrounding=ime_set_surrounding;context->reset=ime_reset;
    g_signal_new("bb10-research-editor-snapshot",G_TYPE_FROM_CLASS(klass),G_SIGNAL_RUN_LAST,0,NULL,NULL,NULL,G_TYPE_NONE,8,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_STRING,G_TYPE_STRING,G_TYPE_UINT,G_TYPE_UINT,G_TYPE_UINT);
    g_signal_new("bb10-research-sequenced-snapshot",G_TYPE_FROM_CLASS(klass),G_SIGNAL_RUN_LAST,0,NULL,NULL,NULL,G_TYPE_NONE,9,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_STRING,G_TYPE_STRING,G_TYPE_UINT,G_TYPE_UINT,G_TYPE_UINT);
    g_signal_new("bb10-research-verified-composition",G_TYPE_FROM_CLASS(klass),G_SIGNAL_RUN_LAST,0,NULL,NULL,NULL,G_TYPE_NONE,11,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_STRING,G_TYPE_STRING,G_TYPE_UINT,G_TYPE_UINT,G_TYPE_UINT,G_TYPE_STRING,G_TYPE_BOOLEAN);
    g_signal_new("bb10-research-causal-delete",G_TYPE_FROM_CLASS(klass),G_SIGNAL_RUN_LAST,0,NULL,NULL,NULL,G_TYPE_BOOLEAN,8,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_STRING,G_TYPE_STRING,G_TYPE_UINT,G_TYPE_UINT);
    g_signal_new("bb10-research-sequenced-delete",G_TYPE_FROM_CLASS(klass),G_SIGNAL_RUN_LAST,0,NULL,NULL,NULL,G_TYPE_BOOLEAN,8,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_STRING,G_TYPE_STRING,G_TYPE_UINT,G_TYPE_UINT);
    g_signal_new("bb10-research-causal-region",G_TYPE_FROM_CLASS(klass),G_SIGNAL_RUN_LAST,0,NULL,NULL,NULL,G_TYPE_BOOLEAN,8,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_STRING,G_TYPE_STRING,G_TYPE_UINT,G_TYPE_UINT);
    g_signal_new("bb10-research-sequenced-region",G_TYPE_FROM_CLASS(klass),G_SIGNAL_RUN_LAST,0,NULL,NULL,NULL,G_TYPE_BOOLEAN,8,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_STRING,G_TYPE_STRING,G_TYPE_UINT,G_TYPE_UINT);
    g_signal_new("bb10-research-ascii-region",G_TYPE_FROM_CLASS(klass),G_SIGNAL_RUN_LAST,0,NULL,NULL,NULL,G_TYPE_BOOLEAN,10,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_STRING,G_TYPE_STRING,G_TYPE_UINT,G_TYPE_UINT,G_TYPE_UINT,G_TYPE_UINT);
    g_signal_new("bb10-research-unicode-region",G_TYPE_FROM_CLASS(klass),G_SIGNAL_RUN_LAST,0,NULL,NULL,NULL,G_TYPE_BOOLEAN,10,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_STRING,G_TYPE_STRING,G_TYPE_UINT,G_TYPE_UINT,G_TYPE_UINT,G_TYPE_UINT);
    g_signal_new("bb10-research-causal-reply",G_TYPE_FROM_CLASS(klass),G_SIGNAL_RUN_LAST,0,NULL,NULL,NULL,G_TYPE_NONE,6,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_STRING,G_TYPE_UINT);
    g_signal_new("bb10-research-sequenced-reply",G_TYPE_FROM_CLASS(klass),G_SIGNAL_RUN_LAST,0,NULL,NULL,NULL,G_TYPE_NONE,7,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_UINT64,G_TYPE_STRING,G_TYPE_UINT,G_TYPE_UINT64);
}
static void ime_web_editor_type_changed(WPEInputMethodContext* context,GParamSpec* spec,gpointer data)
{
    (void)spec;(void)data;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(!ime->focused || !ime->editor || !ime->native_session || !g_getenv("BB10_RESEARCH_BROWSER_SHELL") ||
        ime->web_editor_predictive==ime_web_editor_predictive(context))return;
    /* WebKit can switch directly between two editable elements without a
     * focus-out. Retire the old candidate session before using a new style. */
    ime_focus_out(context);
    ime_focus_in(context);
}
static void bb10_wpe_input_method_init(BB10WPEInputMethod* ime) {ime->key_ledger=bb10_ime_key_ledger_new();g_signal_connect(ime,"bb10-research-editor-snapshot",G_CALLBACK(ime_observe_editor_identity),NULL);g_signal_connect(ime,"bb10-research-sequenced-snapshot",G_CALLBACK(ime_observe_sequenced_identity),NULL);g_signal_connect(ime,"bb10-research-verified-composition",G_CALLBACK(ime_observe_verified_composition),NULL);g_signal_connect(ime,"bb10-research-causal-reply",G_CALLBACK(ime_causal_reply),NULL);g_signal_connect(ime,"bb10-research-sequenced-reply",G_CALLBACK(ime_causal_reply_sequenced),NULL);g_signal_connect(ime,"notify::input-purpose",G_CALLBACK(ime_web_editor_type_changed),NULL);g_signal_connect(ime,"notify::input-hints",G_CALLBACK(ime_web_editor_type_changed),NULL);}
static WPEInputMethodContext* bb10_ime_new(WPEView* view)
{return WPE_INPUT_METHOD_CONTEXT(g_object_new(bb10_wpe_input_method_get_type(),"view",view,NULL));}
static gboolean bb10_ime_reclaim_focus(WPEInputMethodContext* context)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()))return FALSE;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    return ime->focused && bb10_imf_session_reclaim_focus(ime->native_session);
}
static int bb10_ime_test_fence_blocks(WPEInputMethodContext* context)
{if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()))return ime_fence_blocks(NULL);return ime_fence_blocks((BB10WPEInputMethod*)context);}
static int bb10_ime_update(WPEInputMethodContext* context,const char* text,unsigned cursor)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) || !text || !g_utf8_validate(text,-1,NULL))return 0;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;if(!ime->focused)return 0;
    gsize byte=0;if(!bb10_ime_utf16_to_byte(text,strlen(text),cursor,&byte))return 0;
    g_object_ref(ime);gboolean start=!ime->active;ime->active=TRUE;g_free(ime->text);ime->text=g_strdup(text);ime->cursor=cursor;guint generation=++ime->generation;
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("BB10 IME context update start=%d cursor=%u scalars=%ld\n",start,cursor,(long)g_utf8_strlen(text,-1));
    if(start)g_signal_emit_by_name(ime,"preedit-started");
    if(ime->active && ime->generation==generation)g_signal_emit_by_name(ime,"preedit-changed");
    g_object_unref(ime);return 1;
}
static int bb10_ime_test_style(WPEInputMethodContext* context,unsigned style)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) ||
       !g_getenv("BB10_RESEARCH_KEY_SELFTEST") || !g_getenv("BB10_RESEARCH_IME_STYLE_FIXTURE") || style<1 || style>2)return 0;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    if(!ime->focused || !ime->active || !ime->text || strcmp(ime->text,"a\xf0\x9f\x98\x80" "b"))return 0;
    ime->fixture_style=style;g_signal_emit_by_name(ime,"preedit-changed");return 1;
}
static int bb10_ime_commit(WPEInputMethodContext* context,const char* text)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) || !text || !g_utf8_validate(text,-1,NULL))return 0;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;if(!ime->focused)return 0;
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("BB10 IME context commit scalars=%ld active=%d\n",(long)g_utf8_strlen(text,-1),ime->active);
    g_object_ref(ime);gboolean had=ime->active;ime->active=FALSE;ime->cursor=0;ime->fixture_style=0;g_clear_pointer(&ime->text,g_free);guint generation=++ime->generation;
    g_signal_emit_by_name(ime,"committed",text);
    if(had && ime->generation==generation)g_signal_emit_by_name(ime,"preedit-finished");
    g_object_unref(ime);return 1;
}
static int bb10_ime_test_native_key(WPEInputMethodContext* context)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) || !g_getenv("BB10_RESEARCH_IMF_KEY_FIXTURE"))return 0;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    ime->fixture_key=ime->fixture_fallback='a';
    return ime->focused && ime->native_session && bb10_imf_session_test_key(ime->native_session,&ime->fixture_down,&ime->fixture_up);
}
static int bb10_ime_test_native_alt(WPEInputMethodContext* context,int pressed)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) || !g_getenv("BB10_RESEARCH_IMF_ALT_EXPERIMENT") || (pressed!=0 && pressed!=1))return 0;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;if(!ime->focused || !ime->native_session)return 0;
    if(pressed){ime->key_callbacks=0;ime->key_match=0;ime->fixture_down=ime->fixture_up=0;ime->fixture_key=0xf00d;ime->fixture_fallback=13;}
    return bb10_imf_session_test_alt_enter(ime->native_session,pressed,pressed?&ime->fixture_down:&ime->fixture_up);
}
static int bb10_ime_test_native_modifier(WPEInputMethodContext* context,int pressed,unsigned cap,unsigned modifiers)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) || !g_getenv("BB10_RESEARCH_IMF_ALT_EXPERIMENT"))return 0;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;
    return ime->focused && ime->native_session && bb10_imf_session_test_alt_modifier(ime->native_session,pressed,cap,modifiers);
}
/* Shift plus a printable key must produce the shifted character. The input
 * service does not do that: it treats a Latin letter as pinyin input and
 * answers with the lowercase scalar regardless of the modifier word we send
 * (device log: Shift+s arrived as cap=0x73 sym=0x53 with mod=0x100/norm=0x1
 * and the field received "s"). The Screen event already carries the shifted
 * scalar in `symbol`, so deliver the pair to WebKit directly and keep the key
 * away from the service: sending it to both would insert the character twice.
 *
 * The same rule covers Alt, which is this keyboard's route to the alternate
 * glyph printed on each key: the device resolves it into `symbol` as well, so
 * the only thing the input service would add is its pinyin interpretation. */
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
static int bb10_ime_test_physical_key(WPEInputMethodContext* context,int pressed,unsigned cap,unsigned symbol,unsigned qnx_modifiers,unsigned wpe_modifiers)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()) || !g_getenv("BB10_RESEARCH_IMF_PHYSICAL_KEYS") || (pressed!=0 && pressed!=1))return 0;
    BB10WPEInputMethod* ime=(BB10WPEInputMethod*)context;if(!ime->focused || !ime->native_session){
        /* The host listener falls back to plain WebKit delivery when this
         * returns 0, which is how keys slipped past the input service. Say
         * which precondition refused instead of leaving it to inference. */
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_KEY_SKIP reason=%s cap=0x%x\n",ime->focused?"no-session":"no-focus",cap);
        return 0;
    }
    /* A release must follow the same route as its press even when the user
     * lets go of Shift first, or WebKit keeps a latched modifier. */
    gboolean shifted=bb10_ime_shifted_literal(cap,symbol,qnx_modifiers);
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
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("KEY_SHIFT_DIRECT pressed=%d cap=0x%x sym=0x%x qnx=0x%x wpe=%u sent=%d\n",pressed,cap,symbol,qnx_modifiers,literal_modifiers,delivered);
        return delivered?1:0;
    }
    GMainContext* owner=g_main_context_default();if(!g_main_context_acquire(owner))return 0;
    guint32 transaction=bb10_imf_session_next_transaction();BB10IMEOriginalKey original={cap,symbol,wpe_modifiers,pressed};
    guint64 evictions=bb10_ime_key_ledger_evictions(ime->key_ledger);
    if(!bb10_ime_key_ledger_add(ime->key_ledger,transaction,&original)){
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_KEY_SKIP reason=ledger cap=0x%x\n",cap);
        g_main_context_release(owner);return 0;
    }
    if(g_getenv("BB10_RESEARCH_IME_TRACE") && bb10_ime_key_ledger_evictions(ime->key_ledger)!=evictions)g_printerr("IMF_LEDGER old_unresolved_retired=%" G_GUINT64_FORMAT "\n",bb10_ime_key_ledger_evictions(ime->key_ledger));
    /* A callback may arrive synchronously, but its delivery is queued on this
     * owning main context; register the original before dispatch. */
    unsigned native_symbol=(cap==0xf00d && symbol==13) || (cap==0xf008 && symbol==8) ? cap : symbol;
    if(!bb10_imf_session_test_send_key(ime->native_session,pressed,cap,native_symbol,qnx_modifiers,transaction)){
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_KEY_SKIP reason=send cap=0x%x mod=0x%x\n",cap,qnx_modifiers);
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
    else if(pressed && (qnx_modifiers & 0x6u) && cap!=0xf00d && !(cap>=0xf0e1 && cap<=0xf0ea)){
        WPEView* view=wpe_input_method_context_get_view(context);
        gboolean delivered=view?!!bb10_wpe_replay_qnx_key(view,1,cap,symbol,wpe_modifiers):FALSE;
        bb10_ime_key_ledger_discard(ime->key_ledger,transaction);
        if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("KEY_DUAL cap=0x%x sym=0x%x mod=0x%x wpe=%u sent=%d\n",cap,symbol,qnx_modifiers,wpe_modifiers,delivered);
    }
    g_main_context_release(owner);return 1;
}
static unsigned bb10_ime_native_key_callbacks(WPEInputMethodContext* context)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()))return 0;
    return ((BB10WPEInputMethod*)context)->key_callbacks;
}
static unsigned bb10_ime_native_key_match(WPEInputMethodContext* context)
{
    if(!context || !G_TYPE_CHECK_INSTANCE_TYPE(context,bb10_wpe_input_method_get_type()))return 0;
    return ((BB10WPEInputMethod*)context)->key_match;
}
