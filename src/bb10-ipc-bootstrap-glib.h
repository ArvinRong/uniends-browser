#ifndef BB10_IPC_BOOTSTRAP_GLIB_H
#define BB10_IPC_BOOTSTRAP_GLIB_H
#include "bb10-ipc-bootstrap.h"
#include <glib.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Caller owns bootstrap until the source is destroyed. */
GSource* bb10_ipc_bootstrap_glib_source_new(BB10IPCBootstrap* bootstrap);
gboolean bb10_ipc_bootstrap_glib_source_done(GSource* source);
gboolean bb10_ipc_bootstrap_glib_source_failed(GSource* source);
#ifdef __cplusplus
}
#endif
#endif
