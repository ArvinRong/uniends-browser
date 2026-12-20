#ifndef BB10_IME_SESSION_CLAIM_H
#define BB10_IME_SESSION_CLAIM_H

#include <glib.h>

/* Research-only lifecycle model, wired only into the opt-in QNX fixture.
 * ALL operations (including reads, initialization and destruction) MUST be
 * serialized by the very same caller-owned registry mutex that serializes
 * route retirement and claim. The implementation takes no lock and invokes
 * no external code. A GMainContext acquisition alone is not that guarantee.
 *
 * Initialize exactly once for a process incarnation, before exposing it to
 * other threads. Never reset/copy a live domain: IDs do not wrap or repeat
 * within that incarnation. Across process restarts the caller additionally
 * binds a distinct process incarnation to every identity and callback.
 * Claim is an ownership transition BEFORE attempting IPC; it does not prove
 * the operation was transmitted, received, executed, or edited the page. */
enum { BB10_CLAIM_MAX_SESSIONS = 16, BB10_CLAIM_MAX_ITEMS = 64, BB10_CLAIM_MAX_FORGOTTEN = 64 };

typedef enum {
    BB10_CLAIM_EMPTY, BB10_CLAIM_QUEUED, BB10_CLAIM_CLAIMED,
    BB10_CLAIM_CANCELLED_UNSENT, BB10_CLAIM_REPLY_UNVERIFIED,
    BB10_CLAIM_UNKNOWN, BB10_CLAIM_VERIFIED
} BB10ClaimState;

typedef enum {
    BB10_CLAIM_OK, BB10_CLAIM_INVALID, BB10_CLAIM_STALE,
    BB10_CLAIM_CAPACITY, BB10_CLAIM_RETIRED, BB10_CLAIM_DUPLICATE,
    BB10_CLAIM_LATE, BB10_CLAIM_CONTRADICTION, BB10_CLAIM_MAY_HAVE_SENT
} BB10ClaimResult;

typedef struct { guint64 id, last_revision; gboolean retired; guint forgotten_next, forgotten_count; guint64 forgotten[BB10_CLAIM_MAX_FORGOTTEN]; } BB10ClaimSession;
typedef struct {
    guint64 ticket, session, producer_revision;
    BB10ClaimState state;
    gboolean reply_seen;
} BB10ClaimItem;
typedef struct {
    guint64 next_session, next_ticket;
    BB10ClaimSession sessions[BB10_CLAIM_MAX_SESSIONS];
    BB10ClaimItem items[BB10_CLAIM_MAX_ITEMS];
} BB10ClaimDomain;

void bb10_claim_init(BB10ClaimDomain*);
BB10ClaimResult bb10_claim_open(BB10ClaimDomain*, guint64* session);
BB10ClaimResult bb10_claim_enqueue(BB10ClaimDomain*, guint64 session, guint64* ticket);
/* Supplied ticket must be nonzero and strictly greater than every ticket
 * previously accepted in this domain, including tickets from old sessions.
 * Capacity failure never consumes a ticket. Caller owns ticket generation. */
BB10ClaimResult bb10_claim_enqueue_ticket(BB10ClaimDomain*, guint64 session, guint64 ticket);
/* Record the actual producer revision and independent queue ticket together.
 * Revisions increase per session and may have gaps; failure consumes neither. */
BB10ClaimResult bb10_claim_enqueue_revision_ticket(BB10ClaimDomain*, guint64 session, guint64 revision, guint64 ticket);
BB10ClaimResult bb10_claim_acquire(BB10ClaimDomain*, guint64 session, guint64 ticket);
/* A queued operation can be removed as unsent. A claimed operation cannot:
 * this marks the whole session retired and returns MAY_HAVE_SENT. */
BB10ClaimResult bb10_claim_cancel(BB10ClaimDomain*, guint64 session, guint64 ticket);
BB10ClaimResult bb10_claim_retire(BB10ClaimDomain*, guint64 session);
/* A well-formed same-ticket callback is only a transport observation, not
 * validated post-state. Unexpected callbacks for unsent items retire the
 * session and report CONTRADICTION. A late callback never resolves UNKNOWN. */
BB10ClaimResult bb10_claim_reply(BB10ClaimDomain*, guint64 session, guint64 ticket);
/* Call only after the owner independently verifies the exact operation,
 * session, target identity and full post-state with the ordered barrier.
 * This model does not perform that verification. A later retirement leaves
 * verified outcomes intact; a retired/unknown item cannot be promoted. */
BB10ClaimResult bb10_claim_verify(BB10ClaimDomain*, guint64 session, guint64 ticket);
/* After consuming VERIFIED, reclaim its slot and remember the exact ticket in
 * a bounded tombstone ring. Older evicted tickets are no longer recognized;
 * the caller must fail closed, not infer a result. Tickets never repeat.
 * Unsent, unverified, in-flight and UNKNOWN outcomes cannot be forgotten. */
BB10ClaimResult bb10_claim_forget_verified(BB10ClaimDomain*, guint64 session, guint64 ticket);
gboolean bb10_claim_was_forgotten_verified(const BB10ClaimDomain*, guint64 session, guint64 ticket);
/* Connection loss/send error/timeout after claim has ambiguous outcome. */
BB10ClaimResult bb10_claim_transport_lost(BB10ClaimDomain*, guint64 session, guint64 ticket);
BB10ClaimResult bb10_claim_snapshot(const BB10ClaimDomain*, guint64 session, guint64 ticket, BB10ClaimItem* out);
/* Only a retired session may be released; all its terminal item records are
 * forgotten. The caller must first persist/consume any UNKNOWN outcomes it
 * needs; this function does not notify the caller or wait for old callbacks.
 * Older IDs are never reissued and later callbacks return STALE.
 * Until release, capacity is finite; exhaustion fails without allocating. */
BB10ClaimResult bb10_claim_release(BB10ClaimDomain*, guint64 session);

#endif
