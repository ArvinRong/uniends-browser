/* Included inside IPC namespace by ConnectionGLib.cpp for opt-in QNX
 * research. All transport state and sources are owned by connectionQueue. */
// Only the embedded UI process installs this callback. The host unregisters
// before destruction; it posts a Qt event and never dispatches IPC here.
struct BB10IPCWake {
    void (*callback)(void*) { nullptr };
    void* data { nullptr };
};

static GMutex bb10IPCWakeMutex;
static BB10IPCWake bb10FrameWake;
static BB10IPCWake bb10TouchReplyWake;
static std::atomic<bool> bb10OrderedInlineIPC { false };

extern "C" __attribute__((visibility("default"))) void bb10_research_set_ordered_inline_ipc(int enabled)
{
    bb10OrderedInlineIPC.store(enabled != 0, std::memory_order_relaxed);
}

static void bb10SetIPCWake(BB10IPCWake& target, void (*callback)(void*), void* data)
{
    g_mutex_lock(&bb10IPCWakeMutex);
    target = { callback, data };
    g_mutex_unlock(&bb10IPCWakeMutex);
}

extern "C" __attribute__((visibility("default"))) void bb10_research_set_frame_wake(void (*callback)(void*), void* data)
{
    bb10SetIPCWake(bb10FrameWake, callback, data);
}

extern "C" __attribute__((visibility("default"))) void bb10_research_set_touch_reply_wake(void (*callback)(void*), void* data)
{
    bb10SetIPCWake(bb10TouchReplyWake, callback, data);
}

void Connection::platformInitialize(Identifier&& identifier)
{
    GUniqueOutPtr<GError> error;
    m_socket = adoptGRef(g_socket_new_from_fd(identifier.handle.release(), &error.outPtr()));
    if (!m_socket)
        g_error("Failed to adopt QNX IPC socket: %s", error ? error->message : "unknown error");
    g_socket_set_blocking(m_socket.get(), FALSE);
    m_cancellable = adoptGRef(g_cancellable_new());
    m_readBuffer.reserveInitialCapacity(s_messageMaxSize);
    m_fileDescriptors.reserveInitialCapacity(s_attachmentMaxAmount);
}

void Connection::platformInvalidate()
{
    if (m_bb10BootstrapSource) {
        g_source_destroy(m_bb10BootstrapSource.get());
        m_bb10BootstrapSource = nullptr;
    }
    if (m_bb10TransportSource) {
        g_source_destroy(m_bb10TransportSource.get());
        m_bb10TransportSource = nullptr;
    }
    if (m_bb10Bootstrap) {
        bb10_ipc_bootstrap_free(m_bb10Bootstrap);
        m_bb10Bootstrap = nullptr;
    }
    if (m_bb10Transport) {
        bb10_ipc_transport_free(m_bb10Transport);
        m_bb10Transport = nullptr;
    }
    if (m_cancellable)
        g_cancellable_cancel(m_cancellable.get());
    if (m_socket)
        g_socket_close(m_socket.get(), nullptr);
    m_isConnected = false;
}

bool Connection::platformPrepareForOpen() { return true; }

void Connection::platformOpen()
{
    m_isConnected = true;
    m_connectionQueue->dispatch([protectedThis = Ref { *this }] {
        protectedThis->bb10BeginBootstrap();
    });
}

void Connection::bb10BeginBootstrap()
{
    if (!m_isConnected)
        return;
    int data = dup(g_socket_get_fd(m_socket.get()));
    if (data < 0 || !(m_bb10Bootstrap = bb10_ipc_bootstrap_new(data, m_isServer))) {
        connectionDidClose();
        return;
    }
    m_bb10BootstrapSource = adoptGRef(bb10_ipc_bootstrap_glib_source_new(m_bb10Bootstrap));
    if (!m_bb10BootstrapSource) {
        connectionDidClose();
        return;
    }
    ref();
    g_source_set_callback(m_bb10BootstrapSource.get(), [](gpointer data) -> gboolean {
        auto& connection = *static_cast<Connection*>(data);
        Ref protectedConnection { connection };
        return connection.bb10BootstrapReady();
    }, this, [](gpointer data) { static_cast<Connection*>(data)->deref(); });
    g_source_attach(m_bb10BootstrapSource.get(), m_connectionQueue->runLoop().mainContext());
}

gboolean Connection::bb10BootstrapReady()
{
    if (!m_isConnected || bb10_ipc_bootstrap_glib_source_failed(m_bb10BootstrapSource.get())) {
        if (m_isConnected)
            connectionDidClose();
        return G_SOURCE_REMOVE;
    }
    if (!bb10_ipc_bootstrap_glib_source_done(m_bb10BootstrapSource.get()))
        return G_SOURCE_CONTINUE;
    int data = -1, ack = -1;
    if (!bb10_ipc_bootstrap_take(m_bb10Bootstrap, &data, &ack)) {
        connectionDidClose();
        return G_SOURCE_REMOVE;
    }
    g_source_destroy(m_bb10BootstrapSource.get());
    m_bb10BootstrapSource = nullptr;
    bb10_ipc_bootstrap_free(m_bb10Bootstrap);
    m_bb10Bootstrap = nullptr;
    m_bb10Transport = bb10_ipc_transport_new(data, ack);
    if (!m_bb10Transport) {
        connectionDidClose();
        return G_SOURCE_REMOVE;
    }
    if (g_getenv("BB10_RESEARCH_SCROLL_TRACE"))
        bb10_ipc_transport_set_trace_clock(m_bb10Transport, []() -> int64_t { return g_get_monotonic_time(); });
    m_bb10TransportSource = adoptGRef(bb10_ipc_glib_source_new(m_bb10Transport));
    if (!m_bb10TransportSource) {
        connectionDidClose();
        return G_SOURCE_REMOVE;
    }
    ref();
    g_source_set_callback(m_bb10TransportSource.get(), [](gpointer data) -> gboolean {
        auto& connection = *static_cast<Connection*>(data);
        Ref protectedConnection { connection };
        return connection.bb10TransportReady();
    }, this, [](gpointer data) { static_cast<Connection*>(data)->deref(); });
    g_source_attach(m_bb10TransportSource.get(), m_connectionQueue->runLoop().mainContext());
    sendOutgoingMessages();
    return G_SOURCE_REMOVE;
}

gboolean Connection::bb10TransportReady()
{
    if (!m_isConnected || bb10_ipc_glib_source_failed(m_bb10TransportSource.get())) {
        if (m_isConnected)
            connectionDidClose();
        return G_SOURCE_REMOVE;
    }
    if (bb10_ipc_transport_take_send_done(m_bb10Transport)) {
        m_hasPendingOutputMessage = false;
        sendOutgoingMessages();
        if (!m_isConnected)
            return G_SOURCE_REMOVE;
    }
    unsigned char bytes[s_messageMaxSize];
    int descriptors[s_attachmentMaxAmount];
    unsigned size = 0, count = 0;
    while (bb10_ipc_transport_take_frame(m_bb10Transport, bytes, sizeof(bytes), &size, descriptors, s_attachmentMaxAmount, &count)) {
        m_readBuffer.shrink(0);
        m_readBuffer.grow(size);
        memcpy(m_readBuffer.mutableSpan().data(), bytes, size);
        m_fileDescriptors.shrink(0);
        for (unsigned i = 0; i < count; ++i)
            m_fileDescriptors.append(UnixFileDescriptor { descriptors[i], UnixFileDescriptor::Adopt });
        if (auto decoder = createMessageDecoder()) {
            if (decoder->messageName() == MessageName::EventDispatcher_TouchEventReply) {
                auto readTime = bb10_ipc_transport_last_read_us(m_bb10Transport);
                if (readTime)
                    g_printerr("SCROLL_TRACE stage=reply_read us=%" G_GINT64_FORMAT " reply=%" G_GUINT64_FORMAT "\n", static_cast<gint64>(readTime), static_cast<guint64>(decoder->destinationID()));
            }
            if (decoder->messageName() == MessageName::AcceleratedBackingStore_Frame) {
                if (auto readTime = bb10_ipc_transport_last_read_us(m_bb10Transport))
                    g_printerr("SCROLL_TRACE stage=frame_read us=%" G_GINT64_FORMAT " surface=%" G_GUINT64_FORMAT " decoded_us=%" G_GINT64_FORMAT " fds=%u\n",
                        static_cast<gint64>(readTime), static_cast<guint64>(decoder->destinationID()), g_get_monotonic_time(), count);
            }
            if (decoder->messageName() == MessageName::EventDispatcher_TouchEvent) {
                if (auto readTime = bb10_ipc_transport_last_read_us(m_bb10Transport))
                    g_printerr("SCROLL_TRACE stage=touch_read us=%" G_GINT64_FORMAT " pid=%d destination=%" G_GUINT64_FORMAT "\n",
                        static_cast<gint64>(readTime), getpid(), static_cast<guint64>(decoder->destinationID()));
            }
            if (decoder->messageName() == MessageName::AcceleratedSurface_FrameDone) {
                if (auto readTime = bb10_ipc_transport_last_read_us(m_bb10Transport))
                    g_printerr("SCROLL_TRACE stage=frame_ack_read us=%" G_GINT64_FORMAT " surface=%" G_GUINT64_FORMAT " pid=%d\n",
                        static_cast<gint64>(readTime), static_cast<guint64>(decoder->destinationID()), getpid());
            }
            static std::atomic<unsigned> traceCount { 0 };
            if (g_getenv("BB10_RESEARCH_IPC_TRACE") && traceCount.fetch_add(1, std::memory_order_relaxed) < 40)
                g_printerr("BB10 IPC decoded pid=%d message=%u bytes=%u fds=%u\n", getpid(), static_cast<unsigned>(decoder->messageName()), size, count);
            const auto message = decoder->messageName();
            const auto* wake = message == MessageName::EventDispatcher_TouchEventReply ? &bb10TouchReplyWake
                : message == MessageName::AcceleratedBackingStore_Frame ? &bb10FrameWake : nullptr;
            processIncomingMessage(makeUniqueRefFromNonNullUniquePtr(WTF::move(decoder)));
            if (wake) {
                g_mutex_lock(&bb10IPCWakeMutex);
                if (wake->callback)
                    wake->callback(wake->data);
                g_mutex_unlock(&bb10IPCWakeMutex);
            }
        } else {
            connectionDidClose();
            return G_SOURCE_REMOVE;
        }
        if (!m_isConnected)
            return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

bool Connection::platformCanSendOutgoingMessages() const
{
    return m_bb10Transport && !m_hasPendingOutputMessage;
}

bool Connection::sendOutgoingMessage(UniqueRef<Encoder>&& encoder)
{
    static const bool traceTouchReplies = g_getenv("BB10_RESEARCH_SCROLL_TRACE");
    if (traceTouchReplies && encoder->messageName() == MessageName::EventDispatcher_TouchEventReply) {
        bb10_ipc_transport_trace_write(m_bb10Transport, encoder->destinationID(), [](uint64_t id, int64_t time) {
            g_printerr("SCROLL_TRACE stage=reply_written us=%" G_GINT64_FORMAT " reply=%" G_GUINT64_FORMAT "\n", static_cast<gint64>(time), static_cast<guint64>(id));
        });
    }
    if (traceTouchReplies && encoder->messageName() == MessageName::AcceleratedBackingStore_Frame) {
        g_printerr("SCROLL_TRACE stage=frame_dequeue us=%" G_GINT64_FORMAT " surface=%" G_GUINT64_FORMAT " pid=%d\n",
            g_get_monotonic_time(), static_cast<guint64>(encoder->destinationID()), getpid());
        bb10_ipc_transport_trace_write(m_bb10Transport, encoder->destinationID(), [](uint64_t surface, int64_t time) {
            g_printerr("SCROLL_TRACE stage=frame_written us=%" G_GINT64_FORMAT " surface=%" G_GUINT64_FORMAT " pid=%d\n",
                static_cast<gint64>(time), static_cast<guint64>(surface), getpid());
        });
    }
    if (traceTouchReplies && encoder->messageName() == MessageName::EventDispatcher_TouchEvent) {
        g_printerr("SCROLL_TRACE stage=touch_dequeue us=%" G_GINT64_FORMAT " pid=%d destination=%" G_GUINT64_FORMAT "\n",
            g_get_monotonic_time(), getpid(), static_cast<guint64>(encoder->destinationID()));
        bb10_ipc_transport_trace_write(m_bb10Transport, encoder->destinationID(), [](uint64_t destination, int64_t time) {
            g_printerr("SCROLL_TRACE stage=touch_written us=%" G_GINT64_FORMAT " pid=%d destination=%" G_GUINT64_FORMAT "\n",
                static_cast<gint64>(time), getpid(), static_cast<guint64>(destination));
        });
    }
    if (traceTouchReplies && encoder->messageName() == MessageName::AcceleratedSurface_FrameDone) {
        g_printerr("SCROLL_TRACE stage=frame_ack_dequeue us=%" G_GINT64_FORMAT " surface=%" G_GUINT64_FORMAT "\n",
            g_get_monotonic_time(), static_cast<guint64>(encoder->destinationID()));
        bb10_ipc_transport_trace_write(m_bb10Transport, encoder->destinationID(), [](uint64_t surface, int64_t time) {
            g_printerr("SCROLL_TRACE stage=frame_ack_written us=%" G_GINT64_FORMAT " surface=%" G_GUINT64_FORMAT "\n",
                static_cast<gint64>(time), static_cast<guint64>(surface));
        });
    }
    UnixMessage outputMessage(encoder.get());
    if (outputMessage.attachments().size() > s_attachmentMaxAmount - 1)
        return false;
    size_t overhead = sizeof(MessageInfo) + outputMessage.attachments().size() * sizeof(AttachmentInfo);
    if (overhead > s_messageMaxSize)
        return false;
    if (outputMessage.bodySize() > s_messageMaxSize - overhead && !outputMessage.setBodyOutOfLine())
        return false;
    return sendOutputMessage(WTF::move(outputMessage));
}

bool Connection::sendOutputMessage(UnixMessage&& outputMessage)
{
    auto& info = outputMessage.messageInfo();
    const auto& attachments = outputMessage.attachments();
    size_t overhead = sizeof(MessageInfo) + attachments.size() * sizeof(AttachmentInfo);
    if (!m_bb10Transport || m_hasPendingOutputMessage || overhead > s_messageMaxSize || (!info.isBodyOutOfLine() && outputMessage.bodySize() > s_messageMaxSize - overhead)) {
        connectionDidClose();
        return false;
    }
    size_t length = overhead + (info.isBodyOutOfLine() ? 0 : outputMessage.bodySize());
    unsigned char bytes[s_messageMaxSize];
    int fds[s_attachmentMaxAmount];
    unsigned fdCount = 0;
    size_t offset = 0;
    memcpy(bytes + offset, &info, sizeof(info));
    offset += sizeof(info);
    for (const auto& attachment : attachments) {
        AttachmentInfo attachmentInfo;
        if (attachment)
            fds[fdCount++] = attachment.value();
        else
            attachmentInfo.setNull();
        memcpy(bytes + offset, &attachmentInfo, sizeof(attachmentInfo));
        offset += sizeof(attachmentInfo);
    }
    if (!info.isBodyOutOfLine() && outputMessage.bodySize()) {
        memcpy(bytes + offset, outputMessage.body().data(), outputMessage.bodySize());
        offset += outputMessage.bodySize();
    }
    // The UI process can opt in when launching matching bundled WebKit peers.
    // Preserve queue order for FrameDone, ReleaseBuffer and descriptor traffic.
    bool inlineFrame = !fdCount && !info.isBodyOutOfLine() && bb10OrderedInlineIPC.load(std::memory_order_relaxed);
    if (offset != length || !(inlineFrame
        ? bb10_ipc_transport_send_inline(m_bb10Transport, bytes, length)
        : bb10_ipc_transport_send(m_bb10Transport, bytes, length, fds, fdCount))) {
        connectionDidClose();
        return false;
    }
    m_hasPendingOutputMessage = true;
    return false;
}
