#ifndef BB10_IME_EDITOR_SNAPSHOT_H
#define BB10_IME_EDITOR_SNAPSHOT_H
#include <glib.h>
#include <stdint.h>

/* Research-only committed surrounding text. An explicitly enabled diagnostic
 * can overlay an IMF preedit at the collapsed caret for native queries. */
typedef struct BB10IMEEditorSnapshot BB10IMEEditorSnapshot;
typedef enum {BB10_IME_INDEX_SCALARS,BB10_IME_INDEX_UTF16} BB10IMEIndexUnit;
typedef enum {BB10_IME_SNAPSHOT_REJECTED,BB10_IME_SNAPSHOT_APPLIED,BB10_IME_SNAPSHOT_STALE,BB10_IME_SNAPSHOT_ACKNOWLEDGED} BB10IMEUpdateResult;
typedef enum {BB10_IME_WAIT_FAILED,BB10_IME_WAIT_ACKNOWLEDGED,BB10_IME_WAIT_TIMEOUT,BB10_IME_WAIT_UNKNOWN} BB10IMEWaitResult;
typedef enum {BB10_IME_IDENTITY_REJECTED,BB10_IME_IDENTITY_BOUND,BB10_IME_IDENTITY_MATCHED,BB10_IME_IDENTITY_RETIRED} BB10IMEIdentityResult;
typedef struct {uint32_t* text;uint32_t length;void* spans;uint32_t spans_count;} BB10IMEOwnedText;
/* A copied editor identity, valid only for its owning session lifetime. */
typedef struct {guint64 node,focus_epoch,process,dispatch_epoch;guint32 native_pid,native_component;gchar document[37];} BB10IMEOperationIdentity;
#if defined(BB10_RESEARCH_PREEDIT_BARRIER)
typedef enum {BB10_PREEDIT_PROOF_REJECTED=0,BB10_PREEDIT_PROOF_PENDING=1,BB10_PREEDIT_PROOF_CURRENT=2,BB10_PREEDIT_PROOF_RECHECK=3} BB10IMEPreeditProofResult;
/* Research-only nonempty preedit transaction. The snapshot and caller own
 * their respective lifetimes; the route reference is not a lease. */
gboolean bb10_ime_editor_snapshot_enable_preedit_barrier(BB10IMEEditorSnapshot*);
gboolean bb10_ime_editor_snapshot_set_preedit_bound(BB10IMEEditorSnapshot*,const guint32*,gsize,guint64,guint32,guint32,guint64,BB10IMEOperationIdentity*);
gboolean bb10_ime_editor_snapshot_set_commit_bound(BB10IMEEditorSnapshot*,const guint32*,gsize,guint64,guint32,guint32,guint64,BB10IMEOperationIdentity*);
gboolean bb10_ime_editor_snapshot_preedit_sent(BB10IMEEditorSnapshot*,guint64);
BB10IMEPreeditProofResult bb10_ime_editor_snapshot_preedit_reply(BB10IMEEditorSnapshot*,guint64,const BB10IMEOperationIdentity*,guint64,const char*,gsize,guint64,guint64,const char*,gsize);
#endif
/* Experimental request. The fixed delete fixture is ASCII-only; the separate
 * region planner accepts UTF-16 boundaries but is not wired to native IMF.
 * WebProcess must independently validate identity and the captured state. */
typedef struct {guint64 token,node,focus_epoch,process;gchar* document;gchar* text;guint32 length,cursor,selection,region_start,region_end,region_scalar_start,region_scalar_end;} BB10IMECausalDelete;
typedef enum {BB10_IME_CAUSAL_REJECTED=2,BB10_IME_CAUSAL_APPLIED=3,BB10_IME_CAUSAL_UNCERTAIN=4} BB10IMECausalResult;
BB10IMEEditorSnapshot* bb10_ime_editor_snapshot_new(void);
BB10IMEEditorSnapshot* bb10_ime_editor_snapshot_ref(BB10IMEEditorSnapshot*);
void bb10_ime_editor_snapshot_unref(BB10IMEEditorSnapshot*);
void bb10_ime_editor_snapshot_invalidate(BB10IMEEditorSnapshot*);
/* A sent or unverified operation may have changed WebCore. Preserve that
 * unknown outcome when invalidating so focus rebind cannot treat it as safe. */
void bb10_ime_editor_snapshot_invalidate_unknown(BB10IMEEditorSnapshot*);
/* Research fence: partial identity only; any change retires this session.
 * Must run on the owner thread. It cannot authorize a remote operation. */
BB10IMEIdentityResult bb10_ime_editor_snapshot_observe_identity(BB10IMEEditorSnapshot*,guint64,guint64);
/* Bind the WebCore process-qualified document UUID to an observed node. */
gboolean bb10_ime_editor_snapshot_observe_document(BB10IMEEditorSnapshot*,guint64,const gchar*);
gboolean bb10_ime_editor_snapshot_has_document(BB10IMEEditorSnapshot*);
/* Research mode blocks mutations from creation until a causal protocol exists. */
gboolean bb10_ime_editor_snapshot_require_identity(BB10IMEEditorSnapshot*);
/* Optional research fence: require identity first and select before the first
 * publication. During preedit a publication without a verified composition,
 * or with a mismatching one, retires the model. */
gboolean bb10_ime_editor_snapshot_require_publication_order(BB10IMEEditorSnapshot*);
gboolean bb10_ime_editor_snapshot_has_unknown(BB10IMEEditorSnapshot*);
gboolean bb10_ime_editor_snapshot_is_bound(BB10IMEEditorSnapshot*);
gboolean bb10_ime_editor_snapshot_update(BB10IMEEditorSnapshot*,const char*,gsize,gsize,gsize);
BB10IMEUpdateResult bb10_ime_editor_snapshot_apply(BB10IMEEditorSnapshot*,const char*,gsize,gsize,gsize);
BB10IMEUpdateResult bb10_ime_editor_snapshot_apply_sequenced(BB10IMEEditorSnapshot*,guint64,const char*,gsize,gsize,gsize);
/* Research-only: caller must verify the remote composition belongs at the
 * collapsed caret and ends there, within the same document and editor state. */
BB10IMEUpdateResult bb10_ime_editor_snapshot_apply_sequenced_composition(BB10IMEEditorSnapshot*,guint64,const char*,gsize,gsize,gsize,const char*,gsize);
gboolean bb10_ime_editor_snapshot_set_preedit(BB10IMEEditorSnapshot*,const guint32*,gsize);
gboolean bb10_ime_editor_snapshot_set_preedit_revision(BB10IMEEditorSnapshot*,const guint32*,gsize,guint64);
/* Atomically prepare a tagged preedit and copy its currently bound identity.
 * Failure zeroes identity and leaves the previous snapshot unchanged. This
 * is not evidence that the WebProcess will still have the same target. */
gboolean bb10_ime_editor_snapshot_set_preedit_identified(BB10IMEEditorSnapshot*,const guint32*,gsize,guint64,BB10IMEOperationIdentity*);
guint64 bb10_ime_editor_snapshot_preedit_revision(BB10IMEEditorSnapshot*);
gboolean bb10_ime_editor_snapshot_cursor(BB10IMEEditorSnapshot*,BB10IMEIndexUnit,guint32*);
gboolean bb10_ime_editor_snapshot_can_delete_one_before(BB10IMEEditorSnapshot*);
gboolean bb10_ime_editor_snapshot_prepare_delete(BB10IMEEditorSnapshot*,guint64*);
gboolean bb10_ime_editor_snapshot_prepare_causal_delete(BB10IMEEditorSnapshot*,BB10IMECausalDelete*);
gboolean bb10_ime_editor_snapshot_prepare_pinyin_delete_fixture(BB10IMEEditorSnapshot*,BB10IMECausalDelete*);
gboolean bb10_ime_editor_snapshot_prepare_scalar_delete_fixture(BB10IMEEditorSnapshot*,BB10IMECausalDelete*);
/* Isolated fixed `test` field only; not an arbitrary composing-range API. */
gboolean bb10_ime_editor_snapshot_prepare_causal_region_fixture(BB10IMEEditorSnapshot*,guint32,guint32,BB10IMECausalDelete*);
/* Explicit UTF-16 offsets; research planner only, not a native ABI claim. */
gboolean bb10_ime_editor_snapshot_prepare_causal_region_utf16(BB10IMEEditorSnapshot*,guint32,guint32,BB10IMECausalDelete*);
/* Fixed post-delete ASCII diagnostic; no arbitrary field or range. */
gboolean bb10_ime_editor_snapshot_prepare_followup_region_fixture(BB10IMEEditorSnapshot*,guint32,guint32,BB10IMECausalDelete*);
/* ASCII-only local research fixture, not the native IMF's general unit ABI. */
gboolean bb10_ime_editor_snapshot_prepare_ascii_region_fixture(BB10IMEEditorSnapshot*,guint32,guint32,BB10IMECausalDelete*);
/* Scalar offsets are admitted only in a separately gated research fixture. */
gboolean bb10_ime_editor_snapshot_prepare_scalar_region_fixture(BB10IMEEditorSnapshot*,guint32,guint32,BB10IMECausalDelete*);
/* Caller owns request.text; clear it before reusing the output structure. */
gboolean bb10_ime_editor_snapshot_copy_causal_delete(BB10IMEEditorSnapshot*,guint64,BB10IMECausalDelete*);
void bb10_ime_causal_delete_clear(BB10IMECausalDelete*);
/* Only a correlated WebProcess reply can resolve this experimental request. */
gboolean bb10_ime_editor_snapshot_complete_causal_delete(BB10IMEEditorSnapshot*,guint64,guint64,guint64,guint64,const gchar*,BB10IMECausalResult);
gboolean bb10_ime_editor_snapshot_complete_causal_delete_sequenced(BB10IMEEditorSnapshot*,guint64,guint64,guint64,guint64,const gchar*,BB10IMECausalResult,guint64);
/* Isolated test: copy and provisionally remove a nonempty UTF-16 range ending
 * at the collapsed caret. The caller must finish or invalidate the token. */
gboolean bb10_ime_editor_snapshot_prepare_region(BB10IMEEditorSnapshot*,guint32,guint32,BB10IMEOwnedText**,guint64*);
gboolean bb10_ime_editor_snapshot_finish_delete(BB10IMEEditorSnapshot*,guint64,gboolean);
/* Called on the owner immediately before sending the tagged mutation. */
gboolean bb10_ime_editor_snapshot_mark_sent(BB10IMEEditorSnapshot*,guint64);
gboolean bb10_ime_editor_snapshot_is_owner_thread(BB10IMEEditorSnapshot*);
gboolean bb10_ime_editor_snapshot_begin_wait(BB10IMEEditorSnapshot*,guint64);
BB10IMEWaitResult bb10_ime_editor_snapshot_wait_delete(BB10IMEEditorSnapshot*,guint64,gint64);
gboolean bb10_ime_editor_snapshot_text(BB10IMEEditorSnapshot*,BB10IMEIndexUnit,guint32,gboolean,BB10IMEOwnedText**);
/* Test helper: native input client owns and frees successful text results. */
void bb10_ime_owned_text_free(BB10IMEOwnedText*);
#endif
