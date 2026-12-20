#include "bb10-ime-session-claim.h"
#include <string.h>

void bb10_claim_init(BB10ClaimDomain* domain)
{ if (domain) memset(domain, 0, sizeof(*domain)); }

static BB10ClaimSession* find_session(BB10ClaimDomain* d, guint64 id)
{
    if (!d || !id) return NULL;
    for (guint i = 0; i < BB10_CLAIM_MAX_SESSIONS; ++i)
        if (d->sessions[i].id == id) return &d->sessions[i];
    return NULL;
}
static BB10ClaimItem* find_item(BB10ClaimDomain* d, guint64 ticket)
{
    if (!d || !ticket) return NULL;
    for (guint i = 0; i < BB10_CLAIM_MAX_ITEMS; ++i)
        if (d->items[i].ticket == ticket) return &d->items[i];
    return NULL;
}
static BB10ClaimResult missing_session(const BB10ClaimDomain* d, guint64 id)
{ return d && id && id <= d->next_session ? BB10_CLAIM_STALE : BB10_CLAIM_INVALID; }
static BB10ClaimResult lookup(BB10ClaimDomain* d, guint64 sid, guint64 ticket,
    BB10ClaimSession** s, BB10ClaimItem** item)
{
    *s = find_session(d, sid);
    if (!*s) return missing_session(d, sid);
    *item = find_item(d, ticket);
    if (!*item) return ticket && ticket <= d->next_ticket ? BB10_CLAIM_STALE : BB10_CLAIM_INVALID;
    return (*item)->session == sid ? BB10_CLAIM_OK : BB10_CLAIM_INVALID;
}
static void retire_owned(BB10ClaimDomain* d, BB10ClaimSession* s)
{
    s->retired = TRUE;
    for (guint i = 0; i < BB10_CLAIM_MAX_ITEMS; ++i) {
        BB10ClaimItem* item = &d->items[i];
        if (item->session != s->id) continue;
        if (item->state == BB10_CLAIM_QUEUED)
            item->state = BB10_CLAIM_CANCELLED_UNSENT;
        else if (item->state == BB10_CLAIM_CLAIMED || item->state == BB10_CLAIM_REPLY_UNVERIFIED)
            item->state = BB10_CLAIM_UNKNOWN;
    }
}
BB10ClaimResult bb10_claim_open(BB10ClaimDomain* d, guint64* session)
{
    if (session) *session = 0;
    if (!d || !session) return BB10_CLAIM_INVALID;
    if (d->next_session == G_MAXUINT64) return BB10_CLAIM_CAPACITY;
    for (guint i = 0; i < BB10_CLAIM_MAX_SESSIONS; ++i)
        if (!d->sessions[i].id) {
            *session = ++d->next_session;
            d->sessions[i] = (BB10ClaimSession){ .id = *session };
            return BB10_CLAIM_OK;
        }
    return BB10_CLAIM_CAPACITY;
}
BB10ClaimResult bb10_claim_enqueue(BB10ClaimDomain* d, guint64 sid, guint64* ticket)
{
    if (ticket) *ticket = 0;
    if (!d || !ticket) return BB10_CLAIM_INVALID;
    if (d->next_ticket == G_MAXUINT64) return BB10_CLAIM_CAPACITY;
    guint64 candidate = d->next_ticket + 1;
    BB10ClaimResult result = bb10_claim_enqueue_ticket(d, sid, candidate);
    if (result == BB10_CLAIM_OK) *ticket = candidate;
    return result;
}
BB10ClaimResult bb10_claim_enqueue_ticket(BB10ClaimDomain* d, guint64 sid, guint64 ticket)
{
    BB10ClaimSession* s = find_session(d, sid);
    if (!s) return missing_session(d, sid);
    if (s->retired) return BB10_CLAIM_RETIRED;
    if (!ticket || ticket <= d->next_ticket) return BB10_CLAIM_INVALID;
    for (guint i = 0; i < BB10_CLAIM_MAX_ITEMS; ++i)
        if (!d->items[i].ticket) {
            d->next_ticket = ticket;
            d->items[i] = (BB10ClaimItem){ .ticket = ticket, .session = sid, .state = BB10_CLAIM_QUEUED };
            return BB10_CLAIM_OK;
        }
    return BB10_CLAIM_CAPACITY;
}
BB10ClaimResult bb10_claim_enqueue_revision_ticket(BB10ClaimDomain* d, guint64 sid, guint64 revision, guint64 ticket)
{
    BB10ClaimSession* s = find_session(d, sid);
    if (!s) return missing_session(d, sid);
    if (s->retired) return BB10_CLAIM_RETIRED;
    if (!revision || revision <= s->last_revision) return BB10_CLAIM_INVALID;
    BB10ClaimResult result = bb10_claim_enqueue_ticket(d, sid, ticket);
    if (result != BB10_CLAIM_OK) return result;
    BB10ClaimItem* item = find_item(d, ticket);
    g_assert(item);
    item->producer_revision = revision;
    s->last_revision = revision;
    return BB10_CLAIM_OK;
}
BB10ClaimResult bb10_claim_acquire(BB10ClaimDomain* d, guint64 sid, guint64 ticket)
{
    BB10ClaimSession* s; BB10ClaimItem* item;
    BB10ClaimResult result = lookup(d, sid, ticket, &s, &item);
    if (result != BB10_CLAIM_OK) return result;
    if (s->retired) return BB10_CLAIM_RETIRED;
    if (item->state != BB10_CLAIM_QUEUED) return BB10_CLAIM_INVALID;
    item->state = BB10_CLAIM_CLAIMED;
    return BB10_CLAIM_OK;
}
BB10ClaimResult bb10_claim_retire(BB10ClaimDomain* d, guint64 sid)
{
    BB10ClaimSession* s = find_session(d, sid);
    if (!s) return missing_session(d, sid);
    if (s->retired) return BB10_CLAIM_DUPLICATE;
    retire_owned(d, s); return BB10_CLAIM_OK;
}
BB10ClaimResult bb10_claim_cancel(BB10ClaimDomain* d, guint64 sid, guint64 ticket)
{
    BB10ClaimSession* s; BB10ClaimItem* item;
    BB10ClaimResult result = lookup(d, sid, ticket, &s, &item);
    if (result != BB10_CLAIM_OK) return result;
    if (item->state == BB10_CLAIM_CANCELLED_UNSENT) return BB10_CLAIM_DUPLICATE;
    if (item->state == BB10_CLAIM_QUEUED) {
        item->state = BB10_CLAIM_CANCELLED_UNSENT; return BB10_CLAIM_OK;
    }
    if (item->state == BB10_CLAIM_CLAIMED || item->state == BB10_CLAIM_REPLY_UNVERIFIED || item->state == BB10_CLAIM_UNKNOWN) {
        retire_owned(d, s); return BB10_CLAIM_MAY_HAVE_SENT;
    }
    return BB10_CLAIM_INVALID;
}
BB10ClaimResult bb10_claim_reply(BB10ClaimDomain* d, guint64 sid, guint64 ticket)
{
    BB10ClaimSession* s; BB10ClaimItem* item;
    BB10ClaimResult result = lookup(d, sid, ticket, &s, &item);
    if (result != BB10_CLAIM_OK) return result;
    if (item->reply_seen) return BB10_CLAIM_DUPLICATE;
    item->reply_seen = TRUE;
    if (item->state == BB10_CLAIM_QUEUED || item->state == BB10_CLAIM_CANCELLED_UNSENT) {
        retire_owned(d, s); item->state = BB10_CLAIM_UNKNOWN;
        return BB10_CLAIM_CONTRADICTION;
    }
    if (s->retired || item->state == BB10_CLAIM_UNKNOWN) {
        item->state = BB10_CLAIM_UNKNOWN; return BB10_CLAIM_LATE;
    }
    if (item->state != BB10_CLAIM_CLAIMED) return BB10_CLAIM_INVALID;
    item->state = BB10_CLAIM_REPLY_UNVERIFIED; return BB10_CLAIM_OK;
}
BB10ClaimResult bb10_claim_verify(BB10ClaimDomain* d, guint64 sid, guint64 ticket)
{
    BB10ClaimSession* s; BB10ClaimItem* item;
    BB10ClaimResult result = lookup(d, sid, ticket, &s, &item);
    if (result != BB10_CLAIM_OK) return result;
    if (item->state == BB10_CLAIM_VERIFIED) return BB10_CLAIM_DUPLICATE;
    if (s->retired || item->state == BB10_CLAIM_UNKNOWN) return BB10_CLAIM_LATE;
    if (item->state != BB10_CLAIM_REPLY_UNVERIFIED) return BB10_CLAIM_INVALID;
    item->state = BB10_CLAIM_VERIFIED; return BB10_CLAIM_OK;
}
BB10ClaimResult bb10_claim_forget_verified(BB10ClaimDomain* d, guint64 sid, guint64 ticket)
{
    BB10ClaimSession* s; BB10ClaimItem* item;
    BB10ClaimResult result = lookup(d, sid, ticket, &s, &item);
    if (result != BB10_CLAIM_OK) return result;
    if (item->state != BB10_CLAIM_VERIFIED || !item->reply_seen) return BB10_CLAIM_INVALID;
    s->forgotten[s->forgotten_next] = ticket;
    s->forgotten_next = (s->forgotten_next + 1) % BB10_CLAIM_MAX_FORGOTTEN;
    if (s->forgotten_count < BB10_CLAIM_MAX_FORGOTTEN) ++s->forgotten_count;
    memset(item, 0, sizeof(*item));
    return BB10_CLAIM_OK;
}
gboolean bb10_claim_was_forgotten_verified(const BB10ClaimDomain* d, guint64 sid, guint64 ticket)
{
    if (!d || !sid || !ticket) return FALSE;
    for (guint i = 0; i < BB10_CLAIM_MAX_SESSIONS; ++i) {
        const BB10ClaimSession* s = &d->sessions[i];
        if (s->id != sid) continue;
        for (guint j = 0; j < s->forgotten_count; ++j)
            if (s->forgotten[j] == ticket) return TRUE;
        return FALSE;
    }
    return FALSE;
}
BB10ClaimResult bb10_claim_transport_lost(BB10ClaimDomain* d, guint64 sid, guint64 ticket)
{
    BB10ClaimSession* s; BB10ClaimItem* item;
    BB10ClaimResult result = lookup(d, sid, ticket, &s, &item);
    if (result != BB10_CLAIM_OK) return result;
    if (item->state == BB10_CLAIM_QUEUED || item->state == BB10_CLAIM_CANCELLED_UNSENT) return BB10_CLAIM_INVALID;
    if (s->retired) return BB10_CLAIM_DUPLICATE;
    retire_owned(d, s); return BB10_CLAIM_MAY_HAVE_SENT;
}
BB10ClaimResult bb10_claim_snapshot(const BB10ClaimDomain* d, guint64 sid, guint64 ticket, BB10ClaimItem* out)
{
    if (!d || !out) return BB10_CLAIM_INVALID;
    for (guint i = 0; i < BB10_CLAIM_MAX_ITEMS; ++i)
        if (d->items[i].ticket == ticket && ticket) {
            if (d->items[i].session != sid) return BB10_CLAIM_INVALID;
            *out = d->items[i]; return BB10_CLAIM_OK;
        }
    return ticket && ticket <= d->next_ticket ? BB10_CLAIM_STALE : BB10_CLAIM_INVALID;
}
BB10ClaimResult bb10_claim_release(BB10ClaimDomain* d, guint64 sid)
{
    BB10ClaimSession* s = find_session(d, sid);
    if (!s) return missing_session(d, sid);
    if (!s->retired) return BB10_CLAIM_INVALID;
    for (guint i = 0; i < BB10_CLAIM_MAX_ITEMS; ++i)
        if (d->items[i].session == sid) memset(&d->items[i], 0, sizeof(d->items[i]));
    memset(s, 0, sizeof(*s)); return BB10_CLAIM_OK;
}
