#ifndef BB10_WPE_CLIPBOARD_H
#define BB10_WPE_CLIPBOARD_H

#include <wpe/wpe-platform.h>

G_BEGIN_DECLS

/* WPEClipboard backed by the BB10 system clipboard (libclipboard), so text
 * copied in the browser is available to other apps and vice versa.
 *
 * WebKit only sees formats recorded by the last "changed" call, so a copy
 * made in another app becomes visible after bb10_wpe_clipboard_sync(): call
 * it when a web view gains focus and right before a paste. */
WPEClipboard* bb10_wpe_clipboard_new(WPEDisplay* display);

/* Reflect a system clipboard change made outside this process. Returns TRUE
 * when WebKit's view of the clipboard was updated. */
gboolean bb10_wpe_clipboard_sync(WPEClipboard* clipboard);

G_END_DECLS

#endif
