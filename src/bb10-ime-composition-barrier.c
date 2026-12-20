#include "bb10-ime-composition-barrier.h"
#include <string.h>

gboolean bb10_composition_barrier_init(BB10CompositionBarrier* b,guint64 lifetime)
{
    if(!b || !lifetime)return FALSE;
    memset(b,0,sizeof(*b));b->lifetime=lifetime;return TRUE;
}
void bb10_composition_barrier_retire(BB10CompositionBarrier* b)
{if(b){memset(b->pending,0,sizeof(b->pending));memset(b->cancelled_history,0,sizeof(b->cancelled_history));b->count=b->cancelled_count=0;b->retired=TRUE;}}
guint64 bb10_composition_barrier_issue(BB10CompositionBarrier* b,guint64 lifetime)
{
    if(!b || b->retired || b->verification_required || !lifetime || b->lifetime!=lifetime)return 0;
    if(b->next_revision==G_MAXUINT64){bb10_composition_barrier_retire(b);return 0;}
    guint64 revision=b->next_revision+1;
    return bb10_composition_barrier_issue_revision(b,lifetime,revision)?revision:0;
}
gboolean bb10_composition_barrier_issue_revision(BB10CompositionBarrier* b,guint64 lifetime,guint64 revision)
{
    if(!b || b->retired || b->verification_required || !lifetime || b->lifetime!=lifetime || !revision || revision<=b->next_revision)return FALSE;
    if(b->count==BB10_COMPOSITION_MAX_PENDING){bb10_composition_barrier_retire(b);return FALSE;}
    b->next_revision=revision;
    b->pending[b->count++]=(BB10CompositionItem){.revision=revision};return TRUE;
}
static guint item_index(BB10CompositionBarrier* b,guint64 revision)
{guint i=0;while(i<b->count && b->pending[i].revision!=revision)i++;return i;}
gboolean bb10_composition_barrier_mark_sent(BB10CompositionBarrier* b,guint64 lifetime,guint64 revision)
{
    if(!b || b->retired || !lifetime || b->lifetime!=lifetime || !revision)return FALSE;
    guint i=item_index(b,revision);if(i==b->count || b->pending[i].sent || b->pending[i].replied)return FALSE;
    for(guint j=0;j<i;j++)if(!b->pending[j].sent && !b->pending[j].cancelled)return FALSE;
    b->pending[i].sent=TRUE;return TRUE;
}
static BB10CompositionDecision settle(BB10CompositionBarrier* b)
{
    gboolean cancelled=FALSE;guint64 latest_serial=b->confirmed_serial;
    for(guint i=0;i<b->count;i++){
        if(!b->pending[i].replied)return BB10_COMPOSITION_DEFER;
        cancelled|=b->pending[i].cancelled;
        if(!b->pending[i].cancelled)latest_serial=b->pending[i].serial;
    }
    b->confirmed_revision=b->pending[b->count-1].revision;b->confirmed_serial=latest_serial;
    memset(b->pending,0,sizeof(b->pending));b->count=0;
    if(cancelled || b->deferred_serial>b->confirmed_serial){b->verification_required=TRUE;return BB10_COMPOSITION_VERIFY;}
    b->deferred_serial=0;return BB10_COMPOSITION_CURRENT;
}
BB10CompositionDecision bb10_composition_barrier_cancel_unsent(BB10CompositionBarrier* b,guint64 lifetime,guint64 revision)
{
    if(!b || b->retired || !lifetime || b->lifetime!=lifetime || !revision)return BB10_COMPOSITION_INVALID;
    if(revision<=b->confirmed_revision)return BB10_COMPOSITION_STALE;
    guint i=item_index(b,revision);if(i==b->count)return BB10_COMPOSITION_INVALID;
    BB10CompositionItem* item=&b->pending[i];
    if(item->cancelled)return BB10_COMPOSITION_STALE;
    if(item->sent || item->replied){bb10_composition_barrier_retire(b);return BB10_COMPOSITION_INVALID;}
    if(b->cancelled_count==BB10_COMPOSITION_MAX_CANCELLED){bb10_composition_barrier_retire(b);return BB10_COMPOSITION_INVALID;}
    b->cancelled_history[b->cancelled_count++]=revision;
    item->cancelled=TRUE;item->replied=TRUE;return settle(b);
}
BB10CompositionDecision bb10_composition_barrier_reply(BB10CompositionBarrier* b,guint64 lifetime,guint64 revision,guint64 serial,gboolean verified)
{
    if(!b || b->retired || !lifetime || lifetime!=b->lifetime || !revision)return BB10_COMPOSITION_INVALID;
    for(guint i=0;i<b->cancelled_count;i++)if(b->cancelled_history[i]==revision){bb10_composition_barrier_retire(b);return BB10_COMPOSITION_INVALID;}
    if(revision<=b->confirmed_revision)return BB10_COMPOSITION_STALE;
    guint index=item_index(b,revision);
    if(index==b->count)return BB10_COMPOSITION_INVALID;
    BB10CompositionItem* item=&b->pending[index];
    if(item->cancelled){bb10_composition_barrier_retire(b);return BB10_COMPOSITION_INVALID;}
    if(item->replied){
        if(verified && serial==item->serial)return BB10_COMPOSITION_STALE;
        bb10_composition_barrier_retire(b);return BB10_COMPOSITION_INVALID;
    }
    if(!item->sent || !verified || !serial || serial==G_MAXUINT64 || serial<=b->confirmed_serial){bb10_composition_barrier_retire(b);return BB10_COMPOSITION_INVALID;}
    for(guint i=0;i<b->count;i++)if(b->pending[i].replied && !b->pending[i].cancelled &&
        ((i<index && b->pending[i].serial>=serial) || (i>index && b->pending[i].serial<=serial))){
        bb10_composition_barrier_retire(b);return BB10_COMPOSITION_INVALID;
    }
    item->serial=serial;item->replied=TRUE;return settle(b);
}
BB10CompositionDecision bb10_composition_barrier_publication(BB10CompositionBarrier* b,guint64 lifetime,guint64 serial)
{
    if(!b || b->retired || !lifetime || b->lifetime!=lifetime || !serial || serial==G_MAXUINT64)return BB10_COMPOSITION_INVALID;
    if(serial<=b->confirmed_serial)return BB10_COMPOSITION_STALE;
    /* Remember even a deferred newer publication: it may reflect a later
       script edit that occurred after the last operation acknowledgement. */
    if(serial>b->deferred_serial)b->deferred_serial=serial;
    if(b->count)return BB10_COMPOSITION_DEFER;
    b->verification_required=TRUE;return BB10_COMPOSITION_VERIFY;
}
BB10CompositionDecision bb10_composition_barrier_verify_publication(BB10CompositionBarrier* b,guint64 lifetime,guint64 serial,gboolean verified)
{
    if(!b || b->retired || !lifetime || lifetime!=b->lifetime || b->count || !b->verification_required || !serial || serial==G_MAXUINT64)return BB10_COMPOSITION_INVALID;
    if(serial<b->deferred_serial || serial<=b->confirmed_serial)return BB10_COMPOSITION_STALE;
    if(!verified){bb10_composition_barrier_retire(b);return BB10_COMPOSITION_INVALID;}
    b->confirmed_serial=serial;b->deferred_serial=0;b->verification_required=FALSE;return BB10_COMPOSITION_CURRENT;
}
