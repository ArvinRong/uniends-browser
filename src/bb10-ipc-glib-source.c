#include "bb10-ipc-glib-source.h"
typedef struct { GSource source;BB10IPCTransport* transport;GPollFD data,ack;gboolean failed; } BB10IPCSource;
static gboolean prepare(GSource* source,gint* timeout)
{
    BB10IPCSource* s=(BB10IPCSource*)source;struct pollfd fds[2];
    bb10_ipc_transport_interest(s->transport,fds);
    s->data.events=fds[0].events;s->ack.events=fds[1].events;*timeout=-1;return FALSE;
}
static gboolean check(GSource* source)
{
    BB10IPCSource* s=(BB10IPCSource*)source;
    return s->data.revents || s->ack.revents;
}
static gboolean dispatch(GSource* source,GSourceFunc callback,gpointer user)
{
    BB10IPCSource* s=(BB10IPCSource*)source;int result=0;
    for(int i=0;i<64;i++){result=bb10_ipc_transport_step(s->transport);if(result<=0)break;}
    if(result<0)s->failed=TRUE;
    gboolean failed=s->failed;
    if(callback && !callback(user))return G_SOURCE_REMOVE;
    /* The callback may destroy this source and its transport. */
    return failed ? G_SOURCE_REMOVE : G_SOURCE_CONTINUE;
}
static GSourceFuncs source_funcs={prepare,check,dispatch,NULL,NULL,NULL};
GSource* bb10_ipc_glib_source_new(BB10IPCTransport* transport)
{
    if(!transport)return NULL;
    GSource* source=g_source_new(&source_funcs,sizeof(BB10IPCSource));BB10IPCSource* s=(BB10IPCSource*)source;
    struct pollfd fds[2];bb10_ipc_transport_interest(transport,fds);s->transport=transport;
    s->data.fd=fds[0].fd;s->data.events=fds[0].events;s->data.revents=0;
    s->ack.fd=fds[1].fd;s->ack.events=fds[1].events;s->ack.revents=0;
    g_source_add_poll(source,&s->data);g_source_add_poll(source,&s->ack);return source;
}
gboolean bb10_ipc_glib_source_failed(GSource* source)
{return source && ((BB10IPCSource*)source)->failed;}
