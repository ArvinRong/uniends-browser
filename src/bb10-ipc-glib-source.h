#ifndef BB10_IPC_GLIB_SOURCE_H
#define BB10_IPC_GLIB_SOURCE_H
#include "bb10-ipc-transport.h"
#include <glib.h>
#ifdef __cplusplus
extern "C" {
#endif
/* The caller retains the transport until after destroying and unrefing source. */
GSource* bb10_ipc_glib_source_new(BB10IPCTransport* transport);
gboolean bb10_ipc_glib_source_failed(GSource* source);
#ifdef __cplusplus
}
#endif
#endif
