#include "bb10-ipc-bootstrap-glib.h"
typedef struct {GSource source;BB10IPCBootstrap* bootstrap;GPollFD data,ack;gboolean ack_registered,done,failed;} BootstrapSource;
static void update_poll(GSource* source)
{
    BootstrapSource* s=(BootstrapSource*)source;struct pollfd fds[2];bb10_ipc_bootstrap_interest(s->bootstrap,fds);
    s->data.events=fds[0].events;
    if(s->ack_registered && s->ack.fd!=fds[1].fd){g_source_remove_poll(source,&s->ack);s->ack_registered=FALSE;s->ack.revents=0;}
    s->ack.fd=fds[1].fd;s->ack.events=fds[1].events;
    if(!s->ack_registered && s->ack.fd>=0){g_source_add_poll(source,&s->ack);s->ack_registered=TRUE;}
}
static gboolean prepare(GSource* source,gint* timeout)
{(void)source;*timeout=-1;return FALSE;}
static gboolean check(GSource* source)
{BootstrapSource* s=(BootstrapSource*)source;return s->data.revents || (s->ack_registered && s->ack.revents);}
static gboolean dispatch(GSource* source,GSourceFunc callback,gpointer user)
{
    BootstrapSource* s=(BootstrapSource*)source;int result=0;
    for(int i=0;i<8;i++){result=bb10_ipc_bootstrap_step(s->bootstrap);if(result<=0 || result==2)break;}
    if(result<0)s->failed=TRUE;
    if(result==2)s->done=TRUE;
    gboolean terminal=s->failed || s->done;
    if(!terminal)update_poll(source);
    if(callback && !callback(user))return G_SOURCE_REMOVE;
    return terminal ? G_SOURCE_REMOVE : G_SOURCE_CONTINUE;
}
static GSourceFuncs funcs={prepare,check,dispatch,NULL,NULL,NULL};
GSource* bb10_ipc_bootstrap_glib_source_new(BB10IPCBootstrap* bootstrap)
{
    if(!bootstrap)return NULL;
    GSource* source=g_source_new(&funcs,sizeof(BootstrapSource));BootstrapSource* s=(BootstrapSource*)source;
    struct pollfd fds[2];bb10_ipc_bootstrap_interest(bootstrap,fds);s->bootstrap=bootstrap;
    s->data.fd=fds[0].fd;s->data.events=fds[0].events;s->data.revents=0;g_source_add_poll(source,&s->data);
    s->ack.fd=-1;update_poll(source);return source;
}
gboolean bb10_ipc_bootstrap_glib_source_done(GSource* source)
{return source && ((BootstrapSource*)source)->done;}
gboolean bb10_ipc_bootstrap_glib_source_failed(GSource* source)
{return source && ((BootstrapSource*)source)->failed;}
