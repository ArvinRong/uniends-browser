#include "bb10-wpe-view.h"
#include <wpe/headless/wpe-headless.h>
#include "bb10-wpe-ime.inc"
#include "bb10-wpe-clipboard.h"

/* Research WPE display whose factory returns the QNX Screen view. */
typedef struct _BB10WPEDisplay { WPEDisplay parent; char* group; char* window_id; GWeakRef last_view,last_ime; WPEClipboard* clipboard; } BB10WPEDisplay;
typedef struct _BB10WPEDisplayClass { WPEDisplayClass parent; } BB10WPEDisplayClass;
G_DEFINE_TYPE(BB10WPEDisplay,bb10_wpe_display,WPE_TYPE_DISPLAY)
static gboolean connect_display(WPEDisplay* display,GError** error)
{ (void)display;(void)error;return TRUE; }
static WPEView* create_view(WPEDisplay* display)
{
    BB10WPEDisplay* self=(BB10WPEDisplay*)display;WPEView* view=self->window_id ? bb10_wpe_view_new_identified(display,self->group,self->window_id) : bb10_wpe_view_new(display,self->group);
    g_weak_ref_set(&self->last_view,view);
    /* Root-shell fixture only: request painting while Screen stays hidden. */
    if(view && g_strcmp0(g_getenv("BB10_RESEARCH_MAP_HIDDEN"),"1")==0){wpe_view_resized(view,400,400);wpe_view_map(view);}
    return view;
}
static WPEToplevel* create_toplevel(WPEDisplay* display,guint max_views)
{
    (void)max_views;
    if(!((BB10WPEDisplay*)display)->window_id && g_strcmp0(g_getenv("BB10_RESEARCH_MAP_HIDDEN"),"1")!=0)return NULL;
    return WPE_TOPLEVEL(g_object_new(WPE_TYPE_TOPLEVEL_HEADLESS,"display",display,NULL));
}
static WPEInputMethodContext* create_input_method(WPEDisplay* display,WPEView* view)
{
    if(g_strcmp0(g_getenv("BB10_RESEARCH_IME"),"1")!=0)return NULL;
    WPEInputMethodContext* context=bb10_ime_new(view);
    g_weak_ref_set(&((BB10WPEDisplay*)display)->last_ime,context);return context;
}
/* BB10 system clipboard. WPEDisplay keeps its own reference; this display
 * owns the object (transfer none, as in the Wayland backend). */
static WPEClipboard* get_clipboard(WPEDisplay* display)
{
    BB10WPEDisplay* self=(BB10WPEDisplay*)display;
    if(!self->clipboard)self->clipboard=bb10_wpe_clipboard_new(display);
    return self->clipboard;
}
static void finalize(GObject* object)
{
    BB10WPEDisplay* display=(BB10WPEDisplay*)object;g_clear_object(&display->clipboard);g_weak_ref_clear(&display->last_view);g_weak_ref_clear(&display->last_ime);g_free(display->group);g_free(display->window_id);
    G_OBJECT_CLASS(bb10_wpe_display_parent_class)->finalize(object);
}
WPEDisplay* bb10_wpe_display_new_identified(const char* group,const char* window_id)
{
    if(!group || !*group || !window_id || !*window_id)return NULL;
    BB10WPEDisplay* display=(BB10WPEDisplay*)bb10_wpe_display_new(group);
    if(display)display->window_id=g_strdup(window_id);
    return WPE_DISPLAY(display);
}
static void bb10_wpe_display_class_init(BB10WPEDisplayClass* klass)
{
    G_OBJECT_CLASS(klass)->finalize=finalize;
    WPE_DISPLAY_CLASS(klass)->connect=connect_display;
    WPE_DISPLAY_CLASS(klass)->create_view=create_view;
    WPE_DISPLAY_CLASS(klass)->create_toplevel=create_toplevel;
    WPE_DISPLAY_CLASS(klass)->create_input_method_context=create_input_method;
    WPE_DISPLAY_CLASS(klass)->get_clipboard=get_clipboard;
}
static void bb10_wpe_display_init(BB10WPEDisplay* display) { g_weak_ref_init(&display->last_view,NULL);g_weak_ref_init(&display->last_ime,NULL); }
WPEDisplay* bb10_wpe_display_new(const char* group)
{
    BB10WPEDisplay* display=g_object_new(bb10_wpe_display_get_type(),NULL);
    display->group=g_strdup(group);return WPE_DISPLAY(display);
}
gboolean bb10_wpe_display_sync_clipboard(WPEDisplay* display)
{
    if(!display || !G_TYPE_CHECK_INSTANCE_TYPE(display,bb10_wpe_display_get_type()))return FALSE;
    return bb10_wpe_clipboard_sync(wpe_display_get_clipboard(display));
}
WPEView* bb10_wpe_display_ref_last_view(WPEDisplay* display)
{
    if(!display || !G_TYPE_CHECK_INSTANCE_TYPE(display,bb10_wpe_display_get_type()))return NULL;
    return g_weak_ref_get(&((BB10WPEDisplay*)display)->last_view);
}
WPEInputMethodContext* bb10_wpe_display_ref_last_ime(WPEDisplay* display)
{
    if(!display || !G_TYPE_CHECK_INSTANCE_TYPE(display,bb10_wpe_display_get_type()))return NULL;
    return g_weak_ref_get(&((BB10WPEDisplay*)display)->last_ime);
}
int bb10_wpe_ime_update(WPEInputMethodContext* context,const char* text,unsigned cursor)
{return bb10_ime_update(context,text,cursor);}
gboolean bb10_wpe_ime_reclaim_focus(WPEInputMethodContext* context)
{return bb10_ime_reclaim_focus(context);}
int bb10_wpe_ime_retire_assumed_dead_process(WPEInputMethodContext* context,guint64 process)
{return bb10_ime_retire_assumed_dead_process(context,process);}
int bb10_wpe_ime_test_style(WPEInputMethodContext* context,unsigned style)
{return bb10_ime_test_style(context,style);}
guint64 bb10_wpe_ime_active_revision(WPEInputMethodContext* context)
{return bb10_ime_active_revision(context);}
gboolean bb10_wpe_ime_copy_active_identity(WPEInputMethodContext* context,guint64 revision,guint64* node,guint64* epoch,guint64* process,gchar* document,gsize size,guint32* pid,guint32* component,guint64* dispatch_epoch)
{return bb10_ime_copy_active_identity(context,revision,node,epoch,process,document,size,pid,component,dispatch_epoch);}
gboolean bb10_wpe_ime_note_synthesis(WPEInputMethodContext* context,guint64 revision)
{return bb10_ime_note_synthesis(context,revision);}
int bb10_wpe_ime_commit(WPEInputMethodContext* context,const char* text)
{return bb10_ime_commit(context,text);}
int bb10_wpe_ime_test_native_key(WPEInputMethodContext* context)
{return bb10_ime_test_native_key(context);}
int bb10_wpe_ime_test_native_alt(WPEInputMethodContext* context,int pressed)
{return bb10_ime_test_native_alt(context,pressed);}
int bb10_wpe_ime_test_native_modifier(WPEInputMethodContext* context,int pressed,unsigned cap,unsigned modifiers)
{return bb10_ime_test_native_modifier(context,pressed,cap,modifiers);}
int bb10_wpe_ime_test_physical_key(WPEInputMethodContext* context,int pressed,unsigned cap,unsigned symbol,unsigned qnx_modifiers,unsigned wpe_modifiers)
{return bb10_ime_test_physical_key(context,pressed,cap,symbol,qnx_modifiers,wpe_modifiers);}
int bb10_wpe_ime_test_fence_blocks(WPEInputMethodContext* context)
{return bb10_ime_test_fence_blocks(context);}
unsigned bb10_wpe_ime_native_key_callbacks(WPEInputMethodContext* context)
{return bb10_ime_native_key_callbacks(context);}
unsigned bb10_wpe_ime_native_key_match(WPEInputMethodContext* context)
{return bb10_ime_native_key_match(context);}
