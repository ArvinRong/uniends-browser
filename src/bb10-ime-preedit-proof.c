#include "bb10-ime-preedit-proof.h"
#include <string.h>

enum { MAX_BYTES=16384, MAX_UTF16=4096 };
struct BB10IMEPreeditProof {
    guint64 revision,cursor,selection;BB10IMEOperationIdentity identity;
    gchar* surrounding;gsize surrounding_bytes;gchar* composition;gsize composition_bytes;
};

static gboolean valid_text(const char* text,gsize bytes,gboolean nonempty)
{
    if(!text || bytes>MAX_BYTES || (nonempty && !bytes) || memchr(text,0,bytes) || !g_utf8_validate(text,(gssize)bytes,NULL))return FALSE;
    guint64 units=0;const char* end=text+bytes;
    for(const char* p=text;p<end;p=g_utf8_next_char(p)){
        units+=g_utf8_get_char(p)>0xffff?2:1;
        if(units>MAX_UTF16)return FALSE;
    }
    return TRUE;
}
static gboolean valid_offset(const char* text,gsize bytes,guint64 offset)
{
    guint64 units=0;const char* end=text+bytes;
    for(const char* p=text;p<end;p=g_utf8_next_char(p)){
        if(units==offset)return TRUE;
        units+=g_utf8_get_char(p)>0xffff?2:1;
    }
    return units==offset;
}
static gboolean byte_offset(const char* text,gsize bytes,guint64 offset,gsize* result)
{
    guint64 units=0;const char* end=text+bytes;
    for(const char* p=text;p<end;p=g_utf8_next_char(p)){
        if(units==offset){*result=(gsize)(p-text);return TRUE;}
        units+=g_utf8_get_char(p)>0xffff?2:1;
    }
    if(units!=offset)return FALSE;
    *result=bytes;return TRUE;
}
static guint64 utf16_units(const char* text,gsize bytes)
{guint64 units=0;const char* end=text+bytes;for(const char* p=text;p<end;p=g_utf8_next_char(p))units+=g_utf8_get_char(p)>0xffff?2:1;return units;}
static gboolean valid_identity(const BB10IMEOperationIdentity* id)
{
    if(!id || !id->node || !id->focus_epoch || !id->process || !id->dispatch_epoch || !id->native_pid || id->document[36])return FALSE;
    for(guint i=0;i<36;i++)if((i==8 || i==13 || i==18 || i==23)?id->document[i]!='-':!g_ascii_isxdigit(id->document[i]))return FALSE;
    return TRUE;
}
static gboolean same_identity(const BB10IMEOperationIdentity* a,const BB10IMEOperationIdentity* b)
{
    return a->node==b->node && a->focus_epoch==b->focus_epoch && a->process==b->process &&
        a->dispatch_epoch==b->dispatch_epoch && a->native_pid==b->native_pid &&
        a->native_component==b->native_component && !memcmp(a->document,b->document,37);
}
static void wipe_free(char* text,gsize bytes)
{if(text){volatile char* p=text;for(gsize i=0;i<bytes;i++)p[i]=0;g_free(text);}}
static BB10IMEPreeditProof* new_expected(guint64 revision,const BB10IMEOperationIdentity* identity,
    const char* surrounding,gsize bytes,guint64 cursor,guint64 selection,const char* composition,gsize composition_bytes,gboolean require_composition)
{
    if(!revision || !valid_identity(identity) || !valid_text(surrounding,bytes,FALSE) ||
       !valid_text(composition,composition_bytes,require_composition) || !valid_offset(surrounding,bytes,cursor) ||
       !valid_offset(surrounding,bytes,selection) || cursor!=selection)return NULL;
    BB10IMEPreeditProof* p=g_try_new0(BB10IMEPreeditProof,1);if(!p)return NULL;
    p->surrounding=g_try_malloc(bytes+1);p->composition=g_try_malloc(composition_bytes+1);
    if(!p->surrounding || !p->composition){bb10_ime_preedit_proof_free(p);return NULL;}
    memcpy(p->surrounding,surrounding,bytes);p->surrounding[bytes]=0;p->surrounding_bytes=bytes;
    memcpy(p->composition,composition,composition_bytes);p->composition[composition_bytes]=0;p->composition_bytes=composition_bytes;
    p->revision=revision;p->cursor=cursor;p->selection=selection;p->identity=*identity;return p;
}
BB10IMEPreeditProof* bb10_ime_preedit_proof_new(guint64 revision,const BB10IMEOperationIdentity* identity,
    const char* surrounding,gsize bytes,guint64 cursor,guint64 selection,const char* composition,gsize composition_bytes)
{return new_expected(revision,identity,surrounding,bytes,cursor,selection,composition,composition_bytes,TRUE);}
BB10IMEPreeditProof* bb10_ime_clear_preedit_proof_new(guint64 revision,const BB10IMEOperationIdentity* identity,
    const char* surrounding,gsize bytes,guint64 cursor,guint64 selection)
{return new_expected(revision,identity,surrounding,bytes,cursor,selection,"",0,FALSE);}
BB10IMEPreeditProof* bb10_ime_commit_proof_new(guint64 revision,const BB10IMEOperationIdentity* identity,
    const char* surrounding,gsize bytes,guint64 cursor,guint64 selection,const char* commit,gsize commit_bytes)
{
    gsize at=0;
    if(!revision || !valid_identity(identity) || !valid_text(surrounding,bytes,FALSE) || !valid_text(commit,commit_bytes,TRUE) ||
       cursor!=selection || !byte_offset(surrounding,bytes,cursor,&at) || commit_bytes>MAX_BYTES-bytes)return NULL;
    gchar* expected=g_try_malloc(bytes+commit_bytes+1);if(!expected)return NULL;
    memcpy(expected,surrounding,at);memcpy(expected+at,commit,commit_bytes);memcpy(expected+at+commit_bytes,surrounding+at,bytes-at);expected[bytes+commit_bytes]=0;
    guint64 new_cursor=cursor+utf16_units(commit,commit_bytes);
    BB10IMEPreeditProof* proof=new_expected(revision,identity,expected,bytes+commit_bytes,new_cursor,new_cursor,"",0,FALSE);
    wipe_free(expected,bytes+commit_bytes);return proof;
}
void bb10_ime_preedit_proof_free(BB10IMEPreeditProof* p)
{if(p){wipe_free(p->surrounding,p->surrounding_bytes);wipe_free(p->composition,p->composition_bytes);memset(p,0,sizeof(*p));g_free(p);}}
gboolean bb10_ime_preedit_proof_matches(const BB10IMEPreeditProof* p,guint64 revision,const BB10IMEOperationIdentity* identity,
    guint64 serial,const char* surrounding,gsize bytes,guint64 cursor,guint64 selection,const char* composition,gsize composition_bytes)
{
    if(!p || !revision || revision!=p->revision || !serial || serial==G_MAXUINT64 || !valid_identity(identity) ||
       !same_identity(&p->identity,identity) || !valid_text(surrounding,bytes,FALSE) || !valid_text(composition,composition_bytes,FALSE) ||
       bytes!=p->surrounding_bytes || composition_bytes!=p->composition_bytes || cursor!=p->cursor || selection!=p->selection)return FALSE;
    return !memcmp(p->surrounding,surrounding,bytes) && !memcmp(p->composition,composition,composition_bytes);
}
