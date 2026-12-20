#ifndef BB10_IME_DISPATCH_H
#define BB10_IME_DISPATCH_H
#include <glib.h>
typedef struct BB10IMEDispatch BB10IMEDispatch;
typedef enum { BB10_IME_PREEDIT, BB10_IME_COMMIT } BB10IMEMessage;
typedef void (*BB10IMEDeliver)(BB10IMEMessage, const char*, guint, gpointer);
typedef struct {guint keycap,symbol,modifiers;gboolean pressed;guint32 transaction;} BB10IMEKey;
typedef void (*BB10IMEDeliverKey)(const BB10IMEKey*,gpointer);
typedef void (*BB10IMEDeliverDelete)(guint,guint,guint64,gpointer);

BB10IMEDispatch* bb10_ime_dispatch_ref(BB10IMEDispatch* q);
void bb10_ime_dispatch_unref(BB10IMEDispatch* q);
BB10IMEDispatch* bb10_ime_dispatch_new(GMainContext* context,BB10IMEDeliver deliver,gpointer data,GDestroyNotify destroy);
gboolean bb10_ime_dispatch_set_key_receiver(BB10IMEDispatch* q,BB10IMEDeliverKey deliver);
gboolean bb10_ime_dispatch_set_delete_receiver(BB10IMEDispatch* q,BB10IMEDeliverDelete deliver);
guint64 bb10_ime_dispatch_focus(BB10IMEDispatch* q);
void bb10_ime_dispatch_blur(BB10IMEDispatch* q);
void bb10_ime_dispatch_close(BB10IMEDispatch* q);
gboolean bb10_ime_dispatch_post(BB10IMEDispatch* q,guint64 epoch,BB10IMEMessage kind,const guint32* text,gsize count,guint cursor);
gboolean bb10_ime_dispatch_post_key(BB10IMEDispatch* q,guint64 epoch,const BB10IMEKey* key);
gboolean bb10_ime_dispatch_post_delete_tagged(BB10IMEDispatch* q,guint64 epoch,guint before,guint after,guint64 operation);
#endif
