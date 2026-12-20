#include "bb10-ipc-wire.h"
#include <string.h>

/* Fixed byte order, no struct padding or host-endian fields on the wire. */
static void put32(unsigned char* p,uint32_t x)
{p[0]=(unsigned char)(x>>24);p[1]=(unsigned char)(x>>16);p[2]=(unsigned char)(x>>8);p[3]=(unsigned char)x;}
static uint32_t get32(const unsigned char* p)
{return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static int valid_frame(BB10IPCFrameInfo frame, uint32_t mode)
{
    return frame.length && frame.length <= BB10_IPC_MAX_PAYLOAD
        && frame.fd_count <= BB10_IPC_MAX_FDS
        && (mode == BB10_IPC_ACKED || (mode == BB10_IPC_INLINE && !frame.fd_count));
}

int bb10_ipc_header_encode_mode(unsigned char out[BB10_IPC_HEADER_SIZE], BB10IPCFrameInfo frame, BB10IPCFrameMode mode)
{
    if (!out || !valid_frame(frame, mode))
        return 0;
    memcpy(out, "B10I", 4);
    put32(out + 4, mode);
    put32(out + 8, frame.length);
    put32(out + 12, frame.fd_count);
    return 1;
}

int bb10_ipc_header_decode_mode(const unsigned char in[BB10_IPC_HEADER_SIZE], BB10IPCFrameInfo* result, BB10IPCFrameMode* mode)
{
    if (!in || !result || !mode || memcmp(in, "B10I", 4))
        return 0;
    uint32_t version = get32(in + 4);
    BB10IPCFrameInfo frame = { get32(in + 8), get32(in + 12) };
    if (!valid_frame(frame, version))
        return 0;
    *result = frame;
    *mode = (BB10IPCFrameMode)version;
    return 1;
}

int bb10_ipc_header_encode(unsigned char out[BB10_IPC_HEADER_SIZE], BB10IPCFrameInfo frame)
{
    return bb10_ipc_header_encode_mode(out, frame, BB10_IPC_ACKED);
}

int bb10_ipc_header_decode(const unsigned char in[BB10_IPC_HEADER_SIZE], BB10IPCFrameInfo* result)
{
    BB10IPCFrameInfo frame;
    BB10IPCFrameMode mode;
    if (!result || !bb10_ipc_header_decode_mode(in, &frame, &mode) || mode != BB10_IPC_ACKED)
        return 0;
    *result = frame;
    return 1;
}
unsigned bb10_ipc_next_batch(unsigned remaining)
{return remaining>BB10_IPC_FD_BATCH ? BB10_IPC_FD_BATCH : remaining;}
