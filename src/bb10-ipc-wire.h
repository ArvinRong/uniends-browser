#ifndef BB10_IPC_WIRE_H
#define BB10_IPC_WIRE_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Research framing for one prospective WebKit packet; descriptor batching and
 * acknowledgements are transport responsibilities and are not implemented here. */
enum { BB10_IPC_HEADER_SIZE=16, BB10_IPC_MAX_PAYLOAD=4096, BB10_IPC_MAX_FDS=254, BB10_IPC_FD_BATCH=16 };
typedef struct { uint32_t length, fd_count; } BB10IPCFrameInfo;
typedef enum { BB10_IPC_ACKED = 1, BB10_IPC_INLINE = 2 } BB10IPCFrameMode;
int bb10_ipc_header_encode_mode(unsigned char out[BB10_IPC_HEADER_SIZE],BB10IPCFrameInfo frame,BB10IPCFrameMode mode);
int bb10_ipc_header_decode_mode(const unsigned char in[BB10_IPC_HEADER_SIZE],BB10IPCFrameInfo* frame,BB10IPCFrameMode* mode);
int bb10_ipc_header_encode(unsigned char out[BB10_IPC_HEADER_SIZE],BB10IPCFrameInfo frame);
int bb10_ipc_header_decode(const unsigned char in[BB10_IPC_HEADER_SIZE],BB10IPCFrameInfo* frame);
unsigned bb10_ipc_next_batch(unsigned remaining);
#ifdef __cplusplus
}
#endif
#endif
