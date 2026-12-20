#ifndef BB10_IME_COMPOSITION_BARRIER_H
#define BB10_IME_COMPOSITION_BARRIER_H
#include <glib.h>

/* Isolated protocol model: callers serialize access and bind lifetime to an
 * already checked process, document, node and focus epoch. A lifetime value
 * must never be reused, including after init/retire. No text is stored. */
enum { BB10_COMPOSITION_MAX_PENDING = 32, BB10_COMPOSITION_MAX_CANCELLED = 32 };
typedef struct { guint64 revision, serial; gboolean sent, replied, cancelled; } BB10CompositionItem;
typedef struct {
    guint64 lifetime, next_revision, confirmed_revision, confirmed_serial, deferred_serial;
    guint count, cancelled_count; gboolean retired, verification_required;
    BB10CompositionItem pending[BB10_COMPOSITION_MAX_PENDING];
    guint64 cancelled_history[BB10_COMPOSITION_MAX_CANCELLED];
} BB10CompositionBarrier;
typedef enum {
    BB10_COMPOSITION_INVALID, BB10_COMPOSITION_STALE, BB10_COMPOSITION_DEFER,
    BB10_COMPOSITION_VERIFY, BB10_COMPOSITION_CURRENT
} BB10CompositionDecision;
gboolean bb10_composition_barrier_init(BB10CompositionBarrier*,guint64 lifetime);
guint64 bb10_composition_barrier_issue(BB10CompositionBarrier*,guint64 lifetime);
/* Register the producer's actual revision at the same linearization point as
 * publication. Revisions must strictly increase within the lifetime; gaps
 * are permitted and do not imply completed operations. No cross-domain
 * equality with queue tickets is assumed. A failed registration must not be
 * published by the caller; this function does not roll back producer state. */
gboolean bb10_composition_barrier_issue_revision(BB10CompositionBarrier*,guint64 lifetime,guint64 revision);
gboolean bb10_composition_barrier_mark_sent(BB10CompositionBarrier*,guint64 lifetime,guint64 revision);
/* Only a proven not-sent operation may be cancelled without making the
 * outcome unknown; its effect on local state still requires verification. */
BB10CompositionDecision bb10_composition_barrier_cancel_unsent(BB10CompositionBarrier*,guint64 lifetime,guint64 revision);
/* verified means the correlated WebProcess reply independently checked the
 * full composition, selection and bound identity after applying the update. */
BB10CompositionDecision bb10_composition_barrier_reply(BB10CompositionBarrier*,guint64 lifetime,guint64 revision,guint64 serial,gboolean verified);
BB10CompositionDecision bb10_composition_barrier_publication(BB10CompositionBarrier*,guint64 lifetime,guint64 serial);
/* The caller verifies the complete newest post-operation editor state. */
BB10CompositionDecision bb10_composition_barrier_verify_publication(BB10CompositionBarrier*,guint64 lifetime,guint64 serial,gboolean verified);
void bb10_composition_barrier_retire(BB10CompositionBarrier*);
#endif
