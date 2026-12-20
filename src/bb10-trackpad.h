#ifndef BB10_TRACKPAD_H
#define BB10_TRACKPAD_H

/* Never give joystick ownership to the embedded page on touch-up.
 * NO_FOCUS windows also leave physical key delivery with Cascades. */
static inline int bb10_web_input_mask(int has_trackpad, int native_touch,
                                      int keyboard, int touch)
{
    return (has_trackpad ? 0 : keyboard) | (native_touch ? touch : 0);
}

enum BB10PadEditorCommand {
    PadInspect, PadLeft, PadRight, PadUp, PadDown, PadAnchor, PadFinish
};

/* Raw Screen and Cascades can both describe an input. A Begin, a focus
 * change or a zero-delta sample is not evidence that motion is flowing.
 * Deduplicate movement independently of the physical switch. */
typedef struct {
    int motionSource;
    long long lastMotion;
} BB10PadMotion;

static inline int bb10_pad_accept_motion(BB10PadMotion* route,int source,
                                        double dx,double dy,long long now)
{
    if (!dx && !dy)
        return 0;
    if (route->motionSource && route->motionSource!=source && now>=route->lastMotion &&
        now-route->lastMotion<24)
        return 0;
    route->motionSource=source;
    route->lastMotion=now;
    return 1;
}

/* Pixel coordinates in the WPE viewport, independent of CSS and pinch zoom. */
enum BB10PointerAction {
    BB10PointerEnter, BB10PointerMove, BB10PointerDown, BB10PointerUp,
    BB10PointerLeave, BB10PointerWheel, BB10PointerWheelEnd
};
typedef struct {
    double x, y;
    int positioned, pressed, scrolling, toolbarPress;
    double speed, previousX, previousY;
    long long sampleTime;
    double edgeTravel, edgeMs;
    int edgeAxis;
} BB10Trackpad;

static inline void bb10_pointer_reset_speed(BB10Trackpad* pad, long long now)
{
    pad->speed = pad->previousX = pad->previousY = 0;
    pad->sampleTime = now;
    pad->edgeTravel = pad->edgeMs = 0;
    pad->edgeAxis = 0;
}

/* Estimate speed in raw pixels/ms. Only smooth the scalar gain, never the
 * displacement: direction changes and stopping are effective immediately. */
static inline double bb10_pointer_gain(BB10Trackpad* pad, double x, double y, long long now)
{
    const long long elapsed = now - pad->sampleTime;
    const double ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    const double distance = ax > ay ? ax + 0.414 * ay : ay + 0.414 * ax;
    const int reverse = x * pad->previousX + y * pad->previousY < 0;
    const int restart = !pad->sampleTime || elapsed < 0 || elapsed > 75 || reverse;
    pad->sampleTime = now;
    pad->previousX = x;
    pad->previousY = y;
    if (restart || pad->pressed || pad->toolbarPress) {
        pad->speed = 0;
        return 1;
    }
    if (elapsed > 0) {
        const double instant = distance / (elapsed < 4 ? 4 : elapsed);
        const double weight = elapsed / (elapsed + 12.0);
        pad->speed += ((instant > 2 ? 2 : instant) - pad->speed) * weight;
    }
    if (pad->speed <= 0.20)
        return 1;
    if (pad->speed >= 1.10)
        return 2.6;
    const double t = (pad->speed - 0.20) / 0.90;
    return 1 + 1.6 * t * t * (3 - 2 * t);
}

static inline double bb10_clamp_pointer(double value, double maximum)
{
    return value < 0 ? 0 : value > maximum ? maximum : value;
}

static inline void bb10_pointer_bounds(BB10Trackpad* pad, int width, int height)
{
    if (!pad->positioned) {
        pad->x = (width - 1) * 0.5;
        pad->y = (height - 1) * 0.5;
        pad->positioned = 1;
    }
    pad->x = bb10_clamp_pointer(pad->x, width - 1);
    pad->y = bb10_clamp_pointer(pad->y, height - 1);
}

/* Consume only travel beyond the pointer boundary. WPE already scrolls
 * the magnified viewport, so do not apply the pinch factor a second time. */
static inline void bb10_pointer_move(BB10Trackpad* pad, int width, int height,
                                     double dx, double dy,
                                     double* scrollX, double* scrollY)
{
    const double x = pad->x + dx, y = pad->y + dy;
    *scrollX = *scrollY = 0;
    if (pad->toolbarPress)
        return;
    pad->x = bb10_clamp_pointer(x, width - 1);
    pad->y = bb10_clamp_pointer(y, height - 1);
    if (!pad->pressed) {
        *scrollX = x - pad->x;
        *scrollY = y - pad->y;
    }
}

/* A stroke on the small pad can be much shorter than the page. Use a
 * separate speed curve for the axis that actually crosses the edge.
 * Keep a short, weighted distance/time window. Samples in the same clock
 * tick contribute distance without inventing a new sampling interval. */
static inline double bb10_edge_gain(BB10Trackpad* pad, int axis, double distance,
                                    long long elapsed)
{
    if (axis != pad->edgeAxis || elapsed < 0 || elapsed > 75) {
        pad->edgeTravel = pad->edgeMs = 0;
        pad->edgeAxis = axis;
    }
    if (!pad->edgeMs) {
        pad->edgeMs = elapsed > 0 && elapsed <= 75 ? elapsed : 16;
    } else if (elapsed > 0) {
        const double keep = 24.0 / (24.0 + elapsed);
        pad->edgeTravel *= keep;
        pad->edgeMs = pad->edgeMs * keep + elapsed;
    }
    pad->edgeTravel += distance;
    const double speed = pad->edgeTravel / (pad->edgeMs < 4 ? 4 : pad->edgeMs);
    if (speed <= 0.16) return 1;
    if (speed <= 0.76) return 1 + (speed - 0.16) * 5;
    if (speed < 2.76) return 4 + (speed - 0.76) * 2;
    return 8;
}

/* Spend the pointer part of a crossing at pointer speed. Only the
 * remaining raw movement gets the edge gain, never both gains. */
static inline void bb10_trackpad_motion(BB10Trackpad* pad, int width, int height,
                                        double rawX, double rawY, long long sample,
                                        double* scrollX, double* scrollY)
{
    const long long elapsed = pad->sampleTime ? sample - pad->sampleTime : 0;
    const double gain = bb10_pointer_gain(pad, rawX, rawY, sample);
    bb10_pointer_move(pad, width, height, rawX * gain, rawY * gain, scrollX, scrollY);
    if (!*scrollX && !*scrollY) {
        pad->edgeAxis = 0;
        return;
    }
    const double ax = *scrollX < 0 ? -*scrollX : *scrollX;
    const double ay = *scrollY < 0 ? -*scrollY : *scrollY;
    const int axis = ax > ay ? (*scrollX < 0 ? -1 : 1) : (*scrollY < 0 ? -2 : 2);
    const double speedDelta = ax > ay ? rawX : rawY;
    const double factor = bb10_edge_gain(pad,axis,speedDelta<0?-speedDelta:speedDelta,elapsed) / gain;
    *scrollX *= factor;
    *scrollY *= factor;
}

/* A page press stays undecided until release, deliberate drag, or the
 * word lookup. Do not send a mouse click for a long text selection. */
typedef struct {
    long long started;
    unsigned serial, commit;
    double dx, dy;
    int prepared, released, onText;
} BB10PadPagePress;

enum BB10PagePressAction { PadWait, PadClick, PadDrag, PadLookup, PadSelectWord, PadDiscard };

static inline enum BB10PagePressAction bb10_pad_page_press(BB10PadPagePress* press,
    long long now, double dx, double dy, int release, int status)
{
    const long long held=now-press->started;
    press->released |= release;
    if (held < 500) {
        if (press->released) return PadClick;
        press->dx += dx;
        press->dy += dy;
        if (!press->onText && press->dx*press->dx + press->dy*press->dy >= 12*12)
            return PadDrag;
    }
    if (held >= 330 && !press->prepared) {
        press->prepared = 1;
        return PadLookup;
    }
    if (held < 500) return PadWait;
    if (status == 1) return PadSelectWord;
    if (status == 0 || held >= 1200) return PadDiscard;
    return PadWait;
}

/* Latch the recipient at press time. Do not click through to the toolbar
 * on release or steal a drag that started inside the page. */
static inline int bb10_pointer_press(BB10Trackpad* pad, int height)
{
    pad->toolbarPress = pad->y >= height - 1;
    pad->pressed = !pad->toolbarPress;
    return pad->toolbarPress;
}

#endif
