#ifndef BB10_SELECTION_GESTURE_H
#define BB10_SELECTION_GESTURE_H

/* Touch text selection for the BB10 shell, driven from script in the main
 * frame. WPE exposes no selection-by-point API and 2.54 does not implement
 * document.caretPositionFromPoint (caretRangeFromPoint is there), so the
 * engine runs a small script and WebKit paints the highlight as usual.
 *
 * Coordinates are view pixels: the same space WPEEvent touch coordinates
 * use, i.e. what the host passes to the touch bridge.
 *
 * The shell draws handles and the floating toolbar from bb10-selection-
 * geometry.h; this header only moves the selection. */

#ifdef __cplusplus
extern "C" {
#endif

enum {
    BB10_SELECT_WORD = 1,
    BB10_SELECT_SENTENCE = 2,
    BB10_SELECT_PARAGRAPH = 3,
    /* Keep the anchor, move the extent (or the other way round) to the point:
     * this is what dragging a selection handle does. */
    BB10_SELECT_EXTEND_END = 4,
    BB10_SELECT_EXTEND_START = 5,
    /* Freeze the opposite boundary as the drag anchor before the handle moves.
     * The host sends one of these the moment a handle is grabbed, so that the
     * later EXTEND_* moves keep a stable anchor even after the finger crosses
     * the opposite handle (the selection flips, the anchor must not drift with
     * the finger). */
    BB10_SELECT_BEGIN_END = 6,
    BB10_SELECT_BEGIN_START = 7
};

/* Submits the selection script. Returns 1 when it was queued; the selection
 * itself and the text land asynchronously (the highlight is WebKit's). */
int bb10_webkit_web_view_bb10_select_text(void* view, int x, int y, int mode);

/* Drops the selection. Returns 1 when the script was queued. */
int bb10_webkit_web_view_bb10_clear_selection(void* view);

/* Moves the caret one character left (dir<0) or right (dir>0) within editable
 * text, keeping it a bare caret (no selection). This is the stock loupe's ‹ ›
 * arrow action. Returns 1 when the script was queued; the caret lands
 * asynchronously and is reported back through the usual selection geometry. */
int bb10_webkit_web_view_bb10_move_caret(void* view, int dir);

/* Text of the most recent selection made through this API, NUL terminated.
 * Returns the byte length copied (0 when empty or still unknown). Reading it
 * one frame after select_text is enough on this engine; the shell only needs
 * it for Search/share, never for drawing. */
int bb10_webkit_web_view_bb10_selected_text(void* view, char* buffer, int capacity);

#ifdef __cplusplus
}
#endif

#endif
