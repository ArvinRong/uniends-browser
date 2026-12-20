#include "bb10-ime-session-registry.h"
#include <string.h>

/* Never-reused tombstones prevent a late callback from reaching a different
 * focus session if the native service recycles an ID. */
typedef struct {
    guint64 key;guint32 pid,component;BB10IMEDispatch* queue;guint64 epoch;BB10IMEEditorSnapshot* editor;
} Route;
static GMutex routes_mutex;
/* Entries live for the process lifetime. GLib allocation failure is fatal;
 * this removes the fixed session limit, not the need to bound lifetime memory. */
static GHashTable* routes;
static guint64 route_key(guint32 pid,guint32 component)
{ return ((guint64)pid<<32)|component; }
/* routes_mutex must be held for all access. */
static Route* find_route(guint32 pid,guint32 component)
{
    guint64 key=route_key(pid,component);
    return routes?g_hash_table_lookup(routes,&key):NULL;
}

gboolean bb10_ime_session_register(guint32 pid,guint32 component,BB10IMEDispatch* queue,guint64 epoch)
{
    if(!pid || !queue || !epoch)return FALSE;
    g_mutex_lock(&routes_mutex);
    if(find_route(pid,component)){g_mutex_unlock(&routes_mutex);return FALSE;}
    Route* route=g_try_new0(Route,1);
    if(!route){g_mutex_unlock(&routes_mutex);return FALSE;}
    if(!routes)routes=g_hash_table_new(g_int64_hash,g_int64_equal);
    route->key=route_key(pid,component);route->pid=pid;route->component=component;
    route->queue=bb10_ime_dispatch_ref(queue);route->epoch=epoch;
    g_hash_table_insert(routes,&route->key,route);
    g_mutex_unlock(&routes_mutex);return TRUE;
}
gboolean bb10_ime_session_retire(guint32 pid,guint32 component)
{
    BB10IMEDispatch* queue=NULL;BB10IMEEditorSnapshot* editor=NULL;g_mutex_lock(&routes_mutex);
    Route* route=find_route(pid,component);
    if(route){
        queue=route->queue;route->queue=NULL;editor=route->editor;route->editor=NULL;
    }
    g_mutex_unlock(&routes_mutex);
    if(!queue)return FALSE;
    if(editor){
        bb10_ime_editor_snapshot_invalidate(editor);
        bb10_ime_editor_snapshot_unref(editor);
    }
    bb10_ime_dispatch_unref(queue);return TRUE;
}
gboolean bb10_ime_session_attach_editor(guint32 pid,guint32 component,BB10IMEEditorSnapshot* editor)
{
    if(!editor)return FALSE;
    gboolean attached=FALSE;g_mutex_lock(&routes_mutex);
    Route* route=find_route(pid,component);
    if(route && route->queue && !route->editor){route->editor=bb10_ime_editor_snapshot_ref(editor);attached=TRUE;}
    g_mutex_unlock(&routes_mutex);return attached;
}
BB10IMEEditorSnapshot* bb10_ime_session_ref_editor(guint32 pid,guint32 component)
{
    BB10IMEEditorSnapshot* editor=NULL;g_mutex_lock(&routes_mutex);
    Route* route=find_route(pid,component);
    if(route && route->queue && route->editor)editor=bb10_ime_editor_snapshot_ref(route->editor);
    g_mutex_unlock(&routes_mutex);return editor;
}
static BB10IMEDispatch* ref_route(guint32 pid,guint32 component,guint64* epoch)
{
    BB10IMEDispatch* queue=NULL;*epoch=0;g_mutex_lock(&routes_mutex);
    Route* route=find_route(pid,component);
    if(route && route->queue){queue=bb10_ime_dispatch_ref(route->queue);*epoch=route->epoch;}
    g_mutex_unlock(&routes_mutex);return queue;
}
gboolean bb10_ime_session_post(guint32 pid,guint32 component,BB10IMEMessage kind,const guint32* text,gsize count,guint cursor)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post(queue,epoch,kind,text,count,cursor);
    bb10_ime_dispatch_unref(queue);return accepted;
}
gboolean bb10_ime_session_post_key(guint32 pid,guint32 component,const BB10IMEKey* key)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post_key(queue,epoch,key);
    bb10_ime_dispatch_unref(queue);return accepted;
}
gboolean bb10_ime_session_post_delete_tagged(guint32 pid,guint32 component,guint before,guint after,guint64 operation)
{
    guint64 epoch=0;BB10IMEDispatch* queue=ref_route(pid,component,&epoch);if(!queue)return FALSE;
    gboolean accepted=bb10_ime_dispatch_post_delete_tagged(queue,epoch,before,after,operation);bb10_ime_dispatch_unref(queue);return accepted;
}
