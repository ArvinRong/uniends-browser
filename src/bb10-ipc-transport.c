#include "bb10-ipc-transport.h"
#include <sys/socket.h>
#include <sys/uio.h>
#include <fcntl.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum TxState {TX_IDLE,TX_BYTES,TX_WAIT_PAYLOAD,TX_FDS,TX_WAIT_FDS};
enum RxState {RX_HEADER,RX_BODY,RX_FDS};
struct BB10IPCTransport {
    int data,ack,failed,send_done,frame_ready;unsigned data_write_would_block;
    enum TxState tx_state;enum RxState rx_state;
    BB10IPCFrameMode tx_mode, rx_mode;
    unsigned char tx[BB10_IPC_HEADER_SIZE+BB10_IPC_MAX_PAYLOAD],rx[BB10_IPC_HEADER_SIZE+BB10_IPC_MAX_PAYLOAD];
    unsigned tx_length,tx_offset,tx_count,tx_sent,tx_batch;
    unsigned rx_offset,rx_received;BB10IPCFrameInfo rx_info;
    int tx_fds[BB10_IPC_MAX_FDS],rx_fds[BB10_IPC_MAX_FDS];
    char pending_ack;int deliver_after_ack;
    int64_t (*trace_clock)(void);
    void (*trace_write_complete)(uint64_t,int64_t);
    uint64_t trace_write_id;
    int64_t last_read_us;
};
void bb10_ipc_transport_set_trace_clock(BB10IPCTransport* t,int64_t (*now_us)(void))
{t->trace_clock=now_us;}
void bb10_ipc_transport_trace_write(BB10IPCTransport* t,uint64_t id,void (*complete)(uint64_t,int64_t))
{t->trace_write_id=id;t->trace_write_complete=complete;}
int64_t bb10_ipc_transport_last_read_us(const BB10IPCTransport* t)
{return t->last_read_us;}
static void close_list(int* fds,unsigned count){for(unsigned i=0;i<count;i++)if(fds[i]>=0)close(fds[i]);}
static int nonblocking(int fd)
{
    int flags=fcntl(fd,F_GETFL);if(flags<0 || fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0)return 0;
    flags=fcntl(fd,F_GETFD);return flags>=0 && fcntl(fd,F_SETFD,flags|FD_CLOEXEC)>=0;
}
BB10IPCTransport* bb10_ipc_transport_new(int data_fd,int ack_fd)
{
    if(data_fd<0 || ack_fd<0 || data_fd==ack_fd){if(data_fd>=0)close(data_fd);if(ack_fd>=0 && ack_fd!=data_fd)close(ack_fd);return NULL;}
    if(!nonblocking(data_fd) || !nonblocking(ack_fd)){close(data_fd);close(ack_fd);return NULL;}
    BB10IPCTransport* t=calloc(1,sizeof(*t));if(!t){close(data_fd);close(ack_fd);return NULL;}
    t->data=data_fd;t->ack=ack_fd;t->rx_state=RX_HEADER;return t;
}
void bb10_ipc_transport_free(BB10IPCTransport* t)
{
    if(!t)return;
    close_list(t->tx_fds,t->tx_count);close_list(t->rx_fds,t->rx_received);
    close(t->data);close(t->ack);free(t);
}
static int send_frame(BB10IPCTransport* t,const void* data,unsigned size,const int* fds,unsigned count,BB10IPCFrameMode mode)
{
    if(!t || t->failed || t->tx_state!=TX_IDLE || t->send_done || !data || (count && !fds))return 0;
    BB10IPCFrameInfo info={size,count};if(!bb10_ipc_header_encode_mode(t->tx,info,mode))return 0;
    for(unsigned i=0;i<count;i++){
        int fd=dup(fds[i]);if(fd<0){close_list(t->tx_fds,i);t->tx_count=0;return 0;}
        int flags=fcntl(fd,F_GETFD);if(flags<0 || fcntl(fd,F_SETFD,flags|FD_CLOEXEC)<0){close(fd);close_list(t->tx_fds,i);t->tx_count=0;return 0;}
        t->tx_fds[i]=fd;
    }
    memcpy(t->tx+BB10_IPC_HEADER_SIZE,data,size);t->tx_length=BB10_IPC_HEADER_SIZE+size;
    t->tx_offset=0;t->tx_count=count;t->tx_sent=0;t->tx_batch=0;t->tx_state=TX_BYTES;
    t->tx_mode = mode;
    return 1;
}
int bb10_ipc_transport_send(BB10IPCTransport* t,const void* data,unsigned size,const int* fds,unsigned count)
{
    return send_frame(t, data, size, fds, count, BB10_IPC_ACKED);
}
int bb10_ipc_transport_send_inline(BB10IPCTransport* t,const void* data,unsigned size)
{
    return send_frame(t, data, size, NULL, 0, BB10_IPC_INLINE);
}
void bb10_ipc_transport_interest(BB10IPCTransport* t,struct pollfd out[2])
{
    out[0].fd=t->data;out[0].events=0;out[0].revents=0;out[1].fd=t->ack;out[1].events=0;out[1].revents=0;
    if(t->failed)return;
    if(!t->pending_ack && !t->frame_ready)out[0].events|=POLLIN;
    if(t->tx_state==TX_BYTES || t->tx_state==TX_FDS)out[0].events|=POLLOUT;
    /* Even when not waiting for an acknowledgement, notice a dead control
     * channel or an unexpected byte instead of silently retaining the peer. */
    out[1].events|=POLLIN;
    if(t->pending_ack)out[1].events|=POLLOUT;
}
static int would_block(void){return errno==EAGAIN || errno==EWOULDBLOCK;}
static int finish_send(BB10IPCTransport* t)
{close_list(t->tx_fds,t->tx_count);t->tx_count=0;t->tx_state=TX_IDLE;t->send_done=1;return 1;}
static int write_data(BB10IPCTransport* t)
{
    if(t->tx_state==TX_BYTES){
        ssize_t n=send(t->data,t->tx+t->tx_offset,t->tx_length-t->tx_offset,MSG_NOSIGNAL);
        if(n<0 && would_block()){t->data_write_would_block++;return 0;}
        if(n<0 && errno==EINTR)return 0;
        if(n<=0)return -1;
        t->tx_offset+=(unsigned)n;
        if(t->tx_offset==t->tx_length){
            if(t->trace_write_complete && t->trace_clock){
                t->trace_write_complete(t->trace_write_id,t->trace_clock());
                t->trace_write_complete=NULL;
            }
            if (t->tx_mode == BB10_IPC_INLINE)
                return finish_send(t);
            t->tx_state=TX_WAIT_PAYLOAD;
        }
        return 1;
    }
    if(t->tx_state==TX_FDS){
        unsigned n=bb10_ipc_next_batch(t->tx_count-t->tx_sent);unsigned char marker=(unsigned char)n;
        struct iovec io={&marker,1};union {struct cmsghdr align;char data[256];} control;struct msghdr msg;
        memset(&control,0,sizeof(control));memset(&msg,0,sizeof(msg));msg.msg_iov=&io;msg.msg_iovlen=1;
        msg.msg_control=control.data;msg.msg_controllen=CMSG_SPACE(n*sizeof(int));struct cmsghdr* c=CMSG_FIRSTHDR(&msg);
        c->cmsg_level=SOL_SOCKET;c->cmsg_type=SCM_RIGHTS;c->cmsg_len=CMSG_LEN(n*sizeof(int));memcpy(CMSG_DATA(c),t->tx_fds+t->tx_sent,n*sizeof(int));
        ssize_t sent=sendmsg(t->data,&msg,MSG_NOSIGNAL);
        if(sent<0 && would_block()){t->data_write_would_block++;return 0;}
        if(sent<0 && errno==EINTR)return 0;
        if(sent!=1)return -1;
        t->tx_batch=n;t->tx_state=TX_WAIT_FDS;return 1;
    }
    return 0;
}
static int read_ack(BB10IPCTransport* t)
{
    char ack;ssize_t n=recv(t->ack,&ack,1,0);if(n<0 && (would_block() || errno==EINTR))return 0;if(n!=1)return -1;
    if(t->tx_state!=TX_WAIT_PAYLOAD && t->tx_state!=TX_WAIT_FDS)return -1;
    if(t->tx_state==TX_WAIT_PAYLOAD){if(ack!='P')return -1;if(!t->tx_count)return finish_send(t);t->tx_state=TX_FDS;}
    else {if(ack!='F')return -1;t->tx_sent+=t->tx_batch;if(t->tx_sent==t->tx_count)return finish_send(t);t->tx_state=TX_FDS;}
    return 1;
}
static int write_ack(BB10IPCTransport* t)
{
    if(!t->pending_ack)return 0;
    ssize_t n=send(t->ack,&t->pending_ack,1,MSG_NOSIGNAL);
    if(n<0 && (would_block() || errno==EINTR))return 0;
    if(n!=1)return -1;
    t->pending_ack=0;if(t->deliver_after_ack){t->deliver_after_ack=0;t->frame_ready=1;}return 1;
}
static int read_data(BB10IPCTransport* t)
{
    if(t->pending_ack || t->frame_ready)return 0;
    unsigned char marker=0;unsigned char* target;size_t want;
    if(t->rx_state==RX_HEADER){target=t->rx+t->rx_offset;want=BB10_IPC_HEADER_SIZE-t->rx_offset;}
    else if(t->rx_state==RX_BODY){target=t->rx+BB10_IPC_HEADER_SIZE+t->rx_offset;want=t->rx_info.length-t->rx_offset;}
    else {target=&marker;want=1;}
    struct iovec io={target,want};union {struct cmsghdr align;char data[2048];} control;struct msghdr msg;
    memset(&control,0,sizeof(control));memset(&msg,0,sizeof(msg));msg.msg_iov=&io;msg.msg_iovlen=1;msg.msg_control=control.data;msg.msg_controllen=sizeof(control.data);
    ssize_t n=recvmsg(t->data,&msg,0);if(n<0 && (would_block() || errno==EINTR))return 0;if(n<=0 || (size_t)n>want)return -1;
    int received[BB10_IPC_MAX_FDS];unsigned received_count=0;int invalid=(msg.msg_flags&MSG_CTRUNC)!=0;
    for(struct cmsghdr* c=CMSG_FIRSTHDR(&msg);c;c=CMSG_NXTHDR(&msg,c)){
        if(c->cmsg_level!=SOL_SOCKET || c->cmsg_type!=SCM_RIGHTS || c->cmsg_len<CMSG_LEN(0) || (c->cmsg_len-CMSG_LEN(0))%sizeof(int)){invalid=1;continue;}
        unsigned count=(unsigned)((c->cmsg_len-CMSG_LEN(0))/sizeof(int));
        for(unsigned i=0;i<count;i++){int fd;memcpy(&fd,(char*)CMSG_DATA(c)+i*sizeof(int),sizeof(fd));
            if(received_count<BB10_IPC_MAX_FDS)received[received_count++]=fd;else {close(fd);invalid=1;}}
    }
    if(t->rx_state!=RX_FDS && received_count)invalid=1;
    if(t->rx_state==RX_FDS){unsigned expected=bb10_ipc_next_batch(t->rx_info.fd_count-t->rx_received);
        if(marker!=expected || received_count!=expected)invalid=1;
        for(unsigned i=0;i<received_count && !invalid;i++){int flags=fcntl(received[i],F_GETFD);if(flags<0 || fcntl(received[i],F_SETFD,flags|FD_CLOEXEC)<0)invalid=1;}
    }
    if(invalid){close_list(received,received_count);return -1;}
    if(t->rx_state==RX_HEADER){t->rx_offset+=(unsigned)n;if(t->rx_offset==BB10_IPC_HEADER_SIZE){
        if(!bb10_ipc_header_decode_mode(t->rx,&t->rx_info,&t->rx_mode))return -1;
        t->rx_offset=0;t->rx_state=RX_BODY;}}
    else if(t->rx_state==RX_BODY){t->rx_offset+=(unsigned)n;if(t->rx_offset==t->rx_info.length){
        if(t->trace_clock)t->last_read_us=t->trace_clock();
        t->rx_offset = 0;
        if (t->rx_mode == BB10_IPC_INLINE)
            t->frame_ready = 1;
        else {
            t->pending_ack = 'P';
            if (t->rx_info.fd_count)
                t->rx_state = RX_FDS;
            else
                t->deliver_after_ack = 1;
        }
    }}
    else {memcpy(t->rx_fds+t->rx_received,received,received_count*sizeof(int));t->rx_received+=received_count;
        t->pending_ack='F';if(t->rx_received==t->rx_info.fd_count)t->deliver_after_ack=1;}
    return 1;
}
int bb10_ipc_transport_step(BB10IPCTransport* t)
{
    if(!t || t->failed)return -1;
    int progress=0,result;
    result=write_ack(t);if(result<0)goto fail;progress|=result;
    result=read_ack(t);if(result<0)goto fail;progress|=result;
    result=read_data(t);if(result<0)goto fail;progress|=result;
    result=write_data(t);if(result<0)goto fail;progress|=result;
    return progress;
fail:t->failed=1;return -1;
}
int bb10_ipc_transport_take_send_done(BB10IPCTransport* t)
{if(!t || !t->send_done)return 0;t->send_done=0;return 1;}
unsigned bb10_ipc_transport_data_write_would_block_count(const BB10IPCTransport* t)
{return t ? t->data_write_would_block : 0;}
int bb10_ipc_transport_take_frame(BB10IPCTransport* t,void* data,unsigned capacity,unsigned* size,int* fds,unsigned capacity_fds,unsigned* count)
{
    if(!t || !t->frame_ready || !data || !size || !count || capacity<t->rx_info.length || capacity_fds<t->rx_received || (t->rx_received && !fds))return 0;
    memcpy(data,t->rx+BB10_IPC_HEADER_SIZE,t->rx_info.length);
    if(t->rx_received)memcpy(fds,t->rx_fds,t->rx_received*sizeof(int));
    *size=t->rx_info.length;*count=t->rx_received;t->rx_received=0;t->rx_state=RX_HEADER;t->rx_offset=0;t->frame_ready=0;return 1;
}
