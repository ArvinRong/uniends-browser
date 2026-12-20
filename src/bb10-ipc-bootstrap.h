#ifndef BB10_IPC_BOOTSTRAP_H
#define BB10_IPC_BOOTSTRAP_H
#include <poll.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Takes ownership of data_fd. Server sends one end of a new control socket;
 * client receives it. All operations are nonblocking. */
typedef struct BB10IPCBootstrap BB10IPCBootstrap;
BB10IPCBootstrap* bb10_ipc_bootstrap_new(int data_fd,int is_server);
void bb10_ipc_bootstrap_free(BB10IPCBootstrap* bootstrap);
void bb10_ipc_bootstrap_interest(BB10IPCBootstrap* bootstrap,struct pollfd out[2]);
/* -1 failure, 0 would block, 1 progress, 2 completed. */
int bb10_ipc_bootstrap_step(BB10IPCBootstrap* bootstrap);
/* After completion, transfer both sockets to the caller exactly once. */
int bb10_ipc_bootstrap_take(BB10IPCBootstrap* bootstrap,int* data_fd,int* ack_fd);
#ifdef __cplusplus
}
#endif
#endif
