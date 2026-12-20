#include "bb10-tab-list.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned id;
    char* title;
    char* address;
    void* session;
    size_t session_length;
    int home;
} Tab;

struct BB10TabList {
    Tab tabs[BB10_TAB_MAX];
    int count;
    int active;
    unsigned next_id;
};

static char* copy_text(const char* text)
{
    if(!text)text="";
    size_t length=strlen(text);
    if(length>BB10_TAB_TEXT_MAX){
        length=BB10_TAB_TEXT_MAX;
        /* Do not cut a UTF-8 sequence in half. */
        while(length>0 && ((unsigned char)text[length]&0xC0)==0x80)--length;
    }
    char* copy=malloc(length+1);
    if(!copy)return NULL;
    memcpy(copy,text,length);copy[length]='\0';
    return copy;
}
static void clear_tab(Tab* tab)
{
    free(tab->title);free(tab->address);free(tab->session);
    memset(tab,0,sizeof(*tab));
}
static int init_tab(BB10TabList* list,Tab* tab)
{
    memset(tab,0,sizeof(*tab));
    tab->title=copy_text("");tab->address=copy_text("");
    if(!tab->title || !tab->address){clear_tab(tab);return 0;}
    if(!list->next_id)list->next_id=1; /* skip 0 after wrap-around */
    tab->id=list->next_id++;
    tab->home=1; /* an empty tab shows the home page */
    return 1;
}
static int valid(const BB10TabList* list,int index){return list && index>=0 && index<list->count;}

BB10TabList* bb10_tab_list_new(void)
{
    BB10TabList* list=calloc(1,sizeof(*list));
    if(!list)return NULL;
    list->next_id=1;
    if(!init_tab(list,&list->tabs[0])){free(list);return NULL;}
    list->count=1;list->active=0;
    return list;
}
void bb10_tab_list_free(BB10TabList* list)
{
    if(!list)return;
    for(int i=0;i<list->count;i++)clear_tab(&list->tabs[i]);
    free(list);
}
int bb10_tab_list_count(const BB10TabList* list){return list?list->count:0;}
int bb10_tab_list_active(const BB10TabList* list){return list?list->active:-1;}
unsigned bb10_tab_list_id(const BB10TabList* list,int index){return valid(list,index)?list->tabs[index].id:0;}

int bb10_tab_list_add(BB10TabList* list)
{
    if(!list || list->count>=BB10_TAB_MAX)return -1;
    if(!init_tab(list,&list->tabs[list->count]))return -1;
    list->active=list->count++;
    return list->active;
}
int bb10_tab_list_activate(BB10TabList* list,int index)
{
    if(!valid(list,index))return 0;
    list->active=index;return 1;
}
int bb10_tab_list_close(BB10TabList* list,int index)
{
    if(!valid(list,index))return -1;
    if(list->count==1){
        /* Keep one tab: replace the last one with a fresh empty tab. */
        Tab fresh;
        if(!init_tab(list,&fresh))return -1;
        clear_tab(&list->tabs[0]);list->tabs[0]=fresh;list->active=0;
        return 0;
    }
    clear_tab(&list->tabs[index]);
    for(int i=index;i<list->count-1;i++)list->tabs[i]=list->tabs[i+1];
    memset(&list->tabs[--list->count],0,sizeof(Tab));
    if(list->active>index || list->active>=list->count)list->active--;
    if(list->active<0)list->active=0;
    return list->active;
}
int bb10_tab_list_set_page(BB10TabList* list,int index,const char* title,const char* address)
{
    if(!valid(list,index))return 0;
    char* new_title=copy_text(title);char* new_address=copy_text(address);
    if(!new_title || !new_address){free(new_title);free(new_address);return 0;}
    Tab* tab=&list->tabs[index];
    free(tab->title);free(tab->address);tab->title=new_title;tab->address=new_address;
    return 1;
}
const char* bb10_tab_list_title(const BB10TabList* list,int index){return valid(list,index)?list->tabs[index].title:"";}
const char* bb10_tab_list_address(const BB10TabList* list,int index){return valid(list,index)?list->tabs[index].address:"";}

int bb10_tab_list_set_session(BB10TabList* list,int index,const void* data,size_t length)
{
    if(!valid(list,index))return 0;
    Tab* tab=&list->tabs[index];
    if(!data || !length){free(tab->session);tab->session=NULL;tab->session_length=0;return 1;}
    if(length>BB10_TAB_SESSION_MAX)return 0;
    void* copy=malloc(length);
    if(!copy)return 0;
    memcpy(copy,data,length);
    free(tab->session);tab->session=copy;tab->session_length=length;
    return 1;
}
const void* bb10_tab_list_session(const BB10TabList* list,int index,size_t* length)
{
    if(length)*length=0;
    if(!valid(list,index) || !list->tabs[index].session)return NULL;
    if(length)*length=list->tabs[index].session_length;
    return list->tabs[index].session;
}
int bb10_tab_list_set_home(BB10TabList* list,int index,int home)
{
    if(!valid(list,index))return 0;
    list->tabs[index].home=home?1:0;return 1;
}
int bb10_tab_list_home(const BB10TabList* list,int index){return valid(list,index)?list->tabs[index].home:1;}
