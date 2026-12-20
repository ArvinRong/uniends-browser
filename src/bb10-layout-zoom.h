#ifndef BB10_LAYOUT_ZOOM_H
#define BB10_LAYOUT_ZOOM_H

/* Desktop width describes the layout at 100%, independent of the menu's
 * initial/reset value. Pinch changes only WebKit's visual magnification. */
enum {
    BB10_DESKTOP_CSS_WIDTH = 1536,
    BB10_DEFAULT_PAGE_ZOOM_PERCENT = 120
};

static inline double bb10_base_layout_scale(int desktop, int view_width)
{
    if (!desktop)
        return 1.0;
    if (view_width <= 0)
        view_width = 720;
    return (double)view_width / BB10_DESKTOP_CSS_WIDTH;
}

static inline double bb10_layout_zoom(int desktop, int view_width, int percent)
{
    return bb10_base_layout_scale(desktop, view_width) * percent / 100.0;
}

#endif
