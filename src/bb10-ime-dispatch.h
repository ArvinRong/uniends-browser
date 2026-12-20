#ifndef BB10_IME_DISPATCH_H
#define BB10_IME_DISPATCH_H
#include <glib.h>
#include "bb10-ime-rich-text.h"

/* Research-only thread handoff. The input-service session must keep a queue
 * reference until its callbacks have stopped; that shutdown contract is not
 * yet established. All focus/close calls require ownership of context. Close
 * is required before releasing the owner's reference. The data destroy hook
 * runs on the owner context, after any reentrant delivery has returned. */
typedef struct BB10IMEDispatch BB10IMEDispatch;
typedef enum { BB10_IME_PREEDIT, BB10_IME_COMMIT } BB10IMEMessage;
typedef void (*BB10IMEDeliver)(BB10IMEMessage, const char*, guint, gpointer);
/* The rich payload is borrowed only during the receiver call. */
typedef void (*BB10IMEDeliverRich)(BB10IMEMessage,const BB10IMERichText*,gpointer);
/* FALSE means this owner-side handoff did not complete; it does not imply
 * whether a reentrant callback may already have caused a side effect. */
typedef gboolean (*BB10IMEDeliverCombined)(BB10IMEMessage,const char*,guint,const BB10IMERichText*,gpointer);
/* Synthetic return-path representation; native event field mapping is pending. */
typedef struct {guint keycap,symbol,modifiers;gboolean pressed;guint32 transaction;} BB10IMEKey;
typedef void (*BB10IMEDeliverKey)(const BB10IMEKey*,gpointer);
typedef void (*BB10IMEDeliverDelete)(guint,guint,guint64,gpointer);
typedef void (*BB10IMEDeliverRegion)(guint,const char*,guint,guint64,gpointer);
BB10IMEDispatch* bb10_ime_dispatch_new(GMainContext*,BB10IMEDeliver,gpointer,GDestroyNotify);
gboolean bb10_ime_dispatch_set_key_receiver(BB10IMEDispatch*,BB10IMEDeliverKey);
gboolean bb10_ime_dispatch_set_rich_receiver(BB10IMEDispatch*,BB10IMEDeliverRich);
gboolean bb10_ime_dispatch_set_combined_receiver(BB10IMEDispatch*,BB10IMEDeliverCombined);
gboolean bb10_ime_dispatch_set_delete_receiver(BB10IMEDispatch*,BB10IMEDeliverDelete);
gboolean bb10_ime_dispatch_set_region_receiver(BB10IMEDispatch*,BB10IMEDeliverRegion);
BB10IMEDispatch* bb10_ime_dispatch_ref(BB10IMEDispatch*);
void bb10_ime_dispatch_unref(BB10IMEDispatch*);
guint64 bb10_ime_dispatch_focus(BB10IMEDispatch*);
void bb10_ime_dispatch_blur(BB10IMEDispatch*);
void bb10_ime_dispatch_close(BB10IMEDispatch*);
/* Owner-context only. Close and discard pending messages only if no delivery
 * callback is on the stack; FALSE leaves the queue unchanged. Success does
 * not prove that native producers or another process have stopped. */
gboolean bb10_ime_dispatch_close_if_idle(BB10IMEDispatch*);
gboolean bb10_ime_dispatch_post(BB10IMEDispatch*,guint64,BB10IMEMessage,const guint32*,gsize,guint);
gboolean bb10_ime_dispatch_post_rich(BB10IMEDispatch*,guint64,BB10IMEMessage,const guint32*,gsize,const BB10IMESpan*,gsize,gint32);
/* One copied queue item; a reentrant blur/close after text delivery suppresses
 * rich delivery. This alone is not a WebProcess acknowledgement. */
gboolean bb10_ime_dispatch_post_combined(BB10IMEDispatch*,guint64,BB10IMEMessage,const guint32*,gsize,guint,const BB10IMESpan*,gsize,gint32);
/* Runs only after queue/focus validation, under the queue mutex, before the
 * copied item becomes visible. It must not reenter this queue and must leave
 * its state unchanged on failure; the queue cannot roll back external state. */
/* The queue owns the mutable item; preparation may attach metadata before
 * publication and must not retain the pointer. */
typedef gboolean (*BB10IMEPrepareCombined)(BB10IMEMessage,BB10IMERichText*,guint64 revision,gpointer);
gboolean bb10_ime_dispatch_post_combined_prepared(BB10IMEDispatch*,guint64,BB10IMEMessage,const guint32*,gsize,guint,const BB10IMESpan*,gsize,gint32,BB10IMEPrepareCombined,gpointer);
gboolean bb10_ime_dispatch_post_key(BB10IMEDispatch*,guint64,const BB10IMEKey*);
gboolean bb10_ime_dispatch_post_delete(BB10IMEDispatch*,guint64,guint,guint);
gboolean bb10_ime_dispatch_post_region(BB10IMEDispatch*,guint64,const guint32*,gsize);
gboolean bb10_ime_dispatch_post_delete_tagged(BB10IMEDispatch*,guint64,guint,guint,guint64);
gboolean bb10_ime_dispatch_post_region_tagged(BB10IMEDispatch*,guint64,const guint32*,gsize,guint64);
/* Separately gated Unicode fixture; scalar count is not a UTF-16 offset. */
gboolean bb10_ime_dispatch_post_unicode_region_tagged(BB10IMEDispatch*,guint64,const guint32*,gsize,guint64);
/* TRUE means a matching queued operation was removed before delivery. FALSE
 * is ambiguous: it may already be in delivery or may have been retired. */
gboolean bb10_ime_dispatch_cancel_queued(BB10IMEDispatch*,guint64,guint64);
#endif
