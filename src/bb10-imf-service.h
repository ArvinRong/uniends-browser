#ifndef BB10_IMF_SERVICE_H
#define BB10_IMF_SERVICE_H
#include <stdint.h>
#include "bb10-ime-dispatch.h"
#include "bb10-ime-editor-snapshot.h"

/* Experimental sandbox fixture only. Not suitable for passwords, surrounding
 * text, selection, production input methods or application release. Open
 * consumes data via destroy, including when initialization fails. */
typedef struct BB10IMFSession BB10IMFSession;
/* Fixed test text only; succeeds solely with the isolated cursor-test flags. */
gboolean bb10_imf_research_cursor_fixture(guint32 pid,guint32 component,int32_t cursor);
BB10IMFSession* bb10_imf_session_open(BB10IMEDeliver,gpointer,GDestroyNotify);
/* Key receiver and synthetic key are for isolated diagnostics only. */
BB10IMFSession* bb10_imf_session_open_with_key(BB10IMEDeliver,BB10IMEDeliverKey,gpointer,GDestroyNotify);
BB10IMFSession* bb10_imf_session_open_with_editor(BB10IMEDeliver,BB10IMEDeliverKey,BB10IMEDeliverDelete,BB10IMEDeliverRegion,BB10IMEDeliverRich,gpointer,GDestroyNotify,BB10IMEEditorSnapshot*);
BB10IMFSession* bb10_imf_session_open_web_editor(BB10IMEDeliver,BB10IMEDeliverKey,BB10IMEDeliverDelete,BB10IMEDeliverRegion,BB10IMEDeliverRich,gpointer,GDestroyNotify,BB10IMEEditorSnapshot*,gboolean predictive_text);
BB10IMFSession* bb10_imf_session_open_with_editor_combined(BB10IMEDeliver,BB10IMEDeliverKey,BB10IMEDeliverDelete,BB10IMEDeliverRegion,BB10IMEDeliverRich,BB10IMEDeliverCombined,gpointer,GDestroyNotify,BB10IMEEditorSnapshot*);
gboolean bb10_imf_session_start_focus(BB10IMFSession*);
gboolean bb10_imf_session_reclaim_focus(BB10IMFSession*);
/* Isolated unrotated Q10 fixture only; coordinates are screen pixels. */
gboolean bb10_imf_session_caret_probe(BB10IMFSession*,int,int,int,int);
gboolean bb10_imf_session_test_key(BB10IMFSession*,guint32*,guint32*);
gboolean bb10_imf_session_test_alt_enter(BB10IMFSession*,gboolean,guint32*);
gboolean bb10_imf_session_test_alt_modifier(BB10IMFSession*,gboolean,guint32,guint32);
guint32 bb10_imf_session_next_transaction(void);
gboolean bb10_imf_session_test_send_key(BB10IMFSession*,gboolean,guint32,guint32,guint32,guint32);
gboolean bb10_imf_session_close(BB10IMFSession*);
/* Research handoff: retire the route first, then close only when no owner-side
 * delivery is executing. FALSE retains the session for an owner-context retry;
 * its route may already be retired. Success does not establish that the native
 * library has ceased invoking callbacks or that a page process has exited. */
gboolean bb10_imf_session_close_if_idle(BB10IMFSession*);
/* Snapshot for a caller that owns the default main context; does not prove
 * process death, retire the route or retain the session. */
gboolean bb10_imf_session_identity(BB10IMFSession*,guint32*,guint32*,guint64*);
#endif
