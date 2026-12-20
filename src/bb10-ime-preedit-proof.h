#ifndef BB10_IME_PREEDIT_PROOF_H
#define BB10_IME_PREEDIT_PROOF_H
#include "bb10-ime-editor-snapshot.h"

/* Research-only immutable expected state for one nonempty preedit. The
 * caller serializes access, supplies a confirmed base after prior region
 * operations, and separately checks queue ticket, frame and message origin.
 * No input with secrets or arbitrary websites is supported. */
typedef struct BB10IMEPreeditProof BB10IMEPreeditProof;
BB10IMEPreeditProof* bb10_ime_preedit_proof_new(guint64 revision,const BB10IMEOperationIdentity*,
    const char* surrounding,gsize surrounding_bytes,guint64 cursor_utf16,guint64 selection_utf16,
    const char* composition,gsize composition_bytes);
/* Fixed-fixture commit: derive the expected surrounding and caret by
 * replacing the current preedit with commit at a collapsed base cursor. */
BB10IMEPreeditProof* bb10_ime_commit_proof_new(guint64 revision,const BB10IMEOperationIdentity*,
    const char* surrounding,gsize surrounding_bytes,guint64 cursor_utf16,guint64 selection_utf16,
    const char* commit,gsize commit_bytes);
/* Fixed-fixture empty preedit: the expected base stays unchanged and the
 * composition is gone. Caller must establish a previous composition. */
BB10IMEPreeditProof* bb10_ime_clear_preedit_proof_new(guint64 revision,const BB10IMEOperationIdentity*,
    const char* surrounding,gsize surrounding_bytes,guint64 cursor_utf16,guint64 selection_utf16);
void bb10_ime_preedit_proof_free(BB10IMEPreeditProof*);
/* Equal content alone is not proof: revision and complete supplied session
 * and target identity must match. Serial must be an actual WebProcess state
 * serial. Matching does not establish ordering, mutation atomicity, or frame. */
gboolean bb10_ime_preedit_proof_matches(const BB10IMEPreeditProof*,guint64 revision,
    const BB10IMEOperationIdentity*,guint64 serial,const char* surrounding,gsize surrounding_bytes,
    guint64 cursor_utf16,guint64 selection_utf16,const char* composition,gsize composition_bytes);
#endif
