#include "bb10-ime-session-registry.h"
#include <string.h>

/* Never-reused tombstones prevent a late callback from reaching a different
 * focus session if the native service recycles an ID. */
typedef struct {
    guint64 key;guint32 pid,component;BB10IMEDispatch* queue;guint64 epoch;BB10IMEEditorSnapshot* editor;
#if defined(BB10_RESEARCH_SESSION_CLAIM)
    guint64 claim_session;
#endif
} Route;
static GMutex routes_mutex;
/* Entries live for the process lifetime. GLib allocation failure is fatal;
 * this removes the fixed session limit, not the need to bound lifetime memory. */
static GHashTable* routes;
static guint64 route_key(guint32 pid,guint32 component)
{ return ((guint64)pid<<32)|component; }
/* routes_mutex must be held for all access. */
static Route* find_route(guint32 pid,guint32 component)
{
    guint64 key=route_key(pid,component);
    return routes?g_hash_table_lookup(routes,&key):NULL;
}
#if defined(BB10_RESEARCH_SESSION_CLAIM)
/* Static zero initialization is equivalent to the model's one-time init. */
static BB10ClaimDomain claim_domain;
/* Only call with routes_mutex held. The registry never reuses a route ID. */
static Route* claim_route(guint32 pid,guint32 component,guint64 epoch)
{
    if(!pid || !epoch)return NULL;
    Route* route=find_route(pid,component);
    return route && route->epoch==epoch?route:NULL;
}
#endif

gboolean bb10_ime_session_register(guint32 pid,guint32 component,BB10IMEDispatch* queue,guint64 epoch)
{
    if(!pid || !queue || !epoch)return FALSE;
    g_mutex_lock(&routes_mutex);
    if(find_route(pid,component)){g_mutex_unlock(&routes_mutex);return FALSE;}
    Route* route=g_try_new0(Route,1);
    if(!route){g_mutex_unlock(&routes_mutex);return FALSE;}
    if(!routes)routes=g_hash_table_new(g_int64_hash,g_int64_equal);
    route->key=route_key(pid,component);route->pid=pid;route->component=component;
    route->queue=bb10_ime_dispatch_ref(queue);route->epoch=epoch;
    g_hash_table_insert(routes,&route->key,route);
    g_mutex_unlock(&routes_mutex);return TRUE;
}
gboolean bb10_ime_session_retire(guint32 pid,guint32 component)
{
    BB10IMEDispatch* queue=NULL;BB10IMEEditorSnapshot* editor=NULL;gboolean unknown=FALSE;g_mutex_lock(&routes_mutex);
    Route* route=find_route(pid,component);
    if(route){
#if defined(BB10_RESEARCH_SESSION_CLAIM)
        if(route->claim_session){
            bb10_claim_retire(&claim_domain,route->claim_session);
            for(guint j=0;j<BB10_CLAIM_MAX_ITEMS;j++)
                if(claim_domain.items[j].session==route->claim_session && claim_domain.items[j].state==BB10_CLAIM_UNKNOWN){unknown=TRUE;break;}
        }
#endif
        queue=route->queue;route->queue=NULL;editor=route->editor;route->editor=NULL;
    }
    g_mutex_unlock(&routes_mutex);
    if(!queue)return FALSE;
    if(editor){
        if(unknown){
            bb10_ime_editor_snapshot_invalidate_unknown(editor);
            if(g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("IMF_CLAIM_UNKNOWN_SNAPSHOT invalidated=1\n");
        }else bb10_ime_editor_snapshot_invalidate(editor);
        bb10_ime_editor_snapshot_unref(editor);
    }
    bb10_ime_dispatch_unref(queue);return TRUE;
}
gboolean bb10_ime_session_is_current(guint32 pid,guint32 component,guint64 epoch)
{
    if(!pid || !epoch)return FALSE;
    gboolean current=FALSE;g_mutex_lock(&routes_mutex);
    Route* route=find_route(pid,component);
    if(route)current=route->queue && route->editor && route->epoch==epoch;
    g_mutex_unlock(&routes_mutex);return current;
}
gboolean bb10_ime_session_attach_editor(guint32 pid,guint32 component,BB10IMEEditorSnapshot* editor)
{
    if(!editor)return FALSE;
    gboolean attached=FALSE;g_mutex_lock(&routes_mutex);
    Route* route=find_route(pid,component);
    if(route && route->queue && !route->editor){route->editor=bb10_ime_editor_snapshot_ref(editor);attached=TRUE;}
    g_mutex_unlock(&routes_mutex);return attached;
}
BB10IMEEditorSnapshot* bb10_ime_session_ref_editor(guint32 pid,guint32 component)
{
    BB10IMEEditorSnapshot* editor=NULL;g_mutex_lock(&routes_mutex);
    Route* route=find_route(pid,component);
    if(route && route->queue && route->editor)editor=bb10_ime_editor_snapshot_ref(route->editor);
    g_mutex_unlock(&routes_mutex);return editor;
}
BB10IMEEditorSnapshot* bb10_ime_session_ref_editor_current(guint32 pid,guint32 component,guint64 epoch)
{
    if(!pid || !epoch)return NULL;
    BB10IMEEditorSnapshot* editor=NULL;g_mutex_lock(&routes_mutex);
    Route* route=find_route(pid,component);
    if(route && route->queue && route->editor && route->epoch==epoch)editor=bb10_ime_editor_snapshot_ref(route->editor);
    g_mutex_unlock(&routes_mutex);return editor;
}
static BB10IMEDispatch* ref_route(guint32 pid,guint32 component,guint64* epoch)
{
    BB10IMEDispatch* queue=NULL;*epoch=0;g_mutex_lock(&routes_mutex);
    Route* route=find_route(pid,component);
    if(route && route->queue){queue=bb10_ime_dispatch_ref(route->queue);*epoch=route->epoch;}
    g_mutex_unlock(&routes_mutex);return queue;
}
gboolean bb10_ime_session_post(guint32 pid,guint32 component,BB10IMEMessage kind,const guint32* text,gsize count,guint cursor)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post(queue,epoch,kind,text,count,cursor);
    bb10_ime_dispatch_unref(queue);return accepted;
}
gboolean bb10_ime_session_post_rich(guint32 pid,guint32 component,BB10IMEMessage kind,const guint32* text,gsize count,const BB10IMESpan* spans,gsize span_count,gint32 relative_cursor)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post_rich(queue,epoch,kind,text,count,spans,span_count,relative_cursor);
    bb10_ime_dispatch_unref(queue);return accepted;
}
gboolean bb10_ime_session_post_combined(guint32 pid,guint32 component,BB10IMEMessage kind,const guint32* text,gsize count,guint cursor,const BB10IMESpan* spans,gsize span_count,gint32 relative_cursor)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post_combined(queue,epoch,kind,text,count,cursor,spans,span_count,relative_cursor);
    bb10_ime_dispatch_unref(queue);return accepted;
}
typedef struct {BB10IMEEditorSnapshot* editor;guint32 pid,component;guint64 epoch;} PreparedPreedit;
static gboolean prepare_preedit_snapshot(BB10IMEMessage kind,BB10IMERichText* rich,guint64 revision,gpointer data)
{
    PreparedPreedit* prepared=data;BB10IMEEditorSnapshot* editor=prepared->editor;
    if(g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_IME_OPERATION_IDENTITY")){
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
        if(g_getenv("BB10_RESEARCH_IME_PREEDIT_BARRIER")){
            gboolean ok=FALSE;
            if(prepared->pid && prepared->epoch){
                if(kind==BB10_IME_PREEDIT)ok=bb10_ime_editor_snapshot_set_preedit_bound(editor,rich->text,rich->length,revision,prepared->pid,prepared->component,prepared->epoch,&rich->operation_identity);
                else if(kind==BB10_IME_COMMIT)ok=bb10_ime_editor_snapshot_set_commit_bound(editor,rich->text,rich->length,revision,prepared->pid,prepared->component,prepared->epoch,&rich->operation_identity);
            }
            if(!ok)return FALSE;
            return TRUE;
        }
#endif
        if(!prepared->pid || !prepared->epoch || !bb10_ime_editor_snapshot_set_preedit_identified(editor,kind==BB10_IME_PREEDIT?rich->text:NULL,kind==BB10_IME_PREEDIT?rich->length:0,revision,&rich->operation_identity))return FALSE;
        rich->operation_identity.native_pid=prepared->pid;rich->operation_identity.native_component=prepared->component;rich->operation_identity.dispatch_epoch=prepared->epoch;return TRUE;
    }
    return bb10_ime_editor_snapshot_set_preedit_revision(editor,kind==BB10_IME_PREEDIT?rich->text:NULL,kind==BB10_IME_PREEDIT?rich->length:0,revision);
}
gboolean bb10_ime_session_post_combined_snapshot(guint32 pid,guint32 component,BB10IMEMessage kind,const guint32* text,gsize count,guint cursor,const BB10IMESpan* spans,gsize span_count,gint32 relative_cursor)
{
    BB10IMEDispatch* queue=NULL;BB10IMEEditorSnapshot* editor=NULL;guint64 epoch=0;
    g_mutex_lock(&routes_mutex);
    Route* route=find_route(pid,component);
    if(route && route->queue && route->editor){queue=bb10_ime_dispatch_ref(route->queue);editor=bb10_ime_editor_snapshot_ref(route->editor);epoch=route->epoch;}
    g_mutex_unlock(&routes_mutex);
    if(!queue)return FALSE;
    /* Lock order is queue -> snapshot. Snapshot code must not reenter queue. */
    PreparedPreedit prepared={editor,pid,component,epoch};
    gboolean accepted=bb10_ime_dispatch_post_combined_prepared(queue,epoch,kind,text,count,cursor,spans,span_count,relative_cursor,prepare_preedit_snapshot,&prepared);
    bb10_ime_editor_snapshot_unref(editor);bb10_ime_dispatch_unref(queue);return accepted;
}
gboolean bb10_ime_session_post_key(guint32 pid,guint32 component,const BB10IMEKey* key)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post_key(queue,epoch,key);
    bb10_ime_dispatch_unref(queue);return accepted;
}
gboolean bb10_ime_session_post_delete(guint32 pid,guint32 component,guint before,guint after)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post_delete(queue,epoch,before,after);bb10_ime_dispatch_unref(queue);return accepted;
}
gboolean bb10_ime_session_post_region(guint32 pid,guint32 component,const guint32* text,gsize count)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post_region(queue,epoch,text,count);bb10_ime_dispatch_unref(queue);return accepted;
}
gboolean bb10_ime_session_post_delete_tagged(guint32 pid,guint32 component,guint before,guint after,guint64 operation)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post_delete_tagged(queue,epoch,before,after,operation);bb10_ime_dispatch_unref(queue);return accepted;
}
gboolean bb10_ime_session_post_region_tagged(guint32 pid,guint32 component,const guint32* text,gsize count,guint64 operation)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post_region_tagged(queue,epoch,text,count,operation);bb10_ime_dispatch_unref(queue);return accepted;
}
gboolean bb10_ime_session_post_unicode_region_tagged(guint32 pid,guint32 component,const guint32* text,gsize count,guint64 operation)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post_unicode_region_tagged(queue,epoch,text,count,operation);bb10_ime_dispatch_unref(queue);return accepted;
}
gboolean bb10_ime_session_cancel_queued(guint32 pid,guint32 component,guint64 operation)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean cancelled=bb10_ime_dispatch_cancel_queued(queue,epoch,operation);bb10_ime_dispatch_unref(queue);return cancelled;
}

#if defined(BB10_RESEARCH_SESSION_CLAIM)
BB10ClaimResult bb10_ime_session_claim_enable(guint32 pid,guint32 component,guint64 epoch)
{
    BB10ClaimResult result=BB10_CLAIM_INVALID;g_mutex_lock(&routes_mutex);
    Route* r=claim_route(pid,component,epoch);
    if(r && !r->queue)result=BB10_CLAIM_RETIRED;
    else if(r && r->claim_session)result=BB10_CLAIM_DUPLICATE;
    else if(r && r->editor)result=bb10_claim_open(&claim_domain,&r->claim_session);
    g_mutex_unlock(&routes_mutex);return result;
}
BB10ClaimResult bb10_ime_session_claim_track(guint32 pid,guint32 component,guint64 epoch,guint64 ticket)
{
    BB10ClaimResult result=BB10_CLAIM_INVALID;g_mutex_lock(&routes_mutex);
    Route* r=claim_route(pid,component,epoch);
    if(r && !r->queue)result=BB10_CLAIM_RETIRED;
    else if(r && r->claim_session)result=bb10_claim_enqueue_ticket(&claim_domain,r->claim_session,ticket);
    g_mutex_unlock(&routes_mutex);return result;
}
BB10ClaimResult bb10_ime_session_claim_track_revision(guint32 pid,guint32 component,guint64 epoch,guint64 revision,guint64 ticket)
{
    BB10ClaimResult result=BB10_CLAIM_INVALID;g_mutex_lock(&routes_mutex);
    Route* r=claim_route(pid,component,epoch);
    if(r && !r->queue)result=BB10_CLAIM_RETIRED;
    else if(r && r->claim_session)result=bb10_claim_enqueue_revision_ticket(&claim_domain,r->claim_session,revision,ticket);
    g_mutex_unlock(&routes_mutex);return result;
}
/* Calls below intentionally keep the route lock until the model transition
 * finishes. The model is nonblocking and does not call back into this module. */
#define CLAIM_ITEM_WRAPPER(name, operation) \
BB10ClaimResult name(guint32 pid,guint32 component,guint64 epoch,guint64 ticket) \
{ \
    BB10ClaimResult result=BB10_CLAIM_INVALID;g_mutex_lock(&routes_mutex); \
    Route* r=claim_route(pid,component,epoch); \
    if(r && !r->claim_session)result=r->queue?BB10_CLAIM_INVALID:BB10_CLAIM_STALE; \
    else if(r)result=operation(&claim_domain,r->claim_session,ticket); \
    g_mutex_unlock(&routes_mutex);return result; \
}
CLAIM_ITEM_WRAPPER(bb10_ime_session_claim_acquire,bb10_claim_acquire)
CLAIM_ITEM_WRAPPER(bb10_ime_session_claim_cancel,bb10_claim_cancel)
CLAIM_ITEM_WRAPPER(bb10_ime_session_claim_verify,bb10_claim_verify)
CLAIM_ITEM_WRAPPER(bb10_ime_session_claim_forget_verified,bb10_claim_forget_verified)
CLAIM_ITEM_WRAPPER(bb10_ime_session_claim_reply,bb10_claim_reply)
CLAIM_ITEM_WRAPPER(bb10_ime_session_claim_transport_lost,bb10_claim_transport_lost)
#undef CLAIM_ITEM_WRAPPER
gboolean bb10_ime_session_claim_was_forgotten_verified(guint32 pid,guint32 component,guint64 epoch,guint64 ticket)
{
    gboolean result=FALSE;g_mutex_lock(&routes_mutex);
    Route* r=claim_route(pid,component,epoch);
    if(r && r->claim_session)result=bb10_claim_was_forgotten_verified(&claim_domain,r->claim_session,ticket);
    g_mutex_unlock(&routes_mutex);return result;
}
BB10ClaimResult bb10_ime_session_claim_snapshot(guint32 pid,guint32 component,guint64 epoch,guint64 ticket,BB10ClaimItem* out)
{
    BB10ClaimResult result=BB10_CLAIM_INVALID;g_mutex_lock(&routes_mutex);
    Route* r=claim_route(pid,component,epoch);
    if(r && !r->claim_session)result=r->queue?BB10_CLAIM_INVALID:BB10_CLAIM_STALE;
    else if(r)result=bb10_claim_snapshot(&claim_domain,r->claim_session,ticket,out);
    g_mutex_unlock(&routes_mutex);return result;
}
guint64 bb10_ime_session_claim_revision(guint32 pid,guint32 component,guint64 epoch,guint64 ticket)
{
    BB10ClaimItem item;
    return bb10_ime_session_claim_snapshot(pid,component,epoch,ticket,&item)==BB10_CLAIM_OK?item.producer_revision:0;
}
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
BB10ClaimResult bb10_ime_session_claim_finish_proof(guint32 pid,guint32 component,guint64 epoch,guint64 ticket,BB10IMEPreeditProofResult proof)
{
    BB10ClaimResult result=BB10_CLAIM_INVALID;g_mutex_lock(&routes_mutex);
    Route* r=claim_route(pid,component,epoch);
    if(r && r->claim_session){
        if(proof==BB10_PREEDIT_PROOF_PENDING || proof==BB10_PREEDIT_PROOF_CURRENT){
            result=bb10_claim_verify(&claim_domain,r->claim_session,ticket);
            if(result==BB10_CLAIM_OK)result=bb10_claim_forget_verified(&claim_domain,r->claim_session,ticket);
        }else result=bb10_claim_transport_lost(&claim_domain,r->claim_session,ticket);
    }
    g_mutex_unlock(&routes_mutex);return result;
}
gboolean bb10_ime_session_preedit_sent(guint32 pid,guint32 component,guint64 epoch,guint64 revision,guint64 ticket)
{
    BB10ClaimItem item;
    if(bb10_ime_session_claim_snapshot(pid,component,epoch,ticket,&item)!=BB10_CLAIM_OK || item.state!=BB10_CLAIM_CLAIMED || item.producer_revision!=revision)return FALSE;
    BB10IMEEditorSnapshot* editor=bb10_ime_session_ref_editor_current(pid,component,epoch);if(!editor)return FALSE;
    gboolean result=bb10_ime_editor_snapshot_preedit_sent(editor,revision);bb10_ime_editor_snapshot_unref(editor);return result;
}
BB10IMEPreeditProofResult bb10_ime_session_preedit_reply(guint32 pid,guint32 component,guint64 epoch,guint64 revision,guint64 ticket,const BB10IMEOperationIdentity* identity,guint64 serial,const char* surrounding,gsize bytes,guint64 cursor,guint64 selection,const char* composition,gsize composition_bytes)
{
    BB10ClaimItem item;
    if(bb10_ime_session_claim_snapshot(pid,component,epoch,ticket,&item)!=BB10_CLAIM_OK || item.state!=BB10_CLAIM_REPLY_UNVERIFIED || item.producer_revision!=revision)return BB10_PREEDIT_PROOF_REJECTED;
    BB10IMEEditorSnapshot* editor=bb10_ime_session_ref_editor_current(pid,component,epoch);if(!editor)return BB10_PREEDIT_PROOF_REJECTED;
    BB10IMEPreeditProofResult result=bb10_ime_editor_snapshot_preedit_reply(editor,revision,identity,serial,surrounding,bytes,cursor,selection,composition,composition_bytes);
    bb10_ime_editor_snapshot_unref(editor);return result;
}
BB10IMEPreeditProofResult bb10_ime_session_preedit_reply_fields(guint32 pid,guint32 component,guint64 epoch,guint64 revision,guint64 ticket,guint64 node,guint64 focus_epoch,guint64 process,const char* document,guint64 serial,const char* surrounding,gsize bytes,guint64 cursor,guint64 selection,const char* composition,gsize composition_bytes)
{
    if(!document || strlen(document)!=36)return BB10_PREEDIT_PROOF_REJECTED;
    BB10IMEOperationIdentity identity={0};identity.node=node;identity.focus_epoch=focus_epoch;identity.process=process;
    identity.native_pid=pid;identity.native_component=component;identity.dispatch_epoch=epoch;memcpy(identity.document,document,37);
    return bb10_ime_session_preedit_reply(pid,component,epoch,revision,ticket,&identity,serial,surrounding,bytes,cursor,selection,composition,composition_bytes);
}
#endif
BB10ClaimResult bb10_ime_session_claim_release(guint32 pid,guint32 component,guint64 epoch)
{
    BB10ClaimResult result=BB10_CLAIM_INVALID;g_mutex_lock(&routes_mutex);
    Route* r=claim_route(pid,component,epoch);
    if(r && !r->queue && !r->claim_session)result=BB10_CLAIM_STALE;
    else if(r && !r->queue && r->claim_session){
        result=bb10_claim_release(&claim_domain,r->claim_session);
        if(result==BB10_CLAIM_OK)r->claim_session=0;
    }
    g_mutex_unlock(&routes_mutex);return result;
}
#endif
