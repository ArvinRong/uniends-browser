#include "bb10-screen-presenter.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include "bb10-loop-profile.h"

struct GPUChild { struct GPUChild* next; screen_window_t window; char name[80]; };
struct BB10ScreenPresenter { screen_context_t context; screen_window_t window; screen_event_t key_event; screen_window_t gpu_child; struct GPUChild* children; char wanted_child[80]; screen_pixmap_t capture; int native_frame,capture_width,capture_height; int width,height,buffer_width,buffer_height; int profile,async_experiment; unsigned samples; long long copy_us,post_us,post_max_us; };
static long long monotonic_us(void)
{struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (long long)t.tv_sec*1000000+t.tv_nsec/1000;}
void bb10_screen_presenter_destroy(BB10ScreenPresenter* p)
{
    if (!p) return;
    if (p->capture) screen_destroy_pixmap(p->capture);
    while (p->children) {
        struct GPUChild* child = p->children;
        p->children = child->next;
        screen_destroy_window(child->window);
        free(child);
    }
    if (p->key_event) screen_destroy_event(p->key_event);
    if (p->window) screen_destroy_window(p->window);
    if (p->context) screen_destroy_context(p->context);
    free(p);
}
static BB10ScreenPresenter* create_presenter(int width, int height, const char* group, const char* id)
{
    if (width <= 0 || height <= 0 || width > INT_MAX / 4 || (id && (!group || !*group || !*id || strlen(id)>INT_MAX))) { errno=EINVAL; return 0; }
    BB10ScreenPresenter* p=calloc(1,sizeof(*p)); if(!p) return 0;
    p->width=width;p->height=height;p->profile=getenv("BB10_RESEARCH_FRAME_PROFILE")!=NULL;p->async_experiment=getenv("BB10_RESEARCH_ASYNC_POST")!=NULL;
    int size[2]={width,height}, capacity[2]={width,height}, visible=0, format=SCREEN_FORMAT_RGBA8888, zorder=-5;
    int usage=SCREEN_USAGE_NATIVE|SCREEN_USAGE_READ|SCREEN_USAGE_WRITE;
    if(screen_create_context(&p->context,SCREEN_APPLICATION_CONTEXT) ||
       (group ? screen_create_window_type(&p->window,p->context,SCREEN_CHILD_WINDOW) : screen_create_window(&p->window,p->context)) ||
       (id && screen_set_window_property_iv(p->window,SCREEN_PROPERTY_ZORDER,&zorder)) ||
       (id && screen_set_window_property_cv(p->window,SCREEN_PROPERTY_ID_STRING,(int)strlen(id),id)) ||
       (group && screen_join_window_group(p->window,group))) {
        int error=errno; bb10_screen_presenter_destroy(p); errno=error; return 0;
    }
    if(id){
        /* The keyboard and address bar change the viewport inside this display.
         * Keep enough backing storage for the full display to keep the attached
         * window and both Screen buffers alive through those transitions. */
        screen_display_t display=0;
        int display_size[2]={0,0};
        if(!screen_get_window_property_pv(p->window,SCREEN_PROPERTY_DISPLAY,(void**)&display) && display &&
           !screen_get_display_property_iv(display,SCREEN_PROPERTY_SIZE,display_size)){
            if(display_size[0]>capacity[0] && display_size[0]<=4096)capacity[0]=display_size[0];
            if(display_size[1]>capacity[1] && display_size[1]<=4096)capacity[1]=display_size[1];
        }
    }
    p->buffer_width=capacity[0];p->buffer_height=capacity[1];
    if(screen_set_window_property_iv(p->window,SCREEN_PROPERTY_VISIBLE,&visible) ||
       screen_set_window_property_iv(p->window,SCREEN_PROPERTY_SIZE,size) ||
       screen_set_window_property_iv(p->window,SCREEN_PROPERTY_BUFFER_SIZE,capacity) ||
       screen_set_window_property_iv(p->window,SCREEN_PROPERTY_FORMAT,&format) ||
       screen_set_window_property_iv(p->window,SCREEN_PROPERTY_USAGE,&usage) ||
       screen_create_window_buffers(p->window,2) ||
       (id && screen_set_window_property_iv(p->window,SCREEN_PROPERTY_SOURCE_SIZE,size))) {
        int error=errno; bb10_screen_presenter_destroy(p); errno=error; return 0;
    }
    return p;
}
BB10ScreenPresenter* bb10_screen_presenter_create(int width, int height, const char* group)
{ return create_presenter(width,height,group,0); }
BB10ScreenPresenter* bb10_screen_presenter_create_identified(int width, int height, const char* group, const char* id)
{
    if(!id){errno=EINVAL;return 0;}
    return create_presenter(width,height,group,id);
}
int bb10_screen_presenter_prime(BB10ScreenPresenter* p)
{
    screen_buffer_t buffers[2];
    const int fill[]={SCREEN_BLIT_COLOR,(int)0xff202020,SCREEN_BLIT_END};
    const int rect[]={0,0,p->width,p->height};
    if(screen_get_window_property_pv(p->window,SCREEN_PROPERTY_RENDER_BUFFERS,(void**)buffers) ||
       screen_fill(p->context,buffers[0],fill))return -1;
    return screen_post_window(p->window,buffers[0],1,rect,0);
}
int bb10_screen_presenter_set_visible(BB10ScreenPresenter* p, int visible)
{
    if(!p) { errno=EINVAL; return -1; }
    visible=!!visible; return screen_set_window_property_iv(p->window,SCREEN_PROPERTY_VISIBLE,&visible);
}
int bb10_screen_presenter_set_viewport(BB10ScreenPresenter* p,int width,int height)
{
    if(!p || width<=0 || height<=0){errno=EINVAL;return -1;}
    if(width>p->buffer_width || height>p->buffer_height){errno=ENOSPC;return -1;}
    if(width==p->width && height==p->height)return 0;
    const int size[2]={width,height};
    if(screen_set_window_property_iv(p->window,SCREEN_PROPERTY_SOURCE_SIZE,size) ||
       screen_set_window_property_iv(p->window,SCREEN_PROPERTY_SIZE,size) ||
       // A native WebProcess frame does not post through the parent's context.
       // Submit the geometry here or its embedded window is clipped to the old viewport.
       screen_flush_context(p->context,0))return -1;
    p->width=width;p->height=height;
    return 0;
}
static int present(BB10ScreenPresenter* p, const uint8_t* bytes, size_t length, size_t stride,int flags)
{
    if(!p || !bytes) { errno=EINVAL; return -1; }
    size_t row=(size_t)p->width*4;
    if(stride<row || (size_t)(p->height-1) > (SIZE_MAX-row)/stride || length < (size_t)(p->height-1)*stride+row) { errno=EINVAL; return -1; }
    int count=0;
    if(screen_get_window_property_iv(p->window,SCREEN_PROPERTY_RENDER_BUFFER_COUNT,&count)) return -1;
    if(count<1 || count>2) { errno=EAGAIN; return -1; }
    screen_buffer_t buffers[2]={0,0};
    if(screen_get_window_property_pv(p->window,SCREEN_PROPERTY_RENDER_BUFFERS,(void**)buffers)) return -1;
    uint8_t* target=0; int target_stride=0;
    if(screen_get_buffer_property_pv(buffers[0],SCREEN_PROPERTY_POINTER,(void**)&target) ||
       screen_get_buffer_property_iv(buffers[0],SCREEN_PROPERTY_STRIDE,&target_stride)) return -1;
    if(!target || target_stride < 0 || (size_t)target_stride<row) { errno=EINVAL; return -1; }
    long long start=p->profile?monotonic_us():0;
    for(int y=0;y<p->height;y++) memcpy(target+(size_t)y*target_stride,bytes+(size_t)y*stride,row);
    long long copied=p->profile?monotonic_us():0;
    int rect[4]={0,0,p->width,p->height};
    /* Research-only comparison: async posting does not establish that WPE's
     * rendered notification coincides with actual display presentation. */
    int result=screen_post_window(p->window,buffers[0],1,rect,flags);
    if(p->profile){
        long long ended=monotonic_us(),copy=copied-start,post=ended-copied;
        if(copy>=0 && post>=0){p->copy_us+=copy;p->post_us+=post;if(post>p->post_max_us)p->post_max_us=post;++p->samples;}
        if(p->samples>=10){fprintf(stderr,"FRAME_PROFILE count=%u size=%dx%d copy_avg_us=%lld post_avg_us=%lld post_max_us=%lld\n",p->samples,p->width,p->height,p->copy_us/p->samples,p->post_us/p->samples,p->post_max_us);p->samples=0;p->copy_us=0;p->post_us=0;p->post_max_us=0;}
    }
    return result;
}
int bb10_screen_presenter_present(BB10ScreenPresenter* p,const uint8_t* bytes,size_t length,size_t stride)
{ return present(p,bytes,length,stride,p && p->async_experiment?0:SCREEN_WAIT_IDLE); }
int bb10_screen_presenter_submit(BB10ScreenPresenter* p,const uint8_t* bytes,size_t length,size_t stride)
{ return present(p,bytes,length,stride,0); }
int bb10_screen_presenter_wait(BB10ScreenPresenter* p)
{ return screen_flush_context(p->context,SCREEN_WAIT_IDLE); }
screen_context_t bb10_screen_presenter_context(BB10ScreenPresenter* p) { return p ? p->context : 0; }
screen_window_t bb10_screen_presenter_window(BB10ScreenPresenter* p) { return p ? p->window : 0; }
/* The group's CREATE event gives the parent its own local window handle.
 * Destroying that handle releases local state only. screen_ref_window()
 * requests control over a window after its owner dies and can return EPERM. */
static void select_gpu_child(BB10ScreenPresenter* p, screen_window_t next)
{
    if (p->gpu_child == next)
        return;
    int visible = 1, hidden = 0;
    if (next && screen_set_window_property_iv(next, SCREEN_PROPERTY_VISIBLE, &visible)) {
        perror("Screen show current page");
        return;
    }
    if (p->gpu_child && screen_set_window_property_iv(p->gpu_child, SCREEN_PROPERTY_VISIBLE, &hidden))
        perror("Screen hide previous page");
    screen_flush_context(p->context, SCREEN_WAIT_IDLE);
    p->gpu_child = next;
}

static void gpu_window_event(BB10ScreenPresenter* p,screen_event_t event,int type)
{
    screen_window_t child=NULL;
    if(type!=SCREEN_EVENT_CREATE && type!=SCREEN_EVENT_CLOSE)return;
    if(screen_get_event_property_pv(event,SCREEN_PROPERTY_WINDOW,(void**)&child) || !child || child==p->window)return;
    struct GPUChild** link = &p->children;
    while (*link && (*link)->window != child)
        link = &(*link)->next;
    if (type == SCREEN_EVENT_CLOSE) {
        if (*link) {
            struct GPUChild* previous = *link;
            *link = previous->next;
            if (p->gpu_child == child)
                p->gpu_child = NULL;
            screen_destroy_window(child);
            free(previous);
        }
        return;
    }
    char name[80] = {0};
    if (*link || screen_get_window_property_cv(child, SCREEN_PROPERTY_ID_STRING, sizeof(name), name)
        || strncmp(name, "wpe-page-", 9))
        return;
    struct GPUChild* entry = calloc(1, sizeof(*entry));
    if (!entry)
        return;
    memcpy(entry->name, name, sizeof(name));
    entry->window = child;
    *link = entry;
    if (!strcmp(name, p->wanted_child))
        select_gpu_child(p, child);
}

void bb10_screen_presenter_native_frame(BB10ScreenPresenter* p,const char* name)
{
    if (!p)
        return;
    p->native_frame = name != NULL;
    if (!name)
        name = "";
    if (!strcmp(name, p->wanted_child))
        return;
    snprintf(p->wanted_child, sizeof(p->wanted_child), "%s", name);
    for (struct GPUChild* child = p->children; child; child = child->next) {
        if (!strcmp(child->name, name)) {
            select_gpu_child(p, child->window);
            return;
        }
    }
    /* The frame IPC and Screen CREATE arrive on different queues. Keep the
     * displayed child until its replacement is ready. The parent buffer is
     * current only when a software frame has actually been posted. */
    if (!*name)
        select_gpu_child(p, NULL);
}

int bb10_screen_presenter_poll_key(BB10ScreenPresenter* p,BB10ScreenKey* key)
{
    return bb10_screen_presenter_poll_input(p,key,NULL);
}

int bb10_screen_presenter_poll_input(BB10ScreenPresenter* p,BB10ScreenKey* key,BB10ScreenTouch* touch)
{
    if(!p || !key){errno=EINVAL;return -1;}
    memset(key,0,sizeof(*key));
    if(!p->key_event && screen_create_event(&p->key_event))return -1;
    screen_event_t event=p->key_event;
    int result=0;
    /* This context belongs to the research child window. Bound the drain so a
     * stream of non-key notifications cannot starve WebKit's main loop. */
    for(int i=0;i<32;i++){
        int type=0;screen_window_t target=0;
        if(screen_get_event(p->context,event,0) || screen_get_event_property_iv(event,SCREEN_PROPERTY_TYPE,&type)){result=-1;break;}
        if(type==SCREEN_EVENT_NONE)break;
        gpu_window_event(p,event,type);
        const int isTouch=type==SCREEN_EVENT_MTOUCH_TOUCH || type==SCREEN_EVENT_MTOUCH_MOVE ||
                          type==SCREEN_EVENT_MTOUCH_RELEASE;
        if(type!=SCREEN_EVENT_KEYBOARD && (!touch || !isTouch))continue;
        if(screen_get_event_property_pv(event,SCREEN_PROPERTY_WINDOW,(void**)&target)){result=-1;break;}
        if(target!=p->window)continue;
        if(isTouch){
            int id=0,xy[2]={0,0};
            long long timestamp=0;
            if(screen_get_event_property_iv(event,SCREEN_PROPERTY_TOUCH_ID,&id) ||
               screen_get_event_property_iv(event,SCREEN_PROPERTY_SOURCE_POSITION,xy))continue;
            screen_get_event_property_llv(event,SCREEN_PROPERTY_TIMESTAMP,&timestamp);
            unsigned phase=type==SCREEN_EVENT_MTOUCH_TOUCH?0:type==SCREEN_EVENT_MTOUCH_MOVE?1:2;
            *touch=(BB10ScreenTouch){phase,id,xy[0],xy[1],timestamp};
            result=2;
            break;
        }
        if(screen_get_event_property_iv(event,SCREEN_PROPERTY_FLAGS,&key->flags) ||
           screen_get_event_property_iv(event,SCREEN_PROPERTY_KEY_CAP,&key->cap) ||
           screen_get_event_property_iv(event,SCREEN_PROPERTY_SYM,&key->symbol) ||
           screen_get_event_property_iv(event,SCREEN_PROPERTY_MODIFIERS,&key->modifiers) ||
           screen_get_window_property_iv(p->window,SCREEN_PROPERTY_FOCUS,&key->focused)){result=-1;break;}
        result=1;break;
    }
    return result;
}
int bb10_screen_presenter_matches_hidden(BB10ScreenPresenter* p,const char* group,const char* id)
{
    if(!p || !group || !id)return 0;
    char actual_group[256]={0},actual_id[256]={0};int visible=-1,zorder=0;
    return !screen_get_window_property_cv(p->window,SCREEN_PROPERTY_GROUP,sizeof(actual_group),actual_group)
        && !screen_get_window_property_cv(p->window,SCREEN_PROPERTY_ID_STRING,sizeof(actual_id),actual_id)
        && !screen_get_window_property_iv(p->window,SCREEN_PROPERTY_VISIBLE,&visible)
        && !screen_get_window_property_iv(p->window,SCREEN_PROPERTY_ZORDER,&zorder)
        && !strcmp(group,actual_group) && !strcmp(id,actual_id) && !visible && zorder==-5;
}
int bb10_screen_presenter_matches_size(BB10ScreenPresenter* p,int width,int height)
{
    if(!p || p->width!=width || p->height!=height)return 0;
    int size[2]={0,0};
    return !screen_get_window_property_iv(p->window,SCREEN_PROPERTY_SOURCE_SIZE,size)
        && size[0]==width && size[1]==height;
}
/* Reads only this owned Screen window's front buffer; never reads the display. */
int bb10_screen_presenter_sample(BB10ScreenPresenter* p,unsigned char pixel[4],int* visible)
{
    if(!p || !pixel || !visible || p->width<2 || p->height<2)return 0;
    if(p->native_frame){
        if(screen_get_window_property_iv(p->window,SCREEN_PROPERTY_VISIBLE,visible))return 0;
        return bb10_screen_presenter_read_region(p,p->width-2,p->height-2,1,1,pixel,4,NULL,NULL);
    }
    screen_buffer_t front=0;unsigned char* bytes=0;int stride=0;
    if(screen_get_window_property_iv(p->window,SCREEN_PROPERTY_VISIBLE,visible) ||
       screen_get_window_property_pv(p->window,SCREEN_PROPERTY_FRONT_BUFFER,(void**)&front) || !front ||
       screen_get_buffer_property_pv(front,SCREEN_PROPERTY_POINTER,(void**)&bytes) ||
       screen_get_buffer_property_iv(front,SCREEN_PROPERTY_STRIDE,&stride) || !bytes || stride<p->width*4)return 0;
    memcpy(pixel,bytes+(size_t)(p->height-2)*stride+(size_t)(p->width-2)*4,4);return 1;
}
/* Same front buffer, a rectangle of it: the selection magnifier needs the
 * pixels that are on screen right now, and asking WebKit for a snapshot would
 * be asynchronous (a loupe that lags the finger is worse than none). */
static int capture_gpu_window(BB10ScreenPresenter* p,screen_buffer_t* buffer)
{
    if(!p->gpu_child)return 0;
    if(!p->capture || p->capture_width!=p->width || p->capture_height!=p->height){
        if(p->capture){screen_destroy_pixmap(p->capture);p->capture=NULL;}
        int size[2]={p->width,p->height},format=SCREEN_FORMAT_RGBA8888,usage=SCREEN_USAGE_NATIVE|SCREEN_USAGE_READ;
        if(screen_create_pixmap(&p->capture,p->context))return 0;
        if(screen_set_pixmap_property_iv(p->capture,SCREEN_PROPERTY_FORMAT,&format) ||
           screen_set_pixmap_property_iv(p->capture,SCREEN_PROPERTY_USAGE,&usage) ||
           screen_set_pixmap_property_iv(p->capture,SCREEN_PROPERTY_BUFFER_SIZE,size) ||
           screen_create_pixmap_buffer(p->capture)){
            screen_destroy_pixmap(p->capture);p->capture=NULL;return 0;
        }
        p->capture_width=p->width;p->capture_height=p->height;
    }
    return !screen_get_pixmap_property_pv(p->capture,SCREEN_PROPERTY_RENDER_BUFFERS,(void**)buffer)
        && !screen_read_window(p->gpu_child,*buffer,0,NULL,0) && !screen_flush_context(p->context,SCREEN_WAIT_IDLE);
}

int bb10_screen_presenter_read_thumbnail(BB10ScreenPresenter* p,int side,uint8_t* pixels)
{
    if(!p||!p->gpu_child||side<=0||!pixels)return 0;
    const BB10LoopSample profile=bb10_loop_sample();
    const int dimensions[]={side,side};
    const int format=SCREEN_FORMAT_RGBA8888,usage=SCREEN_USAGE_NATIVE|SCREEN_USAGE_READ;
    const int crop=p->width<p->height?p->width:p->height;
    const int region[]={(p->width-crop)/2,0,crop,crop};
    screen_pixmap_t pixmap=NULL;
    screen_buffer_t buffer=NULL;
    int stride=0,ok=0;
    uint8_t* bytes=NULL;
    if(screen_create_pixmap(&pixmap,p->context) ||
       screen_set_pixmap_property_iv(pixmap,SCREEN_PROPERTY_FORMAT,&format) ||
       screen_set_pixmap_property_iv(pixmap,SCREEN_PROPERTY_USAGE,&usage) ||
       screen_set_pixmap_property_iv(pixmap,SCREEN_PROPERTY_BUFFER_SIZE,dimensions) ||
       screen_create_pixmap_buffer(pixmap) ||
       screen_get_pixmap_property_pv(pixmap,SCREEN_PROPERTY_RENDER_BUFFERS,(void**)&buffer) ||
       screen_read_window(p->gpu_child,buffer,1,region,0) ||
       screen_get_buffer_property_pv(buffer,SCREEN_PROPERTY_POINTER,(void**)&bytes) ||
       screen_get_buffer_property_iv(buffer,SCREEN_PROPERTY_STRIDE,&stride) ||
       !bytes||stride<side*4)goto done;
    for(int y=0;y<side;y++)
        memcpy(pixels+(size_t)y*side*4,bytes+(size_t)y*stride,(size_t)side*4);
    ok=1;
done:
    if(pixmap)screen_destroy_pixmap(pixmap);
    bb10_loop_report("screen_thumbnail",profile);
    return ok;
}

int bb10_screen_presenter_read_region(BB10ScreenPresenter* p,int x,int y,int w,int h,
                                      unsigned char* dst,int dst_stride,int* view_width,int* view_height)
{
    if(!p || !dst || w<=0 || h<=0 || dst_stride<w*4 || p->width<2 || p->height<2)return 0;
    screen_buffer_t front=0;unsigned char* bytes=0;int stride=0,visible=0;
    if(screen_get_window_property_iv(p->window,SCREEN_PROPERTY_VISIBLE,&visible) || !visible)return 0;
    if(p->native_frame){
        if(!capture_gpu_window(p,&front))return 0;
    }else if(screen_get_window_property_pv(p->window,SCREEN_PROPERTY_FRONT_BUFFER,(void**)&front))return 0;
    if(!front ||
       screen_get_buffer_property_pv(front,SCREEN_PROPERTY_POINTER,(void**)&bytes) ||
       screen_get_buffer_property_iv(front,SCREEN_PROPERTY_STRIDE,&stride) || !bytes || stride<p->width*4)return 0;
    if(view_width)*view_width=p->width;
    if(view_height)*view_height=p->height;
    memset(dst,0,(size_t)h*(size_t)dst_stride);
    int left=x<0?0:x,top=y<0?0:y;
    int right=(x+w)>p->width?p->width:(x+w),bottom=(y+h)>p->height?p->height:(y+h);
    if(right<=left || bottom<=top)return 1;
    size_t row_bytes=(size_t)(right-left)*4;
    for(int row=top;row<bottom;++row)
        memcpy(dst+(size_t)(row-y)*dst_stride+(size_t)(left-x)*4,
               bytes+(size_t)row*stride+(size_t)left*4,row_bytes);
    return 1;
}
