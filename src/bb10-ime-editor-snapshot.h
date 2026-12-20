#ifndef BB10_IME_EDITOR_SNAPSHOT_H
#define BB10_IME_EDITOR_SNAPSHOT_H
#include <glib.h>
#include <stdint.h>
typedef struct BB10IMEEditorSnapshot BB10IMEEditorSnapshot;
typedef enum {BB10_IME_INDEX_SCALARS,BB10_IME_INDEX_UTF16} BB10IMEIndexUnit;
typedef enum {BB10_IME_SNAPSHOT_REJECTED,BB10_IME_SNAPSHOT_APPLIED,BB10_IME_SNAPSHOT_STALE,BB10_IME_SNAPSHOT_ACKNOWLEDGED} BB10IMEUpdateResult;
typedef struct {uint32_t* text;uint32_t length;void* spans;uint32_t spans_count;} BB10IMEOwnedText;

BB10IMEEditorSnapshot* bb10_ime_editor_snapshot_new(void);
BB10IMEEditorSnapshot* bb10_ime_editor_snapshot_ref(BB10IMEEditorSnapshot* s);
void bb10_ime_editor_snapshot_unref(BB10IMEEditorSnapshot* s);
void bb10_ime_editor_snapshot_invalidate(BB10IMEEditorSnapshot* s);
BB10IMEUpdateResult bb10_ime_editor_snapshot_apply(BB10IMEEditorSnapshot* s,const char* text,gsize bytes,gsize cursor,gsize selection);
gboolean bb10_ime_editor_snapshot_prepare_delete(BB10IMEEditorSnapshot* s,guint64* token);
gboolean bb10_ime_editor_snapshot_finish_delete(BB10IMEEditorSnapshot* s,guint64 token,gboolean accepted);
gboolean bb10_ime_editor_snapshot_mark_sent(BB10IMEEditorSnapshot* s,guint64 token);
gboolean bb10_ime_editor_snapshot_is_owner_thread(BB10IMEEditorSnapshot* s);
gboolean bb10_ime_editor_snapshot_cursor(BB10IMEEditorSnapshot* s,BB10IMEIndexUnit unit,guint32* out);
gboolean bb10_ime_editor_snapshot_text(BB10IMEEditorSnapshot* s,BB10IMEIndexUnit unit,guint32 units,gboolean before,BB10IMEOwnedText** out);
void bb10_ime_owned_text_free(BB10IMEOwnedText* text);
#endif
