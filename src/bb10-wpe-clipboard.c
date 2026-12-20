#include "bb10-wpe-clipboard.h"
#include "bb10-clipboard.h"
#include <clipboard/clipboard.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* libclipboard adapter: see the backend contract in bb10-clipboard.h. */
static int system_set(void* context,const char* type,unsigned size,const char* buffer)
{(void)context;return set_clipboard_data(type,size,buffer);}
static int system_get(void* context,const char* type,char** buffer)
{
    (void)context;*buffer=NULL;
    unsigned size=get_clipboard_data(type,buffer);
    if(size==(unsigned)-1 || size>INT_MAX){free(*buffer);*buffer=NULL;return -1;}
    return (int)size;
}
static int system_empty(void* context){(void)context;return empty_clipboard();}
static int system_present(void* context,const char* type){(void)context;return is_clipboard_format_present(type)==0 ? 1 : 0;}
static uint64_t system_write_time(void* context){(void)context;return clipboard_write_time();}
static const BB10ClipboardBackend kSystemBackend={NULL,system_set,system_get,system_empty,system_present,system_write_time};

typedef struct { WPEClipboard parent; BB10Clipboard state; } BB10WPEClipboard;
typedef struct { WPEClipboardClass parent; } BB10WPEClipboardClass;
G_DEFINE_TYPE(BB10WPEClipboard,bb10_wpe_clipboard,WPE_TYPE_CLIPBOARD)

static void changed(WPEClipboard* clipboard,GPtrArray* formats,gboolean is_local,WPEClipboardContent* content)
{
    WPE_CLIPBOARD_CLASS(bb10_wpe_clipboard_parent_class)->changed(clipboard,formats,is_local,content);
    /* Only copies made by a web page are published. A cleared local
     * clipboard does not empty the system clipboard, which other apps own too. */
    if(!is_local || !content)return;
    const char* text=wpe_clipboard_content_get_text(content);
    if(!text || !*text){g_printerr("BB10 clipboard: copy without text not published\n");return;}
    GBytes* html=wpe_clipboard_content_get_bytes(content,"text/html");
    gsize html_length=0;const char* html_data=html ? g_bytes_get_data(html,&html_length) : NULL;
    if(!bb10_clipboard_publish(&((BB10WPEClipboard*)clipboard)->state,text,strlen(text),html_data,html_length,NULL))
        g_printerr("BB10 clipboard: publish to system clipboard failed\n");
}

static GBytes* read_format(WPEClipboard* clipboard,const char* format)
{
    char* data=NULL;size_t length=0;
    if(!bb10_clipboard_read(&((BB10WPEClipboard*)clipboard)->state,format,&data,&length))return NULL;
    /* GBytes takes ownership; free() matches the malloc in bb10_clipboard_read. */
    return g_bytes_new_with_free_func(data,length,free,data);
}

gboolean bb10_wpe_clipboard_sync(WPEClipboard* clipboard)
{
    if(!clipboard || !G_TYPE_CHECK_INSTANCE_TYPE(clipboard,bb10_wpe_clipboard_get_type()))return FALSE;
    const char* found[4];
    int count=bb10_clipboard_poll_formats(&((BB10WPEClipboard*)clipboard)->state,found,4);
    if(count<0)return FALSE;
    GPtrArray* formats=g_ptr_array_new_null_terminated((guint)count,NULL,TRUE);
    for(int i=0;i<count;++i)g_ptr_array_add(formats,(gpointer)g_intern_static_string(found[i]));
    /* Non-local: WebKit reads the data through read_format() on demand. */
    WPE_CLIPBOARD_CLASS(bb10_wpe_clipboard_parent_class)->changed(clipboard,formats,FALSE,NULL);
    g_ptr_array_unref(formats);
    return TRUE;
}

static void bb10_wpe_clipboard_class_init(BB10WPEClipboardClass* klass)
{
    WPE_CLIPBOARD_CLASS(klass)->changed=changed;
    WPE_CLIPBOARD_CLASS(klass)->read=read_format;
}
static void bb10_wpe_clipboard_init(BB10WPEClipboard* clipboard)
{bb10_clipboard_init(&clipboard->state,&kSystemBackend);}

WPEClipboard* bb10_wpe_clipboard_new(WPEDisplay* display)
{
    g_return_val_if_fail(WPE_IS_DISPLAY(display),NULL);
    WPEClipboard* clipboard=WPE_CLIPBOARD(g_object_new(bb10_wpe_clipboard_get_type(),"display",display,NULL));
    bb10_wpe_clipboard_sync(clipboard); /* start from the current system content */
    return clipboard;
}
