#ifndef BB10_IPC_TRANSPORT_H
#define BB10_IPC_TRANSPORT_H
#include "bb10-ipc-wire.h"
#include <poll.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Single-threaded research transport. Takes ownership of two already connected
 * stream sockets; the owner must call step on one event-loop thread. */
typedef struct BB10IPCTransport BB10IPCTransport;
BB10IPCTransport* bb10_ipc_transport_new(int data_fd,int ack_fd);
void bb10_ipc_transport_free(BB10IPCTransport* t);
/* Duplicates fds and copies bytes. Only one outgoing frame may be pending. */
int bb10_ipc_transport_send(BB10IPCTransport* t,const void* data,unsigned size,const int* fds,unsigned count);
/* Both peers must support inline mode. Completion means all bytes were written
 * to the ordered stream. Descriptor-bearing frames still use the ack channel. */
int bb10_ipc_transport_send_inline(BB10IPCTransport* t,const void* data,unsigned size);
/* Fill two pollfd entries to drive step without blocking the event loop. */
void bb10_ipc_transport_interest(BB10IPCTransport* t,struct pollfd out[2]);
/* Performs nonblocking work; returns -1 on fatal error, 0 if idle, 1 on progress. */
int bb10_ipc_transport_step(BB10IPCTransport* t);
/* Optional monotonic timing on the connection queue. Mark only a tagged
 * reply before submitting its frame; reads are identified after decoding. */
void bb10_ipc_transport_set_trace_clock(BB10IPCTransport* t,int64_t (*now_us)(void));
void bb10_ipc_transport_trace_write(BB10IPCTransport* t,uint64_t id,void (*complete)(uint64_t,int64_t));
int64_t bb10_ipc_transport_last_read_us(const BB10IPCTransport* t);
int bb10_ipc_transport_take_send_done(BB10IPCTransport* t);
unsigned bb10_ipc_transport_data_write_would_block_count(const BB10IPCTransport* t);
/* Copies the payload and transfers descriptor ownership to the caller. */
int bb10_ipc_transport_take_frame(BB10IPCTransport* t,void* data,unsigned capacity,unsigned* size,int* fds,unsigned capacity_fds,unsigned* count);
#ifdef __cplusplus
}
#endif
#endif
