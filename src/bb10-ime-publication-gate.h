#ifndef BB10_IME_PUBLICATION_GATE_H
#define BB10_IME_PUBLICATION_GATE_H
#include <glib.h>

/* Monotonic only within one already-verified WebPage/process/document/focus
 * lifetime. The caller supplies synchronization and retires this gate on any
 * identity change; a serial is not an identity or authentication token. */
typedef struct {guint64 latest;gboolean retired;} BB10IMEPublicationGate;
typedef enum {BB10_IME_PUBLICATION_INVALID,BB10_IME_PUBLICATION_STALE,BB10_IME_PUBLICATION_NEW} BB10IMEPublicationResult;
BB10IMEPublicationResult bb10_ime_publication_observe(BB10IMEPublicationGate*,guint64);
/* The WebProcess reply's post-operation snapshot serial creates a barrier.
 * FALSE means invalid/retired, or a newer publication already arrived; the
 * caller must treat a sent mutation's outcome as unknown, not retry. */
gboolean bb10_ime_publication_commit_barrier(BB10IMEPublicationGate*,guint64);
void bb10_ime_publication_retire(BB10IMEPublicationGate*);
#endif
