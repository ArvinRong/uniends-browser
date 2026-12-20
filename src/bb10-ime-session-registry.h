#ifndef BB10_IME_SESSION_REGISTRY_H
#define BB10_IME_SESSION_REGISTRY_H
#include "bb10-ime-dispatch.h"
#include "bb10-ime-editor-snapshot.h"
#if defined(BB10_RESEARCH_SESSION_CLAIM)
#include "bb10-ime-session-claim.h"
#endif

/* Research-only process-lifetime callback routing. A session ID is never
 * reused after retirement, including after focus loss. The caller retires its
 * route on the owner thread before blurring/closing the dispatch queue.
 * The module and callbacks must remain loaded until process exit. */
gboolean bb10_ime_session_register(guint32 pid,guint32 component,BB10IMEDispatch* queue,guint64 epoch);
gboolean bb10_ime_session_retire(guint32 pid,guint32 component);
/* Momentary route check, not a lease: retirement can happen immediately after
 * return. Never use it alone to authorize a delayed mutation. */
gboolean bb10_ime_session_is_current(guint32 pid,guint32 component,guint64 epoch);
gboolean bb10_ime_session_attach_editor(guint32 pid,guint32 component,BB10IMEEditorSnapshot* editor);
BB10IMEEditorSnapshot* bb10_ime_session_ref_editor(guint32 pid,guint32 component);
/* A strong reference to the matching route's editor, or NULL. Retirement may
 * invalidate the returned editor immediately; the caller must check state. */
BB10IMEEditorSnapshot* bb10_ime_session_ref_editor_current(guint32 pid,guint32 component,guint64 epoch);
gboolean bb10_ime_session_post(guint32 pid,guint32 component,BB10IMEMessage kind,const guint32* text,gsize count,guint cursor);
gboolean bb10_ime_session_post_rich(guint32,guint32,BB10IMEMessage,const guint32*,gsize,const BB10IMESpan*,gsize,gint32);
gboolean bb10_ime_session_post_combined(guint32,guint32,BB10IMEMessage,const guint32*,gsize,guint,const BB10IMESpan*,gsize,gint32);
gboolean bb10_ime_session_post_combined_snapshot(guint32,guint32,BB10IMEMessage,const guint32*,gsize,guint,const BB10IMESpan*,gsize,gint32);
gboolean bb10_ime_session_post_key(guint32 pid,guint32 component,const BB10IMEKey* key);
gboolean bb10_ime_session_post_delete(guint32 pid,guint32 component,guint before,guint after);
gboolean bb10_ime_session_post_region(guint32 pid,guint32 component,const guint32*,gsize);
gboolean bb10_ime_session_post_delete_tagged(guint32,guint32,guint,guint,guint64);
gboolean bb10_ime_session_post_region_tagged(guint32,guint32,const guint32*,gsize,guint64);
gboolean bb10_ime_session_post_unicode_region_tagged(guint32,guint32,const guint32*,gsize,guint64);
gboolean bb10_ime_session_cancel_queued(guint32,guint32,guint64);

#if defined(BB10_RESEARCH_SESSION_CLAIM)
/* Explicitly enabled research API. This flag must be defined consistently
 * for registry.c and its caller; the claim model must also be linked. The
 * caller supplies UI-process-wide strictly increasing queue tickets, binds a
 * process incarnation externally, and must ensure a failed track cannot be
 * sent. One claim domain is retained for this module's process lifetime.
 *
 * Track, claim and route retirement are serialized by the SAME routes_mutex.
 * Claim conservatively means may-send, not IPC delivery or page editing.
 * Once claim succeeds, any retirement/transport failure makes outcome unknown.
 * A successful reply is unverified transport evidence only. None of these
 * methods calls application callbacks or returns an object reference.
 * Snapshot returns a by-value copy: no borrowed storage escapes the lock.
 * The pre-existing ref_editor_current() returns a strong reference but is
 * still not a claim/lease, and may be invalidated immediately on retirement.
 *
 * Capacity, ordering, or identity failure must block sending the associated
 * event. A transport failure retires the claim session, not the route itself;
 * caller must retire/invalidate the route and consume UNKNOWN before release.
 * Release is legal only after route retirement and forgets terminal outcomes;
 * old callback tickets then return STALE and cannot affect a new session. */
BB10ClaimResult bb10_ime_session_claim_enable(guint32 pid,guint32 component,guint64 epoch);
BB10ClaimResult bb10_ime_session_claim_track(guint32,guint32,guint64,guint64 ticket);
BB10ClaimResult bb10_ime_session_claim_track_revision(guint32,guint32,guint64,guint64 revision,guint64 ticket);
guint64 bb10_ime_session_claim_revision(guint32,guint32,guint64,guint64 ticket);
BB10ClaimResult bb10_ime_session_claim_acquire(guint32,guint32,guint64,guint64 ticket);
BB10ClaimResult bb10_ime_session_claim_cancel(guint32,guint32,guint64,guint64 ticket);
BB10ClaimResult bb10_ime_session_claim_verify(guint32,guint32,guint64,guint64 ticket);
BB10ClaimResult bb10_ime_session_claim_forget_verified(guint32,guint32,guint64,guint64 ticket);
gboolean bb10_ime_session_claim_was_forgotten_verified(guint32,guint32,guint64,guint64 ticket);
BB10ClaimResult bb10_ime_session_claim_reply(guint32,guint32,guint64,guint64 ticket);
BB10ClaimResult bb10_ime_session_claim_transport_lost(guint32,guint32,guint64,guint64 ticket);
BB10ClaimResult bb10_ime_session_claim_snapshot(guint32,guint32,guint64,guint64 ticket,BB10ClaimItem* out);
BB10ClaimResult bb10_ime_session_claim_release(guint32,guint32,guint64);
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
/* Atomically settle a correlated proof and reclaim only a verified result.
 * RECHECK or rejection retires the in-flight claim as outcome unknown. */
BB10ClaimResult bb10_ime_session_claim_finish_proof(guint32,guint32,guint64,guint64 ticket,BB10IMEPreeditProofResult);
gboolean bb10_ime_session_preedit_sent(guint32,guint32,guint64,guint64 revision,guint64 ticket);
BB10IMEPreeditProofResult bb10_ime_session_preedit_reply(guint32,guint32,guint64,guint64 revision,guint64 ticket,const BB10IMEOperationIdentity*,guint64 serial,const char*,gsize,guint64,guint64,const char*,gsize);
BB10IMEPreeditProofResult bb10_ime_session_preedit_reply_fields(guint32,guint32,guint64,guint64 revision,guint64 ticket,guint64 node,guint64 focus_epoch,guint64 process,const char* document,guint64 serial,const char*,gsize,guint64,guint64,const char*,gsize);
#endif
#endif
#endif
