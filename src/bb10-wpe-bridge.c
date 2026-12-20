#include "bb10-wpe-view.h"
#include <stdint.h>

/* Research-only ABI: do not expose GObject pointers across runtime boundaries.
 * Creation, iteration, presentation and destruction belong to one thread. */
typedef struct { WPEDisplay* display; WPEView* view; unsigned rendered,released; } BB10ResearchBridge;
#define BB10_RESEARCH_API __attribute__((visibility("default")))
static void rendered(WPEView* view,WPEBuffer* buffer,gpointer user)
{ (void)view;(void)buffer;((BB10ResearchBridge*)user)->rendered++; }
static void released(WPEView* view,WPEBuffer* buffer,gpointer user)
{ (void)view;(void)buffer;((BB10ResearchBridge*)user)->released++; }

BB10_RESEARCH_API void* bb10_research_bridge_new(const char* group)
{
    GError* error=NULL;BB10ResearchBridge* b=g_new0(BB10ResearchBridge,1);
    b->display=bb10_wpe_display_new(group);
    if(!b->display || !wpe_display_connect(b->display,&error))goto failed;
    b->view=wpe_view_new(b->display);if(!b->view)goto failed;
    g_signal_connect(b->view,"buffer-rendered",G_CALLBACK(rendered),b);
    g_signal_connect(b->view,"buffer-released",G_CALLBACK(released),b);
    return b;
failed:
    g_clear_error(&error);g_clear_object(&b->display);g_free(b);return NULL;
}
BB10_RESEARCH_API int bb10_research_bridge_present(void* handle,const unsigned char* pixels,size_t length,int width,int height,unsigned stride)
{
    BB10ResearchBridge* b=handle;if(!b || !pixels || width<=0 || height<=0)return 0;
    GBytes* bytes=g_bytes_new(pixels,length);
    WPEBuffer* buffer=WPE_BUFFER(wpe_buffer_shm_new(b->display,width,height,WPE_PIXEL_FORMAT_ARGB8888,bytes,stride));
    g_bytes_unref(bytes);if(!buffer)return 0;
    GError* error=NULL;gboolean result=wpe_view_render_buffer(b->view,buffer,NULL,0,&error);
    g_clear_error(&error);g_object_unref(buffer);return result;
}
BB10_RESEARCH_API int bb10_research_bridge_iterate(void* handle)
{ return handle ? g_main_context_iteration(NULL,FALSE) : 0; }
BB10_RESEARCH_API unsigned bb10_research_bridge_rendered(void* handle)
{ return handle ? ((BB10ResearchBridge*)handle)->rendered : 0; }
BB10_RESEARCH_API unsigned bb10_research_bridge_released(void* handle)
{ return handle ? ((BB10ResearchBridge*)handle)->released : 0; }
BB10_RESEARCH_API void bb10_research_bridge_free(void* handle)
{
    BB10ResearchBridge* b=handle;if(!b)return;
    bb10_wpe_view_shutdown(b->view);g_object_unref(b->view);g_object_unref(b->display);g_free(b);
}
