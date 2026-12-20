// Included inside namespace IPC. Trace only the UI thread and fixed-size metadata.
static bool bb10FrameQueueProfile()
{
    static const bool enabled = !!g_getenv("BB10_RESEARCH_LOOP_PROFILE");
    return enabled;
}

struct BB10QueuedFrame {
    const Decoder* decoder;
    gint64 queued;
    gint64 taken;
    size_t ahead;
    MessageName first;
};

static GMutex bb10FrameProfileLock;
static BB10QueuedFrame bb10QueuedFrames[32];
static unsigned bb10NextFrameSlot;

static void bb10FrameEnqueued(const Decoder& frame, size_t ahead, MessageName first)
{
    auto now = g_get_monotonic_time();
    g_mutex_lock(&bb10FrameProfileLock);
    bb10QueuedFrames[bb10NextFrameSlot++ % 32] = { &frame, now, 0, ahead, first };
    g_mutex_unlock(&bb10FrameProfileLock);
}

static void bb10FrameTaken(const Decoder& frame)
{
    auto now = g_get_monotonic_time();
    g_mutex_lock(&bb10FrameProfileLock);
    for (auto& slot : bb10QueuedFrames) {
        if (slot.decoder == &frame && !slot.taken)
            slot.taken = now;
    }
    g_mutex_unlock(&bb10FrameProfileLock);
}

struct BB10PriorCallback {
    MessageName name;
    gint64 begin;
    gint64 end;
};

// Written and read on the main thread only; nesting is recorded in completion order.
static BB10PriorCallback bb10PriorCallbacks[32];
static unsigned bb10CallbackCursor;

static void bb10ReportFrameQueue(const Decoder& frame, gint64 dispatch)
{
    BB10QueuedFrame sample { };
    g_mutex_lock(&bb10FrameProfileLock);
    for (auto& slot : bb10QueuedFrames) {
        if (slot.decoder == &frame) {
            if (slot.queued >= sample.queued)
                sample = slot;
            slot = { };
        }
    }
    g_mutex_unlock(&bb10FrameProfileLock);
    if (!sample.taken)
        return;
    char line[1024];
    int n = g_snprintf(line, sizeof(line),
        "FRAME_QUEUE pid=%d surface=%llu queued=%lld taken=%lld dispatch=%lld ahead=%zu first=%s prior=",
        getpid(), static_cast<unsigned long long>(frame.destinationID()), static_cast<long long>(sample.queued),
        static_cast<long long>(sample.taken), static_cast<long long>(dispatch), sample.ahead,
        sample.ahead ? description(sample.first).characters() : "-");
    if (sample.taken - sample.queued >= 16000) {
        for (unsigned i = 0; i < 32; ++i) {
            auto& c = bb10PriorCallbacks[(bb10CallbackCursor + i) % 32];
            if (!c.end || c.end < sample.queued || c.begin > sample.taken)
                continue;
            auto written = g_snprintf(line + n, sizeof(line) - n, "%s@%lld+%lld,",
                description(c.name).characters(), static_cast<long long>(c.begin - sample.queued),
                static_cast<long long>(c.end - c.begin));
            if (written < 0 || static_cast<size_t>(written + n + 1) >= sizeof(line))
                break;
            n += written;
        }
    }
    line[n++] = '\n';
    (void)write(STDOUT_FILENO, line, n);
}
