#ifndef BB10_IME_RICH_TEXT_H
#define BB10_IME_RICH_TEXT_H
#include <glib.h>
#include "bb10-ime-editor-snapshot.h"

/* Native IMF span layout as checked in phase11. Candidate range checks below
 * assume inclusive ends, but the target's index unit remains unverified. */
typedef struct {guint64 attributes;gint32 start,end;} BB10IMESpan;
enum { BB10_SPAN_CANDIDATE_SCALAR=1u, BB10_SPAN_CANDIDATE_UTF16=2u };
typedef struct {
    guint32* text;
    gsize length;
    BB10IMESpan* spans;
    gsize span_count;
    gint32 relative_cursor;
    guint span_index_candidates; /* range bounds only, not surrogate boundaries */
    guint64 producer_revision;  /* zero outside the tagged queue experiment */
    BB10IMEOperationIdentity operation_identity; /* zero outside identity experiment */
} BB10IMERichText;

/* Copies callback-owned, length-delimited UTF-32 and span metadata before
 * returning from the callback. It does not interpret, queue, or apply them. */
BB10IMERichText* bb10_ime_rich_text_copy(const guint32*,gsize,const BB10IMESpan*,gsize,gint32);
void bb10_ime_rich_text_free(BB10IMERichText*);
#endif
