#include "bb10-wpe-view.h"
#include "bb10-screen-presenter.h"
#include <errno.h>

typedef struct _BB10WPEView BB10WPEView;
typedef struct _BB10WPEViewClass BB10WPEViewClass;
struct _BB10WPEView {
    WPEView parent;
    char* parent_group;
    char* window_id;
    char* output_group;
    gboolean native_frame;
    BB10ScreenPresenter* presenter;
    int width, height;
    WPEBuffer* pending;
    WPEBuffer* committed;
    GSource* frame_source;
    GArray* trace_rows;
    int trace_width;
    gboolean shutting_down;
    gboolean native_visible;
    gboolean dragging, wait_failed;
    GThread* display_thread;
    GAsyncQueue* display_queue;
};
struct _BB10WPEViewClass { WPEViewClass parent; };
G_DEFINE_TYPE(BB10WPEView, bb10_wpe_view, WPE_TYPE_VIEW)

typedef struct {
    GWeakRef view;
    GSource* source;
    gint64 received,posted;
    gint wait_status;
} FrameTask;
static void trace_posted_pixels(BB10WPEView*,const guint8*,gsize,int,int,gint64);
static gpointer display_waiter(gpointer data)
{
    BB10WPEView* view=data;
    for(;;){
        gpointer message=g_async_queue_pop(view->display_queue);
        if(message==view)break;
        FrameTask* task=message;
        int error=bb10_screen_presenter_wait(view->presenter)?errno:0;
        if(task->received)task->posted=g_get_monotonic_time();
        g_atomic_int_set(&task->wait_status,error?error:-1);
        g_source_set_ready_time(task->source,0);
    }
    return NULL;
}
static void ensure_display_waiter(BB10WPEView* view)
{
    if(view->display_thread || view->wait_failed || view->shutting_down)return;
    view->display_queue=g_async_queue_new();
    view->display_thread=g_thread_try_new("Screen frame wait",display_waiter,view,NULL);
    if(!view->display_thread){
        g_clear_pointer(&view->display_queue,g_async_queue_unref);
        view->wait_failed=TRUE;
    }
}
void bb10_wpe_view_set_dragging(WPEView* base,int dragging)
{
    if(!base || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type()))return;
    BB10WPEView* view=(BB10WPEView*)base;
    view->dragging=dragging!=0;
    if(dragging)ensure_display_waiter(view);
}
static void frame_task_free(gpointer data)
{
    FrameTask* task=data;g_weak_ref_clear(&task->view);g_free(task);
}
static void commit_pending_frame(BB10WPEView* view)
{
    WPEBuffer* previous=view->committed;view->committed=view->pending;view->pending=NULL;
    if(!view->shutting_down && previous)wpe_view_buffer_released(WPE_VIEW(view),previous);
    if(!view->shutting_down && view->committed) {
        WPEBuffer* current=g_object_ref(view->committed);
        wpe_view_buffer_rendered(WPE_VIEW(view),current);
        g_object_unref(current);
    }
    if(previous)g_object_unref(previous);
}

/* Called by AcceleratedBackingStore on the view thread after committing the
 * same buffer. Other render_buffer callers retain the deferred completion. */
void bb10_wpe_view_complete_native_frame(WPEView* base, WPEBuffer* buffer)
{
    if (!G_TYPE_CHECK_INSTANCE_TYPE(base, bb10_wpe_view_get_type()))
        return;
    BB10WPEView* view = (BB10WPEView*)base;
    if (!view->native_frame || !view->frame_source || view->pending != buffer || view->shutting_down)
        return;

    g_object_ref(view);
    GSource* source = view->frame_source;
    view->frame_source = NULL;
    g_source_destroy(source);
    g_source_unref(source);
    commit_pending_frame(view);
    g_object_unref(view);
}

static gboolean frame_completed(gpointer data)
{
    FrameTask* task=data;BB10WPEView* view=g_weak_ref_get(&task->view);
    if(!view)return G_SOURCE_REMOVE;
    int wait_status=g_atomic_int_get(&task->wait_status);
    if(wait_status>0){
        view->wait_failed=TRUE;
        g_warning("Screen display wait failed (%d), restoring synchronous posts",wait_status);
    }
    if(task->received && wait_status<=0 && view->pending && !view->native_frame){
        WPEBufferSHM* shared=WPE_BUFFER_SHM(view->pending);
        const guint8* bytes=g_bytes_get_data(wpe_buffer_shm_get_data(shared),NULL);
        g_printerr("SCROLL_TRACE stage=screen_post us=%" G_GINT64_FORMAT " begin_us=%" G_GINT64_FORMAT "\n",task->posted,task->received);
        trace_posted_pixels(view,bytes,wpe_buffer_shm_get_stride(shared),view->width,view->height,task->posted);
    }
    GSource* source=view->frame_source;view->frame_source=NULL;if(source)g_source_unref(source);
    commit_pending_frame(view);
    g_object_unref(view);return G_SOURCE_REMOVE;
}
/* Compare textured scanlines from successive posted frames. Return the
 * displacement of the content in screen pixels. Fixed bars are excluded.
 * Only summary numbers are logged and only in explicit scroll diagnostics. */
static void trace_posted_pixels(BB10WPEView* view,const guint8* data,gsize stride,int width,int height,gint64 posted)
{
    GArray* rows=g_array_sized_new(FALSE,FALSE,sizeof(guint32),height);
    g_array_set_size(rows,height);
    guint32* current=(guint32*)rows->data;
    for(int y=0;y<height;++y){
        const guint8* row=data+(gsize)y*stride;
        guint32 hash=2166136261u,first=0;
        gboolean varied=FALSE;
        for(int col=1;col<=24;++col){
            const guint8* p=row+4*(width*col/25);
            guint32 pixel=p[0]|(p[1]<<8)|(p[2]<<16);
            if(col==1)first=pixel;
            else if(pixel!=first)varied=TRUE;
            hash=(hash^pixel)*16777619u;
        }
        current[y]=varied?hash:0;
    }
    if(view->trace_rows && view->trace_width==width && (int)view->trace_rows->len==height){
        const guint32* previous=(const guint32*)view->trace_rows->data;
        const int limit=MIN(height/3,200);
        int scores[401]={0},anchors=0;
        for(int y=height/7+1;y<height-height/7;y+=4){
            if(!previous[y] || previous[y]==previous[y-1])continue;
            ++anchors;
            for(int shift=MAX(-limit,-y);shift<=MIN(limit,height-1-y);++shift){
                if(previous[y]==current[y+shift])++scores[shift+limit];
            }
        }
        int best=limit,second=0;
        for(int i=0;i<=2*limit;++i)if(scores[i]>scores[best])best=i;
        for(int i=0;i<=2*limit;++i)if(ABS(i-best)>1)second=MAX(second,scores[i]);
        g_printerr("SCROLL_TRACE stage=pixels us=%" G_GINT64_FORMAT " dy=%d matches=%d other=%d anchors=%d\n",
            posted,best-limit,scores[best],second,anchors);
    }
    if(view->trace_rows)g_array_unref(view->trace_rows);
    view->trace_rows=rows;
    view->trace_width=width;
}
static gboolean ensure_presenter(BB10WPEView* view,int width,int height,GError** error)
{
    if(view->presenter && (width!=view->width || height!=view->height)){
        const int resized=bb10_screen_presenter_set_viewport(view->presenter,width,height);
        if(!resized){
            if(g_getenv("BB10_RESEARCH_TOUCH_TRACE"))g_printerr("SCREEN_RESIZE reuse from=%dx%d to=%dx%d\n",
                view->width,view->height,width,height);
            view->width=width;view->height=height;
        }else if(errno!=ENOSPC){
            g_set_error(error,WPE_VIEW_ERROR,WPE_VIEW_ERROR_RENDER_FAILED,"Screen viewport update failed (%d)",errno);
            return FALSE;
        }
    }
    if(!view->presenter || width!=view->width || height!=view->height) {
        /* A stable ID must not identify two attached windows at once. */
        if(view->window_id && view->presenter){bb10_screen_presenter_destroy(view->presenter);view->presenter=NULL;}
        BB10ScreenPresenter* replacement=view->window_id ?
            bb10_screen_presenter_create_identified(width,height,view->parent_group,view->window_id) :
            bb10_screen_presenter_create(width,height,view->parent_group);
        if(!replacement){g_set_error(error,WPE_VIEW_ERROR,WPE_VIEW_ERROR_RENDER_FAILED,"Screen window creation failed (%d)",errno);return FALSE;}
        if(view->native_visible && bb10_screen_presenter_set_visible(replacement,1)) {
            int saved=errno;bb10_screen_presenter_destroy(replacement);
            g_set_error(error,WPE_VIEW_ERROR,WPE_VIEW_ERROR_RENDER_FAILED,"Screen window visibility failed (%d)",saved);return FALSE;
        }
        bb10_screen_presenter_destroy(view->presenter);view->presenter=replacement;view->width=width;view->height=height;
#ifdef __QNXNTO__
        g_clear_pointer(&view->output_group,g_free);
        if(view->window_id && g_getenv("BB10_GPU_OUTPUT") && !g_getenv("BB10_FORCE_SHM")) {
            char* group=g_uuid_string_random();
            if(!screen_create_window_group(bb10_screen_presenter_window(replacement),group))
                view->output_group=group;
            else {
                g_warning("Cannot create QNX output group (%d)",errno);
                g_free(group);
            }
        }
#endif
        if(g_getenv("BB10_RESEARCH_TOUCH_TRACE"))g_printerr("SCREEN_RESIZE new width=%d height=%d\n",width,height);
    }
    return TRUE;
}

int bb10_wpe_view_prepare_window(WPEView* base,int width,int height)
{
    if(!base || width<=0 || height<=0 || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type()))return 0;
    BB10WPEView* view=(BB10WPEView*)base;
    if(view->shutting_down || !view->window_id)return 0;
    if(view->presenter)return 1;
    if(!ensure_presenter(view,width,height,NULL))return 0;
#ifdef __QNXNTO__
    // Publish the empty, hidden window without starting a web navigation.
    return !bb10_screen_presenter_prime(view->presenter);
#else
    return 1;
#endif
}

static gboolean render_buffer(WPEView* base,WPEBuffer* buffer,const WPERectangle* damage,guint damage_count,GError** error)
{
    gboolean trace=g_getenv("BB10_RESEARCH_SCROLL_TRACE")!=NULL;
    gint64 received=trace?g_get_monotonic_time():0;
    (void)damage;(void)damage_count;BB10WPEView* view=(BB10WPEView*)base;
    if(view->shutting_down || view->pending || !WPE_IS_BUFFER_SHM(buffer) ||
       wpe_display_use_explicit_sync(wpe_view_get_display(base))) {
        g_set_error_literal(error,WPE_VIEW_ERROR,WPE_VIEW_ERROR_RENDER_FAILED,"Unsupported buffer or view state");return FALSE;
    }
    const gboolean native = g_object_get_data(G_OBJECT(buffer),"bb10-native-output") != NULL;
    WPEBufferSHM* shared=WPE_BUFFER_SHM(buffer);
    if(wpe_buffer_shm_get_format(shared)!=WPE_PIXEL_FORMAT_ARGB8888) {
        g_set_error_literal(error,WPE_VIEW_ERROR,WPE_VIEW_ERROR_RENDER_FAILED,"Unsupported pixel format");return FALSE;
    }
    int width=wpe_buffer_get_width(buffer),height=wpe_buffer_get_height(buffer);
    if(width<=0 || height<=0) {g_set_error_literal(error,WPE_VIEW_ERROR,WPE_VIEW_ERROR_RENDER_FAILED,"Invalid frame size");return FALSE;}
    if(!ensure_presenter(view,width,height,error))return FALSE;
    /* A page can begin painting before the first contact, and inertia
     * continues after release. Keep waiting for Screen off the UI thread
     * throughout the embedded view's software presentation path. */
    if(!native && view->window_id)ensure_display_waiter(view);
    gboolean worker=!native && (view->window_id || view->dragging) && view->display_thread && !view->wait_failed;
    int submitted=0;
    if(!native){
        gsize length=0;
        const guint8* bytes=g_bytes_get_data(wpe_buffer_shm_get_data(shared),&length);
        gsize stride=wpe_buffer_shm_get_stride(shared);
        submitted=worker?bb10_screen_presenter_submit(view->presenter,bytes,length,stride):
            bb10_screen_presenter_present(view->presenter,bytes,length,stride);
    }
    if(submitted) {
        g_set_error(error,WPE_VIEW_ERROR,WPE_VIEW_ERROR_RENDER_FAILED,"Screen frame presentation failed (%d)",errno);return FALSE;
    }
    view->native_frame=native;
#ifdef __QNXNTO__
    bb10_screen_presenter_native_frame(view->presenter,native ? g_object_get_data(G_OBJECT(buffer),"bb10-native-window") : NULL);
#endif
    view->pending=g_object_ref(buffer);
    view->frame_source=worker?g_timeout_source_new(G_MAXINT):g_idle_source_new();
    if(worker)g_source_set_ready_time(view->frame_source,-1);
    /* Defer notification until render_buffer returns, but do not use idle
     * priority: a continuously ready IPC source could otherwise starve the
     * notification and prevent WebKit from producing the next frame. */
    g_source_set_priority(view->frame_source,G_PRIORITY_DEFAULT);FrameTask* task=g_new0(FrameTask,1);
    task->received=received;
    task->source=view->frame_source;
    if(trace && !worker)task->posted=g_get_monotonic_time();
    g_weak_ref_init(&task->view,view);g_source_set_callback(view->frame_source,frame_completed,task,frame_task_free);
    g_source_attach(view->frame_source,g_main_context_get_thread_default());
    if(worker)g_async_queue_push(view->display_queue,task);
    return TRUE;
}
void bb10_wpe_view_shutdown(WPEView* base)
{
    if(!base || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type()))return;
    BB10WPEView* view=(BB10WPEView*)base;
    if(view->shutting_down)return;
    view->shutting_down=TRUE;
    if(view->display_thread){
        g_async_queue_push(view->display_queue,view);
        g_thread_join(view->display_thread);
        view->display_thread=NULL;
        g_clear_pointer(&view->display_queue,g_async_queue_unref);
    }
    if(view->frame_source){g_source_destroy(view->frame_source);g_source_unref(view->frame_source);view->frame_source=NULL;}
    g_clear_object(&view->pending);g_clear_object(&view->committed);
    g_clear_pointer(&view->trace_rows,g_array_unref);
    bb10_screen_presenter_destroy(view->presenter);view->presenter=NULL;
}
static void dispose(GObject* object)
{
    bb10_wpe_view_shutdown(WPE_VIEW(object));
    G_OBJECT_CLASS(bb10_wpe_view_parent_class)->dispose(object);
}
static void finalize(GObject* object)
{
    BB10WPEView* view=(BB10WPEView*)object;g_free(view->parent_group);g_free(view->window_id);g_free(view->output_group);
    G_OBJECT_CLASS(bb10_wpe_view_parent_class)->finalize(object);
}
static void bb10_wpe_view_class_init(BB10WPEViewClass* klass)
{
    GObjectClass* object=G_OBJECT_CLASS(klass);object->dispose=dispose;object->finalize=finalize;
    WPE_VIEW_CLASS(klass)->render_buffer=render_buffer;
}
static void bb10_wpe_view_init(BB10WPEView* view) { (void)view; }
WPEView* bb10_wpe_view_new(WPEDisplay* display,const char* parent_group)
{
    BB10WPEView* view=g_object_new(bb10_wpe_view_get_type(),"display",display,NULL);
    view->parent_group=g_strdup(parent_group);return WPE_VIEW(view);
}
WPEView* bb10_wpe_view_new_identified(WPEDisplay* display,const char* parent_group,const char* window_id)
{
    if(!parent_group || !*parent_group || !window_id || !*window_id)return NULL;
    BB10WPEView* view=(BB10WPEView*)bb10_wpe_view_new(display,parent_group);
    if(view)view->window_id=g_strdup(window_id);
    return WPE_VIEW(view);
}
int bb10_wpe_view_set_native_visible(WPEView* base,int visible)
{
    if(!base || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type()))return 0;
    BB10WPEView* view=(BB10WPEView*)base;
    if(view->shutting_down)return 0;
    if(view->presenter && bb10_screen_presenter_set_visible(view->presenter,visible))return 0;
    view->native_visible=!!visible;return 1;
}
int bb10_wpe_view_native_matches(WPEView* base,const char* group,const char* id)
{
    if(!base || !group || !id || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type()))return 0;
    BB10WPEView* view=(BB10WPEView*)base;
    return bb10_screen_presenter_matches_hidden(view->presenter,group,id);
}
int bb10_wpe_view_native_matches_size(WPEView* base,int width,int height)
{
    if(!base || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type()))return 0;
    return bb10_screen_presenter_matches_size(((BB10WPEView*)base)->presenter,width,height);
}
int bb10_wpe_view_native_sample(WPEView* base,unsigned char pixel[4],int* visible)
{
    if(!base || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type()))return 0;
    return bb10_screen_presenter_sample(((BB10WPEView*)base)->presenter,pixel,visible);
}
int bb10_wpe_view_frame_region(WPEView* base,int x,int y,int w,int h,
                               unsigned char* dst,int dst_stride,int* view_width,int* view_height)
{
    if(!base || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type()))return 0;
    BB10WPEView* view=(BB10WPEView*)base;
    if(view->shutting_down)return 0;
    return bb10_screen_presenter_read_region(view->presenter,x,y,w,h,dst,dst_stride,view_width,view_height);
}
int bb10_wpe_view_poll_screen_key(WPEView* base,int* flags,int* cap,int* symbol,int* modifiers,int* focused)
{
    return bb10_wpe_view_poll_screen_input(base,flags,cap,symbol,modifiers,focused,NULL);
}
int bb10_wpe_view_poll_screen_input(WPEView* base,int* flags,int* cap,int* symbol,int* modifiers,int* focused,BB10ScreenTouch* touch)
{
    if(!base || !flags || !cap || !symbol || !modifiers || !focused || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type())){errno=EINVAL;return -1;}
    BB10WPEView* view=(BB10WPEView*)base;if(view->shutting_down || !view->presenter)return 0;
    BB10ScreenKey key;
#ifdef __QNXNTO__
    int result=touch?bb10_screen_presenter_poll_input(view->presenter,&key,touch):
        bb10_screen_presenter_poll_key(view->presenter,&key);
#else
    (void)touch;
    int result=bb10_screen_presenter_poll_key(view->presenter,&key);
#endif
    if(result==1){*flags=key.flags;*cap=key.cap;*symbol=key.symbol;*modifiers=key.modifiers;*focused=key.focused;}
    return result;
}

const char* bb10_wpe_view_output_group(WPEView* base)
{
    if(!base || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type()))return "";
    BB10WPEView* view=(BB10WPEView*)base;
    return view->output_group ? view->output_group : "";
}

GBytes* bb10_wpe_view_capture_native(WPEView* base,int width,int height)
{
    if(!base || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type()))return NULL;
    BB10WPEView* view=(BB10WPEView*)base;
    if(!view->native_frame || width!=view->width || height!=view->height || width<=0 || height<=0 || width>G_MAXINT/4)return NULL;
    guint8* data=g_try_malloc_n(height,(gsize)width*4);
    if(!data)return NULL;
    if(!bb10_screen_presenter_read_region(view->presenter,0,0,width,height,data,width*4,NULL,NULL)){
        g_free(data);return NULL;
    }
    return g_bytes_new_take(data,(gsize)width*height*4);
}

GBytes* bb10_wpe_view_capture_thumbnail(WPEView* base,int side,gboolean* native)
{
    *native=FALSE;
#ifdef __QNXNTO__
    if(!base || !G_TYPE_CHECK_INSTANCE_TYPE(base,bb10_wpe_view_get_type()))return NULL;
    BB10WPEView* view=(BB10WPEView*)base;
    *native=view->native_frame;
    if(view->shutting_down || !*native || side<1 || side>512)return NULL;
    gsize size=(gsize)side*side*4;
    guint8* data=g_try_malloc(size);
    if(!data)return NULL;
    if(!bb10_screen_presenter_read_thumbnail(view->presenter,side,data)){
        g_free(data);
        return NULL;
    }
    return g_bytes_new_take(data,size);
#else
    (void)base;
    (void)side;
    return NULL;
#endif
}
