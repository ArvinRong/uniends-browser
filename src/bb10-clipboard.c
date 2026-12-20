#include "bb10-clipboard.h"
#include <glib.h>
#include <stdlib.h>
#include <string.h>

static const char kPlain[]="text/plain";
static const char kPlainUtf8[]="text/plain;charset=utf-8";
static const char kHtml[]="text/html";
static const char kUrl[]="text/url";

void bb10_clipboard_init(BB10Clipboard* clipboard,const BB10ClipboardBackend* backend)
{
    if(!clipboard)return;
    memset(clipboard,0,sizeof(*clipboard));
    clipboard->backend=backend;
}

static int usable(const BB10Clipboard* clipboard)
{
    const BB10ClipboardBackend* b=clipboard ? clipboard->backend : NULL;
    return b && b->set && b->get && b->empty && b->present && b->write_time;
}

const char* bb10_clipboard_system_type(const char* format)
{
    if(!format)return NULL;
    if(!strcmp(format,kPlain) || !strcmp(format,kPlainUtf8))return kPlain;
    if(!strcmp(format,kHtml))return kHtml;
    return NULL;
}

static int valid_payload(const char* data,size_t length)
{
    return data && length>0 && length<=BB10_CLIPBOARD_MAX_BYTES && g_utf8_validate(data,(gssize)length,NULL);
}

int bb10_clipboard_publish(BB10Clipboard* clipboard,const char* text,size_t text_length,const char* html,size_t html_length,const char* url)
{
    if(!usable(clipboard) || !valid_payload(text,text_length))return 0;
    int with_html=html && html_length>0;
    if(with_html && !valid_payload(html,html_length))return 0;
    size_t url_length=url ? strlen(url) : 0;
    int with_url=url_length>0 && valid_payload(url,url_length);
    const BB10ClipboardBackend* b=clipboard->backend;
    /* Replace every format so another app's older HTML cannot pair with
     * this copy's text. */
    if(b->empty(b->context)<0)return 0;
    if(b->set(b->context,kPlain,(unsigned)text_length,text)<0)return 0;
    if(with_html && b->set(b->context,kHtml,(unsigned)html_length,html)<0)return 0;
    if(with_url && b->set(b->context,kUrl,(unsigned)url_length,url)<0)return 0;
    /* WebKit already holds this content locally; do not re-import it. */
    clipboard->seen_write_time=b->write_time(b->context);
    clipboard->has_seen=1;
    return 1;
}

int bb10_clipboard_poll_formats(BB10Clipboard* clipboard,const char** formats,int capacity)
{
    if(!usable(clipboard) || !formats || capacity<3)return -1;
    const BB10ClipboardBackend* b=clipboard->backend;
    uint64_t written=b->write_time(b->context);
    if(clipboard->has_seen && written==clipboard->seen_write_time)return -1;
    clipboard->seen_write_time=written;
    clipboard->has_seen=1;
    int count=0;
    if(b->present(b->context,kPlain)>0){formats[count++]=kPlain;formats[count++]=kPlainUtf8;}
    if(b->present(b->context,kHtml)>0)formats[count++]=kHtml;
    return count;
}

int bb10_clipboard_read(BB10Clipboard* clipboard,const char* format,char** data,size_t* length)
{
    if(data)*data=NULL;
    if(length)*length=0;
    const char* type=bb10_clipboard_system_type(format);
    if(!usable(clipboard) || !type || !data || !length)return 0;
    const BB10ClipboardBackend* b=clipboard->backend;
    char* buffer=NULL;
    int size=b->get(b->context,type,&buffer);
    if(size<=0 || !buffer){free(buffer);return 0;}
    size_t used=(size_t)size;
    /* Some writers count a terminating NUL. */
    while(used>0 && buffer[used-1]=='\0')--used;
    if(!valid_payload(buffer,used)){free(buffer);return 0;}
    char* copy=malloc(used+1);
    if(!copy){free(buffer);return 0;}
    memcpy(copy,buffer,used);copy[used]='\0';
    free(buffer);
    *data=copy;*length=used;
    return 1;
}
