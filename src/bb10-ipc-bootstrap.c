#include "bb10-ipc-bootstrap.h"
#include <sys/socket.h>
#include <sys/uio.h>
#include <fcntl.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum State {SERVER_SEND,SERVER_WAIT,CLIENT_RECV,CLIENT_SEND,DONE,FAILED,TAKEN};
struct BB10IPCBootstrap {int data,ack,remote;enum State state;};
static int configure(int fd)
{
    int flags=fcntl(fd,F_GETFL);if(flags<0 || fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0)return 0;
    flags=fcntl(fd,F_GETFD);return flags>=0 && fcntl(fd,F_SETFD,flags|FD_CLOEXEC)>=0;
}
BB10IPCBootstrap* bb10_ipc_bootstrap_new(int data_fd,int is_server)
{
    if(data_fd<0)return NULL;
    if(!configure(data_fd)){close(data_fd);return NULL;}
    BB10IPCBootstrap* b=calloc(1,sizeof(*b));if(!b){close(data_fd);return NULL;}
    b->data=data_fd;b->ack=-1;b->remote=-1;b->state=is_server?SERVER_SEND:CLIENT_RECV;
    if(is_server){int pair[2];if(socketpair(AF_UNIX,SOCK_STREAM,0,pair)){bb10_ipc_bootstrap_free(b);return NULL;}
        b->ack=pair[0];b->remote=pair[1];if(!configure(b->ack) || !configure(b->remote)){bb10_ipc_bootstrap_free(b);return NULL;}}
    return b;
}
void bb10_ipc_bootstrap_free(BB10IPCBootstrap* b)
{
    if(!b)return;
    if(b->data>=0)close(b->data);
    if(b->ack>=0)close(b->ack);
    if(b->remote>=0)close(b->remote);
    free(b);
}
void bb10_ipc_bootstrap_interest(BB10IPCBootstrap* b,struct pollfd out[2])
{
    out[0].fd=b->data;out[0].events=0;out[0].revents=0;
    out[1].fd=b->ack;out[1].events=0;out[1].revents=0;
    if(b->state==SERVER_SEND)out[0].events=POLLOUT;
    if(b->state==CLIENT_RECV)out[0].events=POLLIN;
    if(b->state==SERVER_WAIT)out[1].events=POLLIN;
    if(b->state==CLIENT_SEND)out[1].events=POLLOUT;
}
static int retryable(void){return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR;}
int bb10_ipc_bootstrap_step(BB10IPCBootstrap* b)
{
    if(!b || b->state==FAILED || b->state==TAKEN)return -1;
    if(b->state==DONE)return 2;
    if(b->state==SERVER_SEND){
        char marker='C';struct iovec io={&marker,1};union {struct cmsghdr align;char data[256];} control;struct msghdr msg;
        memset(&control,0,sizeof(control));memset(&msg,0,sizeof(msg));msg.msg_iov=&io;msg.msg_iovlen=1;msg.msg_control=control.data;
        msg.msg_controllen=CMSG_SPACE(sizeof(int));struct cmsghdr* c=CMSG_FIRSTHDR(&msg);
        c->cmsg_level=SOL_SOCKET;c->cmsg_type=SCM_RIGHTS;c->cmsg_len=CMSG_LEN(sizeof(int));memcpy(CMSG_DATA(c),&b->remote,sizeof(int));
        ssize_t n=sendmsg(b->data,&msg,MSG_NOSIGNAL);if(n<0 && retryable())return 0;if(n!=1)goto fail;
        close(b->remote);b->remote=-1;b->state=SERVER_WAIT;return 1;
    }
    if(b->state==CLIENT_RECV){
        char marker=0;struct iovec io={&marker,1};union {struct cmsghdr align;char data[256];} control;struct msghdr msg;
        memset(&control,0,sizeof(control));memset(&msg,0,sizeof(msg));msg.msg_iov=&io;msg.msg_iovlen=1;msg.msg_control=control.data;msg.msg_controllen=sizeof(control.data);
        ssize_t n=recvmsg(b->data,&msg,0);if(n<0 && retryable())return 0;if(n<=0)goto fail;
        int received[48];unsigned count=0;int bad=(n!=1 || marker!='C' || (msg.msg_flags&MSG_CTRUNC));
        for(struct cmsghdr* c=CMSG_FIRSTHDR(&msg);c;c=CMSG_NXTHDR(&msg,c)){
            if(c->cmsg_level!=SOL_SOCKET || c->cmsg_type!=SCM_RIGHTS || c->cmsg_len<CMSG_LEN(0) || (c->cmsg_len-CMSG_LEN(0))%sizeof(int)){bad=1;continue;}
            unsigned nfds=(unsigned)((c->cmsg_len-CMSG_LEN(0))/sizeof(int));
            for(unsigned i=0;i<nfds;i++){int fd;memcpy(&fd,(char*)CMSG_DATA(c)+i*sizeof(int),sizeof(fd));if(count<48)received[count++]=fd;else {close(fd);bad=1;}}
        }
        if(count!=1)bad=1;
        if(!bad && !configure(received[0]))bad=1;
        if(bad){for(unsigned i=0;i<count;i++)close(received[i]);goto fail;}
        b->ack=received[0];b->state=CLIENT_SEND;return 1;
    }
    if(b->state==CLIENT_SEND){char ready='R';ssize_t n=send(b->ack,&ready,1,MSG_NOSIGNAL);
        if(n<0 && retryable())return 0;
        if(n!=1)goto fail;
        b->state=DONE;return 2;}
    if(b->state==SERVER_WAIT){char ready=0;ssize_t n=recv(b->ack,&ready,1,0);
        if(n<0 && retryable())return 0;
        if(n!=1 || ready!='R')goto fail;
        b->state=DONE;return 2;}
fail:b->state=FAILED;return -1;
}
int bb10_ipc_bootstrap_take(BB10IPCBootstrap* b,int* data_fd,int* ack_fd)
{
    if(!b || b->state!=DONE || !data_fd || !ack_fd)return 0;
    *data_fd=b->data;*ack_fd=b->ack;b->data=-1;b->ack=-1;b->state=TAKEN;return 1;
}
