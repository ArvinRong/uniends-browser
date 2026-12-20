#include "bb10-ime-editor-snapshot.h"
#include "bb10-ime-region-plan.h"
#include "bb10-ime-publication-gate.h"
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
#include "bb10-ime-composition-barrier.h"
#include "bb10-ime-preedit-proof.h"
#endif
#include <stdlib.h>
#include <string.h>

enum { MAX_SURROUNDING_BYTES=16384, MAX_QUERY_UNITS=4096 };
struct BB10IMEEditorSnapshot {
    gint refs;GMutex mutex;GCond changed;GThread* owner;gboolean active,valid,delete_pending,mutation_sent;gunichar* text;gsize count,cursor,selection;
    gunichar* prior;gsize prior_count,prior_cursor,prior_selection;guint64 next_token,pending_token;
    gunichar* preedit;gsize preedit_count;guint64 producer_revision,preedit_revision;
    guint64 waiting_token,completed_token;BB10IMEWaitResult completion;
    guint64 observed_node,observed_focus_epoch,observed_process;gchar* observed_document;gboolean require_identity,mutation_unknown,causal_pending,causal_observed_expected,causal_region_fixture,causal_region_utf16;
    gunichar* pending_composition;gsize pending_composition_count;guint32 pending_region_start,pending_region_end,pending_region_scalar_start,pending_region_scalar_end;gboolean causal_unicode_delete;
    BB10IMEPublicationGate publications;gboolean require_publication_order;
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
    gboolean proof_barrier_enabled,proof_pending_commit;BB10CompositionBarrier proof_barrier;
    struct {guint64 revision;BB10IMEPreeditProof* proof;} preedit_proofs[BB10_COMPOSITION_MAX_PENDING];
    gchar* deferred_text;gsize deferred_bytes,deferred_cursor,deferred_selection;
    gchar* deferred_composition;gsize deferred_composition_bytes;guint64 deferred_serial;
#endif
};
static void wipe(gunichar* p,gsize count){if(p){volatile gunichar* out=p;for(gsize i=0;i<count;i++)out[i]=0;g_free(p);}}
static void wipe_utf8(gchar* p,gsize count){if(p){volatile gchar* out=p;for(gsize i=0;i<count;i++)out[i]=0;g_free(p);}}
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
static void clear_preedit_proofs(BB10IMEEditorSnapshot* s)
{for(guint i=0;i<BB10_COMPOSITION_MAX_PENDING;i++){bb10_ime_preedit_proof_free(s->preedit_proofs[i].proof);s->preedit_proofs[i].proof=NULL;s->preedit_proofs[i].revision=0;}wipe_utf8(s->deferred_text,s->deferred_bytes);wipe_utf8(s->deferred_composition,s->deferred_composition_bytes);s->deferred_text=s->deferred_composition=NULL;s->deferred_bytes=s->deferred_cursor=s->deferred_selection=s->deferred_composition_bytes=0;s->deferred_serial=0;s->proof_pending_commit=FALSE;bb10_composition_barrier_retire(&s->proof_barrier);}
static guint64 utf16_prefix(const char* text,gsize bytes)
{guint64 units=0;const char* end=text+bytes;for(const char* p=text;p<end;p=g_utf8_next_char(p))units+=g_utf8_get_char(p)>0xffff?2:1;return units;}
static void clear_deferred_preedit(BB10IMEEditorSnapshot* s)
{wipe_utf8(s->deferred_text,s->deferred_bytes);wipe_utf8(s->deferred_composition,s->deferred_composition_bytes);s->deferred_text=s->deferred_composition=NULL;s->deferred_bytes=s->deferred_cursor=s->deferred_selection=s->deferred_composition_bytes=0;s->deferred_serial=0;}
#endif
BB10IMEEditorSnapshot* bb10_ime_editor_snapshot_new(void)
{BB10IMEEditorSnapshot* s=g_new0(BB10IMEEditorSnapshot,1);s->refs=1;s->active=TRUE;s->owner=g_thread_ref(g_thread_self());g_mutex_init(&s->mutex);g_cond_init(&s->changed);return s;}
BB10IMEEditorSnapshot* bb10_ime_editor_snapshot_ref(BB10IMEEditorSnapshot* s)
{if(s)g_atomic_int_inc(&s->refs);return s;}
void bb10_ime_editor_snapshot_unref(BB10IMEEditorSnapshot* s)
{if(!s || !g_atomic_int_dec_and_test(&s->refs))return;
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
clear_preedit_proofs(s);
#endif
wipe(s->text,s->count);wipe(s->prior,s->prior_count);wipe(s->preedit,s->preedit_count);wipe(s->pending_composition,s->pending_composition_count);g_free(s->observed_document);g_cond_clear(&s->changed);g_mutex_clear(&s->mutex);g_thread_unref(s->owner);g_free(s);}
static void clear_pending(BB10IMEEditorSnapshot* s)
{wipe(s->prior,s->prior_count);s->prior=NULL;s->prior_count=s->prior_cursor=s->prior_selection=0;wipe(s->pending_composition,s->pending_composition_count);s->pending_composition=NULL;s->pending_composition_count=0;s->pending_region_start=s->pending_region_end=s->pending_region_scalar_start=s->pending_region_scalar_end=0;s->pending_token=0;s->delete_pending=FALSE;s->mutation_sent=FALSE;s->causal_pending=FALSE;s->causal_observed_expected=FALSE;s->causal_region_fixture=FALSE;s->causal_region_utf16=FALSE;s->causal_unicode_delete=FALSE;}
static void clear_preedit(BB10IMEEditorSnapshot* s)
{wipe(s->preedit,s->preedit_count);s->preedit=NULL;s->preedit_count=0;s->preedit_revision=0;}
static void settle_wait(BB10IMEEditorSnapshot* s,BB10IMEWaitResult result)
{if(s->waiting_token){s->completed_token=s->waiting_token;s->completion=result;g_cond_broadcast(&s->changed);}}
static void invalidate_locked(BB10IMEEditorSnapshot* s)
{
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
if(s->proof_barrier_enabled && s->proof_barrier.count)s->mutation_unknown=TRUE;
clear_preedit_proofs(s);
#endif
wipe(s->text,s->count);s->text=NULL;s->count=s->cursor=s->selection=0;clear_preedit(s);if(s->mutation_sent)s->mutation_unknown=TRUE;settle_wait(s,s->mutation_sent?BB10_IME_WAIT_UNKNOWN:BB10_IME_WAIT_FAILED);clear_pending(s);bb10_ime_publication_retire(&s->publications);s->valid=FALSE;s->active=FALSE;}
void bb10_ime_editor_snapshot_invalidate(BB10IMEEditorSnapshot* s)
{if(!s)return;g_mutex_lock(&s->mutex);invalidate_locked(s);g_mutex_unlock(&s->mutex);}
void bb10_ime_editor_snapshot_invalidate_unknown(BB10IMEEditorSnapshot* s)
{if(!s)return;g_mutex_lock(&s->mutex);s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);}
BB10IMEIdentityResult bb10_ime_editor_snapshot_observe_identity(BB10IMEEditorSnapshot* s,guint64 node,guint64 epoch)
{
    if(!s || !bb10_ime_editor_snapshot_is_owner_thread(s))return BB10_IME_IDENTITY_REJECTED;
    g_mutex_lock(&s->mutex);BB10IMEIdentityResult result;
    if(!s->active)result=BB10_IME_IDENTITY_REJECTED;
    else if(!s->observed_node && node && epoch && (s->delete_pending || s->waiting_token)){invalidate_locked(s);result=BB10_IME_IDENTITY_RETIRED;}
    else if(!s->observed_node && node && epoch){s->observed_node=node;s->observed_focus_epoch=epoch;result=BB10_IME_IDENTITY_BOUND;}
    else if(s->observed_node && node==s->observed_node && epoch==s->observed_focus_epoch)result=BB10_IME_IDENTITY_MATCHED;
    else if(s->observed_node){invalidate_locked(s);result=BB10_IME_IDENTITY_RETIRED;}
    else result=BB10_IME_IDENTITY_REJECTED;
    g_mutex_unlock(&s->mutex);return result;
}
static gboolean valid_document_uuid(const gchar* text)
{
    if(!text || strlen(text)!=36)return FALSE;
    for(guint i=0;i<36;i++)if((i==8 || i==13 || i==18 || i==23)?text[i]!='-':!g_ascii_isxdigit(text[i]))return FALSE;
    return TRUE;
}
gboolean bb10_ime_editor_snapshot_observe_document(BB10IMEEditorSnapshot* s,guint64 process,const gchar* document)
{
    if(!s || !bb10_ime_editor_snapshot_is_owner_thread(s))return FALSE;
    g_mutex_lock(&s->mutex);
    if(!s->active || !s->observed_node || !process || !valid_document_uuid(document)){
        if(s->active && s->observed_document)invalidate_locked(s);
        g_mutex_unlock(&s->mutex);return FALSE;
    }
    if(s->observed_document){
        gboolean same=s->observed_process==process && !strcmp(s->observed_document,document);
        if(!same)invalidate_locked(s);
        g_mutex_unlock(&s->mutex);return same;
    }
    if(s->delete_pending || s->waiting_token){invalidate_locked(s);g_mutex_unlock(&s->mutex);return FALSE;}
    gchar* copy=g_try_malloc(37);if(!copy){g_mutex_unlock(&s->mutex);return FALSE;}
    memcpy(copy,document,37);s->observed_document=copy;s->observed_process=process;
    g_mutex_unlock(&s->mutex);return TRUE;
}
gboolean bb10_ime_editor_snapshot_has_document(BB10IMEEditorSnapshot* s)
{if(!s)return FALSE;g_mutex_lock(&s->mutex);gboolean result=s->active && s->valid && s->observed_node && s->observed_process && s->observed_document && !s->mutation_unknown;g_mutex_unlock(&s->mutex);return result;}
gboolean bb10_ime_editor_snapshot_require_identity(BB10IMEEditorSnapshot* s)
{
    if(!s || !bb10_ime_editor_snapshot_is_owner_thread(s))return FALSE;
    g_mutex_lock(&s->mutex);gboolean ok=s->active && !s->delete_pending && !s->waiting_token;
    if(ok)s->require_identity=TRUE;
    g_mutex_unlock(&s->mutex);return ok;
}
gboolean bb10_ime_editor_snapshot_require_publication_order(BB10IMEEditorSnapshot* s)
{
    if(!s || !bb10_ime_editor_snapshot_is_owner_thread(s))return FALSE;
    g_mutex_lock(&s->mutex);gboolean ok=s->active && s->require_identity && !s->valid && !s->delete_pending && !s->waiting_token;
    if(ok)s->require_publication_order=TRUE;
    g_mutex_unlock(&s->mutex);return ok;
}
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
gboolean bb10_ime_editor_snapshot_enable_preedit_barrier(BB10IMEEditorSnapshot* s)
{
    if(!s || !bb10_ime_editor_snapshot_is_owner_thread(s))return FALSE;
    g_mutex_lock(&s->mutex);
    gboolean ok=s->active && s->require_identity && s->require_publication_order && !s->valid && !s->proof_barrier_enabled && bb10_composition_barrier_init(&s->proof_barrier,1);
    if(ok)s->proof_barrier_enabled=TRUE;
    g_mutex_unlock(&s->mutex);return ok;
}
#endif
gboolean bb10_ime_editor_snapshot_has_unknown(BB10IMEEditorSnapshot* s)
{if(!s)return TRUE;g_mutex_lock(&s->mutex);gboolean unknown=s->mutation_unknown;g_mutex_unlock(&s->mutex);return unknown;}
gboolean bb10_ime_editor_snapshot_is_bound(BB10IMEEditorSnapshot* s)
{if(!s)return FALSE;g_mutex_lock(&s->mutex);gboolean bound=s->active && s->valid && s->observed_node && !s->mutation_unknown;g_mutex_unlock(&s->mutex);return bound;}
static BB10IMEUpdateResult apply_snapshot(BB10IMEEditorSnapshot* s,guint64 serial,gboolean sequenced,const char* text,gsize bytes,gsize cursor,gsize selection,const char* composition,gsize composition_bytes,gboolean composition_provided)
{
    if(!s)return BB10_IME_SNAPSHOT_REJECTED;
    g_mutex_lock(&s->mutex);
    if(!s->active || (sequenced && !s->require_publication_order)){g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_REJECTED;}
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
    if(s->proof_barrier_enabled && s->proof_barrier.count){
        if(s->delete_pending || !sequenced || !composition_provided || !text || !composition || bytes>MAX_SURROUNDING_BYTES || composition_bytes>MAX_SURROUNDING_BYTES || cursor>bytes || selection>bytes ||
           !g_utf8_validate(text,(gssize)bytes,NULL) || !g_utf8_validate(text,(gssize)cursor,NULL) || !g_utf8_validate(text,(gssize)selection,NULL) || !g_utf8_validate(composition,(gssize)composition_bytes,NULL)){
            s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_REJECTED;
        }
        BB10CompositionDecision decision=bb10_composition_barrier_publication(&s->proof_barrier,1,serial);
        if(decision==BB10_COMPOSITION_DEFER){
            if(serial==s->deferred_serial && (bytes!=s->deferred_bytes || cursor!=s->deferred_cursor || selection!=s->deferred_selection || composition_bytes!=s->deferred_composition_bytes || memcmp(text,s->deferred_text,bytes) || memcmp(composition,s->deferred_composition,composition_bytes))){
                s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_REJECTED;
            }
            if(serial>s->deferred_serial){
                gchar* new_text=g_try_malloc(bytes+1);gchar* new_composition=g_try_malloc(composition_bytes+1);
                if(!new_text || !new_composition){g_free(new_text);g_free(new_composition);s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_REJECTED;}
                memcpy(new_text,text,bytes);new_text[bytes]=0;memcpy(new_composition,composition,composition_bytes);new_composition[composition_bytes]=0;
                clear_deferred_preedit(s);s->deferred_text=new_text;s->deferred_bytes=bytes;s->deferred_cursor=cursor;s->deferred_selection=selection;
                s->deferred_composition=new_composition;s->deferred_composition_bytes=composition_bytes;s->deferred_serial=serial;
            }
            g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_STALE;
        }
        if(decision==BB10_COMPOSITION_STALE){g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_STALE;}
        s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_REJECTED;
    }
#endif
    if(s->require_publication_order){
        BB10IMEPublicationResult order=bb10_ime_publication_observe(&s->publications,serial);
        if(order!=BB10_IME_PUBLICATION_NEW){g_mutex_unlock(&s->mutex);return order==BB10_IME_PUBLICATION_STALE?BB10_IME_SNAPSHOT_STALE:BB10_IME_SNAPSHOT_REJECTED;}
        /* Sequence alone says nothing about whether WebCore still owns the
         * local preedit. The optional research path compares its contents
         * and the collapsed insertion point below. */
        if(s->preedit_count && !s->delete_pending && !composition_provided){s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_REJECTED;}
    }
    if(!text || bytes>MAX_SURROUNDING_BYTES || cursor>bytes || selection>bytes ||
       !g_utf8_validate(text,(gssize)bytes,NULL) || !g_utf8_validate(text,(gssize)cursor,NULL) ||
       !g_utf8_validate(text,(gssize)selection,NULL)){
        if(s->mutation_sent)invalidate_locked(s);else {wipe(s->text,s->count);s->text=NULL;s->count=s->cursor=s->selection=0;clear_preedit(s);settle_wait(s,BB10_IME_WAIT_FAILED);clear_pending(s);s->valid=FALSE;}g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_REJECTED;
    }
    glong count=0;gunichar* copy=g_utf8_to_ucs4_fast(text,(glong)bytes,&count);
    gsize cursor_index=(gsize)g_utf8_pointer_to_offset(text,text+cursor),selection_index=(gsize)g_utf8_pointer_to_offset(text,text+selection);
    if(s->require_publication_order && !s->delete_pending && composition_provided){
        if(!composition || composition_bytes>MAX_SURROUNDING_BYTES || !g_utf8_validate(composition,(gssize)composition_bytes,NULL)){
            wipe(copy,(gsize)count);s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_REJECTED;
        }
        glong composition_count=0;gunichar* remote=g_utf8_to_ucs4_fast(composition,(glong)composition_bytes,&composition_count);
        gboolean same=(gsize)composition_count==s->preedit_count && (!s->preedit_count ||
            (cursor_index==s->cursor && selection_index==cursor_index && !memcmp(remote,s->preedit,s->preedit_count*sizeof(*remote))));
        if(!same && g_getenv("BB10_RESEARCH_IME_TRACE"))
            g_printerr("IMF_COMPOSITION_MISMATCH serial=%llu local_scalars=%u remote_scalars=%u same_cursor=%d collapsed=%d\n",(unsigned long long)serial,(unsigned)s->preedit_count,(unsigned)composition_count,cursor_index==s->cursor,selection_index==cursor_index);
        wipe(remote,(gsize)composition_count);
        if(!same){wipe(copy,(gsize)count);s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_REJECTED;}
    }
    if(s->delete_pending){
        gboolean expected=(gsize)count==s->count && cursor_index==s->cursor && selection_index==s->selection && (!s->count || !memcmp(copy,s->text,s->count*sizeof(*copy)));
        gboolean prior=(gsize)count==s->prior_count && cursor_index==s->prior_cursor && selection_index==s->prior_selection && (!s->prior_count || !memcmp(copy,s->prior,s->prior_count*sizeof(*copy)));
        wipe(copy,(gsize)count);
        if(s->causal_region_fixture && s->mutation_sent && !count && !cursor_index && !selection_index){s->causal_observed_expected=TRUE;g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_STALE;}
        if(s->causal_region_fixture && prior){g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_STALE;}
        if(expected && s->mutation_sent && s->causal_pending){s->causal_observed_expected=TRUE;g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_STALE;}
        if(expected && s->mutation_sent){settle_wait(s,BB10_IME_WAIT_ACKNOWLEDGED);clear_pending(s);g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_ACKNOWLEDGED;}
        if(prior){g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_STALE;}
        if(s->mutation_sent)invalidate_locked(s);else {wipe(s->text,s->count);s->text=NULL;s->count=s->cursor=s->selection=0;clear_preedit(s);settle_wait(s,BB10_IME_WAIT_FAILED);clear_pending(s);s->valid=FALSE;}g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_REJECTED;
    }
    if(cursor_index!=selection_index)clear_preedit(s);
    wipe(s->text,s->count);s->text=copy;s->count=(gsize)count;s->cursor=cursor_index;s->selection=selection_index;s->valid=TRUE;g_mutex_unlock(&s->mutex);return BB10_IME_SNAPSHOT_APPLIED;
}
BB10IMEUpdateResult bb10_ime_editor_snapshot_apply(BB10IMEEditorSnapshot* s,const char* text,gsize bytes,gsize cursor,gsize selection)
{return apply_snapshot(s,0,FALSE,text,bytes,cursor,selection,NULL,0,FALSE);}
BB10IMEUpdateResult bb10_ime_editor_snapshot_apply_sequenced(BB10IMEEditorSnapshot* s,guint64 serial,const char* text,gsize bytes,gsize cursor,gsize selection)
{return apply_snapshot(s,serial,TRUE,text,bytes,cursor,selection,NULL,0,FALSE);}
BB10IMEUpdateResult bb10_ime_editor_snapshot_apply_sequenced_composition(BB10IMEEditorSnapshot* s,guint64 serial,const char* text,gsize bytes,gsize cursor,gsize selection,const char* composition,gsize composition_bytes)
{return apply_snapshot(s,serial,TRUE,text,bytes,cursor,selection,composition,composition_bytes,TRUE);}
gboolean bb10_ime_editor_snapshot_update(BB10IMEEditorSnapshot* s,const char* text,gsize bytes,gsize cursor,gsize selection)
{return bb10_ime_editor_snapshot_apply(s,text,bytes,cursor,selection)!=BB10_IME_SNAPSHOT_REJECTED;}
static gboolean set_preedit(BB10IMEEditorSnapshot* s,const guint32* text,gsize count,guint64 revision,gboolean tagged,BB10IMEOperationIdentity* identity,guint32 native_pid,guint32 native_component,guint64 dispatch_epoch,gboolean commit)
{
#if !defined(BB10_RESEARCH_PREEDIT_BARRIER)
    (void)commit;
#endif
    if(identity)memset(identity,0,sizeof(*identity));
    if(!s || count>MAX_QUERY_UNITS || (count && !text))return FALSE;
    for(gsize i=0;i<count;i++)if(!text[i] || !g_unichar_validate(text[i]))return FALSE;
    gunichar* copy=count?g_memdup2(text,count*sizeof(*text)):NULL;
    g_mutex_lock(&s->mutex);
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
    if(commit && !s->proof_barrier_enabled){g_mutex_unlock(&s->mutex);wipe(copy,count);return FALSE;}
#endif
    if(!s->active || !s->valid || s->delete_pending || s->waiting_token || s->cursor!=s->selection || (tagged && (!revision || revision<=s->producer_revision)) ||
       (identity && (!tagged || !s->require_identity || s->mutation_unknown || !s->observed_node || !s->observed_focus_epoch || !s->observed_process || !s->observed_document))){g_mutex_unlock(&s->mutex);wipe(copy,count);return FALSE;}
    if(identity){identity->node=s->observed_node;identity->focus_epoch=s->observed_focus_epoch;identity->process=s->observed_process;identity->native_pid=native_pid;identity->native_component=native_component;identity->dispatch_epoch=dispatch_epoch;memcpy(identity->document,s->observed_document,sizeof(identity->document));}
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
    if(s->proof_barrier_enabled){
        gboolean clear=!commit && !count;
        guint slot=0;while(slot<BB10_COMPOSITION_MAX_PENDING && s->preedit_proofs[slot].proof)slot++;
        /* Each operation is proved against the producer projection at its
         * own revision; no projected delete may be sent before the barrier
         * confirms every preceding operation. */
        if(!identity || !native_pid || !dispatch_epoch || (commit && !count) || slot==BB10_COMPOSITION_MAX_PENDING || ((commit || clear) && !s->preedit_count)){wipe(copy,count);s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return FALSE;}
        gchar* base=s->count?g_ucs4_to_utf8(s->text,(glong)s->count,NULL,NULL,NULL):g_strdup("");
        gchar* comp=count?g_ucs4_to_utf8(copy,(glong)count,NULL,NULL,NULL):g_strdup("");
        gsize base_bytes=base?strlen(base):0,comp_bytes=comp?strlen(comp):0;guint64 cursor16=0,selection16=0;
        for(gsize i=0;i<s->cursor;i++)cursor16+=s->text[i]>0xffff?2:1;
        for(gsize i=0;i<s->selection;i++)selection16+=s->text[i]>0xffff?2:1;
        BB10IMEPreeditProof* proof=base && comp?(commit?bb10_ime_commit_proof_new(revision,identity,base,base_bytes,cursor16,selection16,comp,comp_bytes):clear?bb10_ime_clear_preedit_proof_new(revision,identity,base,base_bytes,cursor16,selection16):bb10_ime_preedit_proof_new(revision,identity,base,base_bytes,cursor16,selection16,comp,comp_bytes)):NULL;
        wipe_utf8(base,base_bytes);wipe_utf8(comp,comp_bytes);
        if(!proof){wipe(copy,count);s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return FALSE;}
        gunichar* projected=NULL;
        if(commit){
            if(s->count>MAX_QUERY_UNITS-count || !(projected=g_try_new(gunichar,s->count+count))){bb10_ime_preedit_proof_free(proof);wipe(copy,count);s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return FALSE;}
            if(s->cursor)memcpy(projected,s->text,s->cursor*sizeof(*projected));
            memcpy(projected+s->cursor,copy,count*sizeof(*projected));
            if(s->count>s->cursor)memcpy(projected+s->cursor+count,s->text+s->cursor,(s->count-s->cursor)*sizeof(*projected));
        }
        if(!s->proof_barrier.count && s->publications.latest>s->proof_barrier.confirmed_serial)s->proof_barrier.confirmed_serial=s->publications.latest;
        if(!bb10_composition_barrier_issue_revision(&s->proof_barrier,1,revision)){wipe(projected,s->count+count);bb10_ime_preedit_proof_free(proof);wipe(copy,count);s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return FALSE;}
        s->preedit_proofs[slot].revision=revision;s->preedit_proofs[slot].proof=proof;s->proof_pending_commit|=commit || clear;
        if(commit){wipe(s->text,s->count);s->text=projected;s->count+=count;s->cursor+=count;s->selection=s->cursor;wipe(copy,count);copy=NULL;count=0;}
    }
#endif
    wipe(s->preedit,s->preedit_count);s->preedit=copy;s->preedit_count=count;s->preedit_revision=tagged?revision:0;if(tagged)s->producer_revision=revision;g_mutex_unlock(&s->mutex);return TRUE;
}
gboolean bb10_ime_editor_snapshot_set_preedit(BB10IMEEditorSnapshot* s,const guint32* text,gsize count){return set_preedit(s,text,count,0,FALSE,NULL,0,0,0,FALSE);}
gboolean bb10_ime_editor_snapshot_set_preedit_revision(BB10IMEEditorSnapshot* s,const guint32* text,gsize count,guint64 revision){return set_preedit(s,text,count,revision,TRUE,NULL,0,0,0,FALSE);}
gboolean bb10_ime_editor_snapshot_set_preedit_identified(BB10IMEEditorSnapshot* s,const guint32* text,gsize count,guint64 revision,BB10IMEOperationIdentity* identity){if(!identity)return FALSE;return set_preedit(s,text,count,revision,TRUE,identity,0,0,0,FALSE);}
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
gboolean bb10_ime_editor_snapshot_set_preedit_bound(BB10IMEEditorSnapshot* s,const guint32* text,gsize count,guint64 revision,guint32 pid,guint32 component,guint64 epoch,BB10IMEOperationIdentity* identity)
{if(!identity)return FALSE;return set_preedit(s,text,count,revision,TRUE,identity,pid,component,epoch,FALSE);}
gboolean bb10_ime_editor_snapshot_set_commit_bound(BB10IMEEditorSnapshot* s,const guint32* text,gsize count,guint64 revision,guint32 pid,guint32 component,guint64 epoch,BB10IMEOperationIdentity* identity)
{if(!identity)return FALSE;return set_preedit(s,text,count,revision,TRUE,identity,pid,component,epoch,TRUE);}
gboolean bb10_ime_editor_snapshot_preedit_sent(BB10IMEEditorSnapshot* s,guint64 revision)
{
    if(!s)return FALSE;
    g_mutex_lock(&s->mutex);
    gboolean ok=s->active && s->valid && s->proof_barrier_enabled && bb10_composition_barrier_mark_sent(&s->proof_barrier,1,revision);
    g_mutex_unlock(&s->mutex);return ok;
}
BB10IMEPreeditProofResult bb10_ime_editor_snapshot_preedit_reply(BB10IMEEditorSnapshot* s,guint64 revision,const BB10IMEOperationIdentity* identity,guint64 serial,const char* surrounding,gsize bytes,guint64 cursor,guint64 selection,const char* composition,gsize composition_bytes)
{
    if(!s)return BB10_PREEDIT_PROOF_REJECTED;
    g_mutex_lock(&s->mutex);
    if(!s->active || !s->valid || !s->proof_barrier_enabled){g_mutex_unlock(&s->mutex);return BB10_PREEDIT_PROOF_REJECTED;}
    guint slot=0;while(slot<BB10_COMPOSITION_MAX_PENDING && s->preedit_proofs[slot].revision!=revision)slot++;
    if(slot==BB10_COMPOSITION_MAX_PENDING || !s->preedit_proofs[slot].proof || !bb10_ime_preedit_proof_matches(s->preedit_proofs[slot].proof,revision,identity,serial,surrounding,bytes,cursor,selection,composition,composition_bytes)){
        s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_PREEDIT_PROOF_REJECTED;
    }
    if(serial==s->deferred_serial && (bytes!=s->deferred_bytes || composition_bytes!=s->deferred_composition_bytes ||
       cursor!=utf16_prefix(s->deferred_text,s->deferred_cursor) || selection!=utf16_prefix(s->deferred_text,s->deferred_selection) ||
       memcmp(surrounding,s->deferred_text,bytes) || memcmp(composition,s->deferred_composition,composition_bytes))){
        s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_PREEDIT_PROOF_REJECTED;
    }
    BB10CompositionDecision decision=bb10_composition_barrier_reply(&s->proof_barrier,1,revision,serial,TRUE);
    if(decision!=BB10_COMPOSITION_DEFER && decision!=BB10_COMPOSITION_CURRENT && decision!=BB10_COMPOSITION_VERIFY){
        s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_PREEDIT_PROOF_REJECTED;
    }
    bb10_ime_preedit_proof_free(s->preedit_proofs[slot].proof);s->preedit_proofs[slot].proof=NULL;s->preedit_proofs[slot].revision=0;
    if(decision==BB10_COMPOSITION_VERIFY){s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_PREEDIT_PROOF_RECHECK;}
    if(decision==BB10_COMPOSITION_CURRENT && bb10_ime_publication_observe(&s->publications,serial)!=BB10_IME_PUBLICATION_NEW){
        s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_PREEDIT_PROOF_REJECTED;
    }
    if(decision==BB10_COMPOSITION_CURRENT && s->proof_pending_commit){
        glong count=0;gunichar* confirmed=g_utf8_to_ucs4_fast(surrounding,(glong)bytes,&count);
        guint64 units=0;gsize position=0;while(position<(gsize)count && units<cursor){units+=confirmed[position]>0xffff?2:1;position++;}
        if(units!=cursor || cursor!=selection){wipe(confirmed,(gsize)count);s->mutation_unknown=TRUE;invalidate_locked(s);g_mutex_unlock(&s->mutex);return BB10_PREEDIT_PROOF_REJECTED;}
        wipe(s->text,s->count);s->text=confirmed;s->count=(gsize)count;s->cursor=s->selection=position;s->proof_pending_commit=FALSE;
    }
    if(decision==BB10_COMPOSITION_CURRENT)clear_deferred_preedit(s);
    g_mutex_unlock(&s->mutex);return decision==BB10_COMPOSITION_CURRENT?BB10_PREEDIT_PROOF_CURRENT:BB10_PREEDIT_PROOF_PENDING;
}
#endif
guint64 bb10_ime_editor_snapshot_preedit_revision(BB10IMEEditorSnapshot* s){if(!s)return 0;g_mutex_lock(&s->mutex);guint64 revision=s->active?s->preedit_revision:0;g_mutex_unlock(&s->mutex);return revision;}
static gboolean valid_unit(BB10IMEIndexUnit unit){return unit==BB10_IME_INDEX_SCALARS || unit==BB10_IME_INDEX_UTF16;}
static guint32 width(gunichar c,BB10IMEIndexUnit unit){return unit==BB10_IME_INDEX_UTF16 && c>0xffff?2u:1u;}
static gboolean preedit_transition_pending(const BB10IMEEditorSnapshot* s)
{
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
    return s->proof_barrier_enabled && (s->proof_barrier.count || s->proof_barrier.verification_required);
#else
    (void)s;return FALSE;
#endif
}
gboolean bb10_ime_editor_snapshot_can_delete_one_before(BB10IMEEditorSnapshot* s)
{
    if(!s)return FALSE;
    g_mutex_lock(&s->mutex);
    gboolean ok=s->valid && !s->require_identity && !s->observed_node && !s->delete_pending && !s->waiting_token && !s->preedit_count && !preedit_transition_pending(s) && s->cursor==s->selection && s->cursor>0 && s->text[s->cursor-1]<=0xffff;
    g_mutex_unlock(&s->mutex);return ok;
}
gboolean bb10_ime_editor_snapshot_prepare_delete(BB10IMEEditorSnapshot* s,guint64* token)
{
    if(token)*token=0;
    if(!s || !token)return FALSE;
    g_mutex_lock(&s->mutex);
    if(!s->valid || s->require_identity || s->observed_node || s->delete_pending || s->waiting_token || s->preedit_count || preedit_transition_pending(s) || s->cursor!=s->selection || !s->cursor || s->text[s->cursor-1]>0xffff || s->next_token==G_MAXUINT64){g_mutex_unlock(&s->mutex);return FALSE;}
    s->prior=g_new(gunichar,s->count);memcpy(s->prior,s->text,s->count*sizeof(*s->text));
    s->prior_count=s->count;s->prior_cursor=s->cursor;s->prior_selection=s->selection;
    memmove(&s->text[s->cursor-1],&s->text[s->cursor],(s->count-s->cursor)*sizeof(*s->text));
    --s->count;--s->cursor;--s->selection;s->text[s->count]=0;
    s->delete_pending=TRUE;s->pending_token=++s->next_token;*token=s->pending_token;g_mutex_unlock(&s->mutex);return TRUE;
}
gboolean bb10_ime_editor_snapshot_prepare_causal_delete(BB10IMEEditorSnapshot* s,BB10IMECausalDelete* request)
{
    if(request)memset(request,0,sizeof(*request));
    if(!s || !request)return FALSE;
    g_mutex_lock(&s->mutex);
    if(!s->active || !s->valid || !s->require_identity || !s->observed_node || !s->observed_focus_epoch || !s->observed_process || !s->observed_document || s->mutation_unknown ||
       s->delete_pending || s->waiting_token || s->preedit_count || preedit_transition_pending(s) || s->cursor!=s->selection || !s->cursor || s->next_token==G_MAXUINT64){g_mutex_unlock(&s->mutex);return FALSE;}
    for(gsize i=0;i<s->count;i++)if(!s->text[i] || s->text[i]>0x7f){g_mutex_unlock(&s->mutex);return FALSE;}
    gunichar* prior=g_try_new(gunichar,s->count);gchar* text=g_try_malloc(s->count+1);gchar* document=g_try_malloc(37);
    if(!prior || !text || !document){g_free(prior);g_free(text);g_free(document);g_mutex_unlock(&s->mutex);return FALSE;}
    memcpy(prior,s->text,s->count*sizeof(*prior));for(gsize i=0;i<s->count;i++)text[i]=(gchar)s->text[i];text[s->count]=0;
    request->text=text;request->length=(guint32)s->count;request->cursor=(guint32)s->cursor;request->selection=(guint32)s->selection;
    memcpy(document,s->observed_document,37);request->document=document;request->process=s->observed_process;request->node=s->observed_node;request->focus_epoch=s->observed_focus_epoch;
    s->prior=prior;s->prior_count=s->count;s->prior_cursor=s->cursor;s->prior_selection=s->selection;
    memmove(s->text+s->cursor-1,s->text+s->cursor,(s->count-s->cursor)*sizeof(*s->text));
    --s->count;--s->cursor;--s->selection;s->text[s->count]=0;
    s->delete_pending=TRUE;s->causal_pending=TRUE;s->pending_token=++s->next_token;request->token=s->pending_token;
    g_mutex_unlock(&s->mutex);return TRUE;
}
/* Exact local tests only: delete a BMP Han after an emoji, then delete the
 * emoji. Stored positions are scalars; WPE uses UTF-8 bytes and DOM UTF-16. */
gboolean bb10_ime_editor_snapshot_prepare_pinyin_delete_fixture(BB10IMEEditorSnapshot* s,BB10IMECausalDelete* request)
{
    if(request)memset(request,0,sizeof(*request));
    if(!s || !request)return FALSE;
    const gunichar fixed[]={0x1f600,0x54c8};
    g_mutex_lock(&s->mutex);
    if(!s->active || !s->valid || !s->require_identity || !s->observed_node || !s->observed_focus_epoch || !s->observed_process || !s->observed_document || s->mutation_unknown ||
       s->delete_pending || s->waiting_token || s->preedit_count || preedit_transition_pending(s) || (s->count!=1 && s->count!=2) || s->cursor!=s->count || s->selection!=s->count || s->next_token==G_MAXUINT64 || memcmp(s->text,fixed,s->count*sizeof(*fixed))){g_mutex_unlock(&s->mutex);return FALSE;}
    gsize prior_count=s->count;glong bytes=0;
    gunichar* prior=g_try_new(gunichar,prior_count);gchar* text=g_ucs4_to_utf8(s->text,(glong)prior_count,NULL,&bytes,NULL);gchar* document=g_try_malloc(37);
    if(!prior || !text || !document){g_free(prior);g_free(text);g_free(document);g_mutex_unlock(&s->mutex);return FALSE;}
    memcpy(prior,fixed,prior_count*sizeof(*prior));memcpy(document,s->observed_document,37);
    request->text=text;request->length=(guint32)bytes;request->cursor=request->selection=(guint32)bytes;request->document=document;
    request->process=s->observed_process;request->node=s->observed_node;request->focus_epoch=s->observed_focus_epoch;
    s->prior=prior;s->prior_count=s->prior_cursor=s->prior_selection=prior_count;
    s->count=s->cursor=s->selection=prior_count-1;s->text[s->count]=0;
    s->delete_pending=TRUE;s->causal_pending=TRUE;s->causal_unicode_delete=TRUE;s->pending_token=++s->next_token;request->token=s->pending_token;
    g_mutex_unlock(&s->mutex);return TRUE;
}
/* Local-fixture experiment only. The request describes a single scalar,
 * not a grapheme cluster; the remote side must validate its own full state. */
gboolean bb10_ime_editor_snapshot_prepare_scalar_delete_fixture(BB10IMEEditorSnapshot* s,BB10IMECausalDelete* request)
{
    if(request)memset(request,0,sizeof(*request));
    if(!s || !request)return FALSE;
    g_mutex_lock(&s->mutex);
    if(!s->active || !s->valid || !s->require_identity || !s->observed_node || !s->observed_focus_epoch || !s->observed_process || !s->observed_document || s->mutation_unknown ||
       s->delete_pending || s->waiting_token || s->preedit_count || preedit_transition_pending(s) || s->cursor!=s->selection || s->next_token==G_MAXUINT64){g_mutex_unlock(&s->mutex);return FALSE;}
    BB10IMEScalarDeletePlan* plan=bb10_ime_scalar_delete_plan_new(s->text,s->count,s->cursor);
    if(!plan){g_mutex_unlock(&s->mutex);return FALSE;}
    glong bytes=0;gchar* text=g_ucs4_to_utf8(s->text,(glong)s->count,NULL,&bytes,NULL);gchar* document=g_try_malloc(37);gunichar* prior=g_try_new(gunichar,s->count);
    if(!text || !document || !prior){wipe_utf8(text,bytes>0?(gsize)bytes:0);g_free(document);g_free(prior);bb10_ime_scalar_delete_plan_free(plan);g_mutex_unlock(&s->mutex);return FALSE;}
    guint32 cursor_bytes=0;for(gsize i=0;i<s->cursor;i++)cursor_bytes+=(guint32)g_unichar_to_utf8(s->text[i],NULL);
    memcpy(prior,s->text,s->count*sizeof(*prior));memcpy(document,s->observed_document,37);
    request->text=text;request->length=(guint32)bytes;request->cursor=request->selection=cursor_bytes;request->document=document;
    request->process=s->observed_process;request->node=s->observed_node;request->focus_epoch=s->observed_focus_epoch;
    s->prior=prior;s->prior_count=s->count;s->prior_cursor=s->cursor;s->prior_selection=s->selection;
    wipe(s->text,s->count);s->text=plan->base;s->count=plan->base_length;s->cursor=s->selection=plan->base_cursor_scalar;plan->base=NULL;plan->base_length=0;
    bb10_ime_scalar_delete_plan_free(plan);s->delete_pending=TRUE;s->causal_pending=TRUE;s->causal_unicode_delete=TRUE;s->pending_token=++s->next_token;request->token=s->pending_token;
    g_mutex_unlock(&s->mutex);return TRUE;
}
gboolean bb10_ime_editor_snapshot_prepare_causal_region_fixture(BB10IMEEditorSnapshot* s,guint32 start,guint32 end,BB10IMECausalDelete* request)
{
    if(request)memset(request,0,sizeof(*request));
    if(!s || !request || start!=0 || end!=4)return FALSE;
    static const gunichar fixed[]={'t','e','s','t'};
    g_mutex_lock(&s->mutex);
    if(!s->active || !s->valid || !s->require_identity || !s->observed_node || !s->observed_focus_epoch || !s->observed_process || !s->observed_document || s->mutation_unknown ||
       s->delete_pending || s->waiting_token || s->preedit_count || preedit_transition_pending(s) || s->count!=4 || s->cursor!=4 || s->selection!=4 || s->next_token==G_MAXUINT64 || memcmp(s->text,fixed,sizeof(fixed))){g_mutex_unlock(&s->mutex);return FALSE;}
    gunichar* prior=g_try_new(gunichar,4);gchar* text=g_try_malloc(5);gchar* document=g_try_malloc(37);
    if(!prior || !text || !document){g_free(prior);g_free(text);g_free(document);g_mutex_unlock(&s->mutex);return FALSE;}
    memcpy(prior,fixed,sizeof(fixed));memcpy(text,"test",5);memcpy(document,s->observed_document,37);
    request->text=text;request->length=4;request->cursor=request->selection=4;request->document=document;
    request->process=s->observed_process;request->node=s->observed_node;request->focus_epoch=s->observed_focus_epoch;
    s->prior=prior;s->prior_count=s->prior_cursor=s->prior_selection=4;
    s->delete_pending=TRUE;s->causal_pending=TRUE;s->causal_region_fixture=TRUE;s->pending_token=++s->next_token;request->token=s->pending_token;
    g_mutex_unlock(&s->mutex);return TRUE;
}
static gboolean prepare_causal_region_utf16(BB10IMEEditorSnapshot* s,guint32 start,guint32 end,BB10IMECausalDelete* request,guint fixture_mode)
{
    if(request)memset(request,0,sizeof(*request));
    if(!s || !request)return FALSE;
    g_mutex_lock(&s->mutex);
    if(!s->active || !s->valid || !s->require_identity || !s->observed_node || !s->observed_focus_epoch || !s->observed_process || !s->observed_document || s->mutation_unknown ||
       s->delete_pending || s->waiting_token || s->preedit_count || preedit_transition_pending(s) || s->cursor!=s->selection || s->next_token==G_MAXUINT64){g_mutex_unlock(&s->mutex);return FALSE;}
    static const gunichar fixed_followup[]={'T','e','s','t','h','a'};
    if(fixture_mode==1 && (start!=0 || end!=6 || s->count!=6 || s->cursor!=6 || memcmp(s->text,fixed_followup,sizeof(fixed_followup)))){g_mutex_unlock(&s->mutex);return FALSE;}
    if(fixture_mode==2){for(gsize i=0;i<s->count;i++)if(s->text[i]<0x20 || s->text[i]>0x7e){g_mutex_unlock(&s->mutex);return FALSE;}}
    if(fixture_mode==3){
        if(start>=end || end>s->count || end!=s->cursor){g_mutex_unlock(&s->mutex);return FALSE;}
        guint32 start16=0,end16=0;
        for(gsize i=0;i<end;i++){guint32 units=width(s->text[i],BB10_IME_INDEX_UTF16);end16+=units;if(i<start)start16+=units;}
        start=start16;end=end16;
    }
    guint32 cursor16=0;for(gsize i=0;i<s->cursor;i++)cursor16+=width(s->text[i],BB10_IME_INDEX_UTF16);
    BB10IMERegionPlan* plan=bb10_ime_region_plan_new(s->text,s->count,cursor16,start,end);
    if(!plan){g_mutex_unlock(&s->mutex);return FALSE;}
    glong bytes=0;gchar* utf8=g_ucs4_to_utf8(s->text,(glong)s->count,NULL,&bytes,NULL);gchar* document=g_try_malloc(37);
    if(!utf8 || !document || bytes<0 || bytes>MAX_SURROUNDING_BYTES){wipe_utf8(utf8,bytes>0?(gsize)bytes:0);g_free(document);bb10_ime_region_plan_free(plan);g_mutex_unlock(&s->mutex);return FALSE;}
    memcpy(document,s->observed_document,37);request->document=document;request->text=utf8;request->length=(guint32)bytes;
    request->cursor=request->selection=cursor16;request->region_start=start;request->region_end=end;
    request->region_scalar_start=(guint32)plan->base_cursor_scalar;request->region_scalar_end=(guint32)(plan->base_cursor_scalar+plan->composition_length);
    request->process=s->observed_process;request->node=s->observed_node;request->focus_epoch=s->observed_focus_epoch;
    s->prior=s->text;s->prior_count=s->count;s->prior_cursor=s->cursor;s->prior_selection=s->selection;
    s->text=plan->base;s->count=plan->base_length;s->cursor=s->selection=plan->base_cursor_scalar;plan->base=NULL;plan->base_length=0;
    s->pending_composition=plan->composition;s->pending_composition_count=plan->composition_length;plan->composition=NULL;plan->composition_length=0;
    s->pending_region_start=start;s->pending_region_end=end;s->pending_region_scalar_start=request->region_scalar_start;s->pending_region_scalar_end=request->region_scalar_end;bb10_ime_region_plan_free(plan);
    s->delete_pending=TRUE;s->causal_pending=TRUE;s->causal_region_utf16=TRUE;s->pending_token=++s->next_token;request->token=s->pending_token;
    g_mutex_unlock(&s->mutex);return TRUE;
}
gboolean bb10_ime_editor_snapshot_prepare_causal_region_utf16(BB10IMEEditorSnapshot* s,guint32 start,guint32 end,BB10IMECausalDelete* request)
{return prepare_causal_region_utf16(s,start,end,request,0);}
gboolean bb10_ime_editor_snapshot_prepare_followup_region_fixture(BB10IMEEditorSnapshot* s,guint32 start,guint32 end,BB10IMECausalDelete* request)
{return prepare_causal_region_utf16(s,start,end,request,1);}
gboolean bb10_ime_editor_snapshot_prepare_ascii_region_fixture(BB10IMEEditorSnapshot* s,guint32 start,guint32 end,BB10IMECausalDelete* request)
{return prepare_causal_region_utf16(s,start,end,request,2);}
gboolean bb10_ime_editor_snapshot_prepare_scalar_region_fixture(BB10IMEEditorSnapshot* s,guint32 start,guint32 end,BB10IMECausalDelete* request)
{return prepare_causal_region_utf16(s,start,end,request,3);}
gboolean bb10_ime_editor_snapshot_copy_causal_delete(BB10IMEEditorSnapshot* s,guint64 token,BB10IMECausalDelete* request)
{
    if(request)memset(request,0,sizeof(*request));
    if(!s || !token || !request || !bb10_ime_editor_snapshot_is_owner_thread(s))return FALSE;
    g_mutex_lock(&s->mutex);
    if(!s->active || !s->causal_pending || s->mutation_sent || s->pending_token!=token || !s->prior || !s->observed_node || !s->observed_focus_epoch || !s->observed_process || !s->observed_document){g_mutex_unlock(&s->mutex);return FALSE;}
    gboolean unicode=s->causal_region_utf16 || s->causal_unicode_delete;
    glong bytes=0;gchar* text=unicode?g_ucs4_to_utf8(s->prior,(glong)s->prior_count,NULL,&bytes,NULL):g_try_malloc(s->prior_count+1);gchar* document=g_try_malloc(37);if(!text || !document){wipe_utf8(text,bytes>0?(gsize)bytes:0);g_free(document);g_mutex_unlock(&s->mutex);return FALSE;}
    if(!unicode){for(gsize i=0;i<s->prior_count;i++)text[i]=(gchar)s->prior[i];text[s->prior_count]=0;bytes=(glong)s->prior_count;}
    memcpy(document,s->observed_document,37);request->document=document;request->process=s->observed_process;request->token=token;request->node=s->observed_node;request->focus_epoch=s->observed_focus_epoch;
    guint32 cursor_bytes=0;if(s->causal_unicode_delete)for(gsize i=0;i<s->prior_cursor;i++)cursor_bytes+=(guint32)g_unichar_to_utf8(s->prior[i],NULL);
    request->text=text;request->length=(guint32)bytes;request->cursor=s->causal_region_utf16?s->pending_region_end:s->causal_unicode_delete?cursor_bytes:(guint32)s->prior_cursor;request->selection=request->cursor;
    if(s->causal_region_utf16){request->region_start=s->pending_region_start;request->region_end=s->pending_region_end;request->region_scalar_start=s->pending_region_scalar_start;request->region_scalar_end=s->pending_region_scalar_end;}
    g_mutex_unlock(&s->mutex);return TRUE;
}
void bb10_ime_causal_delete_clear(BB10IMECausalDelete* request)
{
    if(!request)return;
    if(request->text){volatile gchar* p=request->text;for(guint32 i=0;i<request->length;i++)p[i]=0;g_free(request->text);}
    g_free(request->document);
    memset(request,0,sizeof(*request));
}
static gboolean complete_causal_delete(BB10IMEEditorSnapshot* s,guint64 token,guint64 node,guint64 epoch,guint64 process,const gchar* document,BB10IMECausalResult result,guint64 serial,gboolean sequenced)
{
    if(!s || !token || !node || !epoch || !process || !valid_document_uuid(document) || !bb10_ime_editor_snapshot_is_owner_thread(s) ||
       (result!=BB10_IME_CAUSAL_REJECTED && result!=BB10_IME_CAUSAL_APPLIED && result!=BB10_IME_CAUSAL_UNCERTAIN))return FALSE;
    g_mutex_lock(&s->mutex);
    if(!s->active || (sequenced && !s->require_publication_order) || !s->causal_pending || !s->mutation_sent || s->pending_token!=token || s->observed_node!=node || s->observed_focus_epoch!=epoch || s->observed_process!=process || !s->observed_document || strcmp(s->observed_document,document)){g_mutex_unlock(&s->mutex);return FALSE;}
    if(s->require_publication_order && !bb10_ime_publication_commit_barrier(&s->publications,serial)){
        invalidate_locked(s);g_mutex_unlock(&s->mutex);return TRUE;
    }
    if(result==BB10_IME_CAUSAL_UNCERTAIN || (result==BB10_IME_CAUSAL_REJECTED && s->causal_observed_expected))invalidate_locked(s);
    else if(s->causal_region_utf16 && result==BB10_IME_CAUSAL_APPLIED){
        clear_preedit(s);s->preedit=s->pending_composition;s->preedit_count=s->pending_composition_count;s->pending_composition=NULL;s->pending_composition_count=0;
        clear_pending(s);s->valid=TRUE;settle_wait(s,BB10_IME_WAIT_ACKNOWLEDGED);
    } else if(s->causal_region_fixture && result==BB10_IME_CAUSAL_APPLIED){
        /* Fixed fixture: the correlated reply verified DOM value, selection,
         * composition bounds and empty surrounding context in WebProcess. */
        wipe(s->text,s->count);s->text=NULL;s->count=s->cursor=s->selection=0;
        clear_preedit(s);s->preedit=s->prior;s->preedit_count=s->prior_count;s->prior=NULL;s->prior_count=0;
        clear_pending(s);s->valid=TRUE;settle_wait(s,BB10_IME_WAIT_ACKNOWLEDGED);
    } else if(sequenced && s->causal_unicode_delete && result==BB10_IME_CAUSAL_APPLIED){
        /* The isolated Unicode delete reply explicitly verifies the exact
         * post-edit context, selection, identity and serial in WebProcess.
         * Promote that corroborated state before waking the native callback;
         * otherwise an immediate cursor query can observe a false zero. */
        clear_preedit(s);clear_pending(s);s->valid=TRUE;settle_wait(s,BB10_IME_WAIT_ACKNOWLEDGED);
    } else {
        /* Do not expose an inferred state, even after a successful reply. A
         * fresh publication is needed before servicing another IMF query. */
        settle_wait(s,result==BB10_IME_CAUSAL_APPLIED?BB10_IME_WAIT_ACKNOWLEDGED:BB10_IME_WAIT_FAILED);
        wipe(s->text,s->count);s->text=NULL;s->count=s->cursor=s->selection=0;clear_preedit(s);clear_pending(s);s->valid=FALSE;
    }
    g_mutex_unlock(&s->mutex);return TRUE;
}
gboolean bb10_ime_editor_snapshot_complete_causal_delete(BB10IMEEditorSnapshot* s,guint64 token,guint64 node,guint64 epoch,guint64 process,const gchar* document,BB10IMECausalResult result)
{return complete_causal_delete(s,token,node,epoch,process,document,result,0,FALSE);}
gboolean bb10_ime_editor_snapshot_complete_causal_delete_sequenced(BB10IMEEditorSnapshot* s,guint64 token,guint64 node,guint64 epoch,guint64 process,const gchar* document,BB10IMECausalResult result,guint64 serial)
{return complete_causal_delete(s,token,node,epoch,process,document,result,serial,TRUE);}
gboolean bb10_ime_editor_snapshot_prepare_region(BB10IMEEditorSnapshot* s,guint32 start,guint32 end,BB10IMEOwnedText** out,guint64* token)
{
    if(out)*out=NULL;
    if(token)*token=0;
    if(!s || !out || !token || start>=end || end-start>MAX_QUERY_UNITS)return FALSE;
    g_mutex_lock(&s->mutex);
    if(!s->active || !s->valid || s->require_identity || s->observed_node || s->delete_pending || s->waiting_token || s->preedit_count || preedit_transition_pending(s) || s->cursor!=s->selection || s->next_token==G_MAXUINT64){g_mutex_unlock(&s->mutex);return FALSE;}
    guint32 units=0;gsize begin=G_MAXSIZE,finish=G_MAXSIZE;
    for(gsize i=0;i<=s->count;i++){
        if(units==start)begin=i;
        if(units==end)finish=i;
        if(i<s->count)units+=s->text[i]>0xffff?2u:1u;
    }
    if(begin==G_MAXSIZE || finish==G_MAXSIZE || finish!=s->cursor || begin>=finish){g_mutex_unlock(&s->mutex);return FALSE;}
    gsize region_count=finish-begin;BB10IMEOwnedText* copy=calloc(1,sizeof(*copy));uint32_t* chars=calloc(region_count+1,sizeof(*chars));
    gunichar* prior=g_try_new(gunichar,s->count);
    if(!copy || !chars || !prior){free(copy);free(chars);g_free(prior);g_mutex_unlock(&s->mutex);return FALSE;}
    memcpy(chars,s->text+begin,region_count*sizeof(*chars));memcpy(prior,s->text,s->count*sizeof(*prior));copy->text=chars;copy->length=(uint32_t)region_count;
    s->prior=prior;s->prior_count=s->count;s->prior_cursor=s->cursor;s->prior_selection=s->selection;
    memmove(s->text+begin,s->text+finish,(s->count-finish)*sizeof(*s->text));
    s->count-=region_count;memset(s->text+s->count,0,region_count*sizeof(*s->text));s->cursor=s->selection=begin;
    s->delete_pending=TRUE;s->pending_token=++s->next_token;*token=s->pending_token;*out=copy;g_mutex_unlock(&s->mutex);return TRUE;
}
gboolean bb10_ime_editor_snapshot_finish_delete(BB10IMEEditorSnapshot* s,guint64 token,gboolean accepted)
{
    if(!s || !token || (accepted!=FALSE && accepted!=TRUE))return FALSE;
    g_mutex_lock(&s->mutex);if(!s->delete_pending || s->pending_token!=token){g_mutex_unlock(&s->mutex);return FALSE;}
    if(!accepted && s->mutation_sent){invalidate_locked(s);}
    else if(!accepted){settle_wait(s,BB10_IME_WAIT_FAILED);wipe(s->text,s->count);s->text=s->prior;s->count=s->prior_count;s->cursor=s->prior_cursor;s->selection=s->prior_selection;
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
gboolean bb10_ime_editor_snapshot_begin_wait(BB10IMEEditorSnapshot* s,guint64 token)
{
    if(!s || !token || bb10_ime_editor_snapshot_is_owner_thread(s))return FALSE;
    g_mutex_lock(&s->mutex);gboolean ok=s->active && s->valid && s->delete_pending && s->pending_token==token && !s->waiting_token;
    if(ok){s->waiting_token=token;s->completed_token=0;s->completion=BB10_IME_WAIT_FAILED;}
    g_mutex_unlock(&s->mutex);return ok;
}
BB10IMEWaitResult bb10_ime_editor_snapshot_wait_delete(BB10IMEEditorSnapshot* s,guint64 token,gint64 deadline)
{
    if(!s || !token || bb10_ime_editor_snapshot_is_owner_thread(s))return BB10_IME_WAIT_FAILED;
    g_mutex_lock(&s->mutex);
    if(s->waiting_token!=token){g_mutex_unlock(&s->mutex);return BB10_IME_WAIT_FAILED;}
    while(s->completed_token!=token && s->active){if(!g_cond_wait_until(&s->changed,&s->mutex,deadline))break;}
    BB10IMEWaitResult result=s->completed_token==token?s->completion:(s->mutation_sent?BB10_IME_WAIT_UNKNOWN:BB10_IME_WAIT_TIMEOUT);
    if(result==BB10_IME_WAIT_TIMEOUT || (result==BB10_IME_WAIT_UNKNOWN && s->active))invalidate_locked(s);
    s->waiting_token=0;s->completed_token=0;g_mutex_unlock(&s->mutex);return result;
}
gboolean bb10_ime_editor_snapshot_cursor(BB10IMEEditorSnapshot* s,BB10IMEIndexUnit unit,guint32* out)
{
    if(!s || !out || !valid_unit(unit))return FALSE;
    g_mutex_lock(&s->mutex);
    if(!s->valid || s->causal_pending){g_mutex_unlock(&s->mutex);return FALSE;}
    guint32 result=0;for(gsize i=0;i<s->cursor;i++)result+=width(s->text[i],unit);for(gsize i=0;i<s->preedit_count;i++)result+=width(s->preedit[i],unit);
    *out=result;g_mutex_unlock(&s->mutex);return TRUE;
}
gboolean bb10_ime_editor_snapshot_text(BB10IMEEditorSnapshot* s,BB10IMEIndexUnit unit,guint32 units,gboolean before,BB10IMEOwnedText** out)
{
    if(out)*out=NULL;
    if(!s || !out || !valid_unit(unit) || units>MAX_QUERY_UNITS || (before!=FALSE && before!=TRUE))return FALSE;
    g_mutex_lock(&s->mutex);if(!s->valid || s->causal_pending){g_mutex_unlock(&s->mutex);return FALSE;}
    gsize start=s->cursor,end=s->cursor,preedit_start=s->preedit_count;guint32 used=0;
    if(before){while(preedit_start){guint32 next=width(s->preedit[preedit_start-1],unit);if(next>units-used)break;used+=next;--preedit_start;}}
    while((!before || !preedit_start) && (before ? start>0 : end<s->count)){gsize index=before?start-1:end;guint32 next=width(s->text[index],unit);if(next>units-used)break;used+=next;if(before)--start;else ++end;}
    gsize base_count=end-start,extra=before?s->preedit_count-preedit_start:0,count=base_count+extra;BB10IMEOwnedText* result=calloc(1,sizeof(*result));uint32_t* buffer=calloc(count+1,sizeof(*buffer));
    if(!result || !buffer){free(result);free(buffer);g_mutex_unlock(&s->mutex);return FALSE;}
    for(gsize i=0;i<base_count;i++)buffer[i]=s->text[start+i];
    for(gsize i=0;i<extra;i++)buffer[base_count+i]=s->preedit[preedit_start+i];
    result->text=buffer;result->length=(uint32_t)count;
    *out=result;g_mutex_unlock(&s->mutex);return TRUE;
}
void bb10_ime_owned_text_free(BB10IMEOwnedText* text)
{if(text){if(text->text){volatile uint32_t* p=text->text;for(guint32 i=0;i<text->length;i++)p[i]=0;}free(text->text);free(text->spans);free(text);}}
