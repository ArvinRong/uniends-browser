#ifndef BB10_WPE_VIEW_H
#define BB10_WPE_VIEW_H
#include <wpe/wpe-platform.h>

/* Research-only, hidden WPE shared-memory view. Its owner must serialize
 * all operations on the GLib context that constructs it. */
WPEView* bb10_wpe_view_new(WPEDisplay* display, const char* parent_group);
WPEView* bb10_wpe_view_new_identified(WPEDisplay* display, const char* parent_group, const char* window_id);
int bb10_wpe_view_prepare_window(WPEView* view,int width,int height);
int bb10_wpe_view_set_native_visible(WPEView* view, int visible);
const char* bb10_wpe_view_output_group(WPEView* view);
GBytes* bb10_wpe_view_capture_native(WPEView* view,int width,int height);
GBytes* bb10_wpe_view_capture_thumbnail(WPEView* view,int side,gboolean* native);
int bb10_wpe_view_native_matches(WPEView* view, const char* group, const char* window_id);
int bb10_wpe_view_native_matches_size(WPEView* view, int width, int height);
/* Pixels of the frame currently on screen, for the selection magnifier. */
int bb10_wpe_view_frame_region(WPEView* view, int x, int y, int w, int h,
                               unsigned char* dst, int dst_stride, int* view_width, int* view_height);
int bb10_wpe_view_poll_screen_key(WPEView*,int* flags,int* cap,int* symbol,int* modifiers,int* focused);
struct BB10ScreenTouch;
int bb10_wpe_view_poll_screen_input(WPEView*,int* flags,int* cap,int* symbol,int* modifiers,int* focused,struct BB10ScreenTouch*);
void bb10_wpe_view_shutdown(WPEView* view);
WPEDisplay* bb10_wpe_display_new(const char* parent_group);
WPEDisplay* bb10_wpe_display_new_identified(const char* parent_group, const char* window_id);
WPEView* bb10_wpe_display_ref_last_view(WPEDisplay* display);
/* Reflect a system clipboard change made by another app; call on focus-in
 * and before paste. Returns TRUE when WebKit's clipboard view changed. */
gboolean bb10_wpe_display_sync_clipboard(WPEDisplay* display);
WPEInputMethodContext* bb10_wpe_display_ref_last_ime(WPEDisplay* display);
gboolean bb10_wpe_ime_reclaim_focus(WPEInputMethodContext* context);
int bb10_wpe_ime_physical_key(WPEInputMethodContext*,int,unsigned,unsigned,unsigned,unsigned);
int bb10_wpe_replay_qnx_key(WPEView*,int down,unsigned cap,unsigned symbol,unsigned modifiers);
void bb10_wpe_view_set_dragging(WPEView*,int);
void bb10_wpe_view_complete_native_frame(WPEView*, WPEBuffer*);
#endif
