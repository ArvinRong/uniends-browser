#ifndef BB10_IMF_SERVICE_H
#define BB10_IMF_SERVICE_H
#include <stdint.h>
#include "bb10-ime-dispatch.h"
#include "bb10-ime-editor-snapshot.h"

/* Open consumes data via destroy, including on initialization failure. */
typedef struct BB10IMFSession BB10IMFSession;
BB10IMFSession* bb10_imf_session_open_web_editor(BB10IMEDeliver,BB10IMEDeliverKey,BB10IMEDeliverDelete,gpointer,GDestroyNotify,BB10IMEEditorSnapshot*,gboolean predictive_text);
gboolean bb10_imf_session_start_focus(BB10IMFSession*);
gboolean bb10_imf_session_reclaim_focus(BB10IMFSession*);
guint32 bb10_imf_session_next_transaction(void);
gboolean bb10_imf_session_send_key(BB10IMFSession*,gboolean,guint32,guint32,guint32,guint32);
gboolean bb10_imf_session_close(BB10IMFSession*);
#endif
