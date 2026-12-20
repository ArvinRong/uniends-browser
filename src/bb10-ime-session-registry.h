#ifndef BB10_IME_SESSION_REGISTRY_H
#define BB10_IME_SESSION_REGISTRY_H
#include "bb10-ime-dispatch.h"
#include "bb10-ime-editor-snapshot.h"

gboolean bb10_ime_session_register(guint32 pid,guint32 component,BB10IMEDispatch* queue,guint64 epoch);
gboolean bb10_ime_session_retire(guint32 pid,guint32 component);
gboolean bb10_ime_session_attach_editor(guint32 pid,guint32 component,BB10IMEEditorSnapshot* editor);
BB10IMEEditorSnapshot* bb10_ime_session_ref_editor(guint32 pid,guint32 component);
gboolean bb10_ime_session_post(guint32 pid,guint32 component,BB10IMEMessage kind,const guint32* text,gsize count,guint cursor);
gboolean bb10_ime_session_post_key(guint32 pid,guint32 component,const BB10IMEKey* key);
gboolean bb10_ime_session_post_delete_tagged(guint32 pid,guint32 component,guint before,guint after,guint64 operation);
#endif
