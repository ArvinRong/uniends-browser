#ifndef BB10_SCREEN_PRESENTER_H
#define BB10_SCREEN_PRESENTER_H
#include <screen/screen.h>
#include <stddef.h>
#include <stdint.h>

/* Research presenter for copied premultiplied ARGB8888 buffers (little-endian
 * BGRA bytes). The owner thread manages the buffers. A worker may wait for
 * a submitted update while the owner services input. Join it before teardown. */
typedef struct BB10ScreenPresenter BB10ScreenPresenter;
typedef struct { int flags,cap,symbol,modifiers,focused; } BB10ScreenKey;
typedef struct BB10ScreenTouch { unsigned phase,id; int x,y; long long timestamp; } BB10ScreenTouch;
BB10ScreenPresenter* bb10_screen_presenter_create(int width, int height, const char* parent_group);
/* The caller creates a ForeignWindowControl first and supplies its group and
 * stable window ID. The new child remains hidden until its host is ready. */
BB10ScreenPresenter* bb10_screen_presenter_create_identified(int width, int height, const char* parent_group, const char* window_id);
int bb10_screen_presenter_prime(BB10ScreenPresenter*);
int bb10_screen_presenter_set_visible(BB10ScreenPresenter*, int visible);
/* Changes the logical viewport in existing buffers. ENOSPC means new buffers are needed. */
int bb10_screen_presenter_set_viewport(BB10ScreenPresenter*, int width, int height);
int bb10_screen_presenter_present(BB10ScreenPresenter*, const uint8_t* bytes, size_t length, size_t stride);
int bb10_screen_presenter_submit(BB10ScreenPresenter*, const uint8_t* bytes, size_t length, size_t stride);
void bb10_screen_presenter_native_frame(BB10ScreenPresenter*,const char* window_name);
int bb10_screen_presenter_wait(BB10ScreenPresenter*);
screen_context_t bb10_screen_presenter_context(BB10ScreenPresenter*);
screen_window_t bb10_screen_presenter_window(BB10ScreenPresenter*);
/* Isolated diagnostic: drain at most one key from this owned context. */
int bb10_screen_presenter_poll_key(BB10ScreenPresenter*,BB10ScreenKey*);
int bb10_screen_presenter_poll_input(BB10ScreenPresenter*,BB10ScreenKey*,BB10ScreenTouch*);
int bb10_screen_presenter_matches_hidden(BB10ScreenPresenter*,const char* group,const char* window_id);
int bb10_screen_presenter_matches_size(BB10ScreenPresenter*,int width,int height);
int bb10_screen_presenter_sample(BB10ScreenPresenter*,unsigned char pixel[4],int* visible);
/* Copies a w*h premultiplied ARGB8888 rectangle at (x,y) of this window's
 * front buffer into dst (dst_stride bytes per row). Only this owned window is
 * read, never the display, and nothing leaves the process. Pixels outside the
 * window are left transparent so the caller always gets a full image. Returns
 * 1 on success; view_width/view_height receive the buffer size. */
int bb10_screen_presenter_read_region(BB10ScreenPresenter*,int x,int y,int w,int h,
                                      unsigned char* dst,int dst_stride,int* view_width,int* view_height);
int bb10_screen_presenter_read_thumbnail(BB10ScreenPresenter*,int side,uint8_t* pixels);
void bb10_screen_presenter_destroy(BB10ScreenPresenter*);
#endif
