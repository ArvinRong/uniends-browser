#ifndef BB10_SELECTION_GEOMETRY_H
#define BB10_SELECTION_GEOMETRY_H

/* Selection geometry from WebKit's EditorState, for drawing BB10-style
 * selection handles, the text toolbar and the magnifier in the host.
 * Added by patch-wpe-selection-geometry.py (OS(QNX) only).
 *
 * Rectangles are caret rectangles (zero or small width, line height) at the
 * selection start and end, in the main frame's root view coordinates as
 * returned by FrameView::contentsToRootView(): page scrolling and subframe
 * offsets are applied. Whether they equal WPE view pixels under page
 * zoom or pinch-zoom must be checked on the device. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint64_t identifier; /* EditorState identifier; changes with each update */
    int type;            /* 0 none, 1 caret, 2 range */
    int editable;        /* selection is in editable content (incl. text fields) */
    int start_x, start_y, start_width, start_height;
    int end_x, end_y, end_width, end_height;
    /* Caret rect of the selection *base* (the user's drag anchor). Unlike
     * start/end (which WebKit normalizes to document order and so swap roles
     * the moment the dragged caret crosses the anchor), base/extent keep the
     * drag direction, so the base rect stays put while the handle is dragged
     * across the other one. The selection scripts always set base to the
     * frozen anchor (document.__bb10Anchor), so this is the anchored handle's
     * true position. 0/empty when there is no range or no base info. */
    int base_x, base_y, base_width, base_height;
} BB10SelectionGeometry;

/* Fills geometry from the web view's latest EditorState that carries layout
 * data. Returns 1 on success, 0 if there is none yet (geometry zeroed).
 * A range inside <input>/<textarea> comes from the selection script instead,
 * because EditorState never reports one. view is a WebKitWebView*; UI
 * process main thread only. */
int bb10_webkit_web_view_get_selection_geometry(void* view, BB10SelectionGeometry* geometry);

/* Asks the page whether the given view point is editable (input, textarea or
 * contenteditable). The answer is asynchronous and carries the caller's
 * serial: bb10_webkit_web_view_bb10_editable_result() returns the latest one,
 * which the caller compares to the serial it sent. */
int bb10_webkit_web_view_bb10_probe_editable(void* view, int x, int y, unsigned serial);
int bb10_webkit_web_view_bb10_editable_result(void* view, unsigned* serial);

#ifdef __cplusplus
}
#endif

#endif
