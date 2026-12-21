#include "bb10-wpe-view.h"
#include <wpe/headless/wpe-headless.h>
#ifndef BB10_NO_DIRECT_IMF
#include "bb10-wpe-ime.inc"
#endif
#include "bb10-wpe-clipboard.h"

/* WPE display whose factory returns the QNX Screen view. */
typedef struct _BB10WPEDisplay { WPEDisplay parent; char* group; char* window_id; GWeakRef last_view,last_ime; WPEClipboard* clipboard; } BB10WPEDisplay;
typedef struct _BB10WPEDisplayClass { WPEDisplayClass parent; } BB10WPEDisplayClass;
G_DEFINE_TYPE(BB10WPEDisplay,bb10_wpe_display,WPE_TYPE_DISPLAY)
static gboolean connect_display(WPEDisplay* display,GError** error)
{ (void)display;(void)error;return TRUE; }
static WPEView* create_view(WPEDisplay* display)
{
    BB10WPEDisplay* self=(BB10WPEDisplay*)display;WPEView* view=self->window_id ? bb10_wpe_view_new_identified(display,self->group,self->window_id) : bb10_wpe_view_new(display,self->group);
    g_weak_ref_set(&self->last_view,view);
    return view;
}
static WPEToplevel* create_toplevel(WPEDisplay* display,guint max_views)
{
    (void)max_views;
    if(!((BB10WPEDisplay*)display)->window_id)return NULL;
    return WPE_TOPLEVEL(g_object_new(WPE_TYPE_TOPLEVEL_HEADLESS,"display",display,NULL));
}
#ifndef BB10_NO_DIRECT_IMF
static WPEInputMethodContext* create_input_method(WPEDisplay* display,WPEView* view)
{
    WPEInputMethodContext* context=bb10_ime_new(view);
    g_weak_ref_set(&((BB10WPEDisplay*)display)->last_ime,context);return context;
}
#endif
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
#ifndef BB10_NO_DIRECT_IMF
    WPE_DISPLAY_CLASS(klass)->create_input_method_context=create_input_method;
#endif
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
#ifdef BB10_NO_DIRECT_IMF
/* Without a factory WPE supplies its own empty context. Leave key delivery
 * to the Cascades editor or the existing Screen/WPE key path. */
gboolean bb10_wpe_ime_reclaim_focus(WPEInputMethodContext* context)
{(void)context;return FALSE;}
int bb10_wpe_ime_physical_key(WPEInputMethodContext* context,int pressed,unsigned cap,unsigned symbol,unsigned qnx_modifiers,unsigned wpe_modifiers)
{
    (void)context;(void)pressed;(void)cap;(void)symbol;(void)qnx_modifiers;(void)wpe_modifiers;
    return 0;
}
#else
gboolean bb10_wpe_ime_reclaim_focus(WPEInputMethodContext* context)
{return bb10_ime_reclaim_focus(context);}
int bb10_wpe_ime_physical_key(WPEInputMethodContext* context,int pressed,unsigned cap,unsigned symbol,unsigned qnx_modifiers,unsigned wpe_modifiers)
{return bb10_ime_physical_key(context,pressed,cap,symbol,qnx_modifiers,wpe_modifiers);}
#endif
