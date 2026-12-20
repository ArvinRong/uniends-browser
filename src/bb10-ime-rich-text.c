#include "bb10-ime-rich-text.h"
#include <stddef.h>
#include <string.h>

enum { MAX_RICH_SCALARS=4096, MAX_RICH_SPANS=4096 };
G_STATIC_ASSERT(sizeof(BB10IMESpan)==16 && offsetof(BB10IMESpan,start)==8 && offsetof(BB10IMESpan,end)==12);

void bb10_ime_rich_text_free(BB10IMERichText* value)
{
    if(!value)return;
    if(value->text){volatile guint32* p=value->text;for(gsize i=0;i<value->length;i++)p[i]=0;g_free(value->text);}
    if(value->spans){volatile guint8* p=(volatile guint8*)value->spans;for(gsize i=0;i<value->span_count*sizeof(*value->spans);i++)p[i]=0;g_free(value->spans);}
    g_free(value);
}

BB10IMERichText* bb10_ime_rich_text_copy(const guint32* text,gsize length,const BB10IMESpan* spans,gsize span_count,gint32 relative_cursor)
{
    if(length>MAX_RICH_SCALARS || span_count>MAX_RICH_SPANS || (length && !text) || (span_count && !spans))return NULL;
    gsize utf16_length=0;
    for(gsize i=0;i<length;i++){if(!g_unichar_validate(text[i]))return NULL;utf16_length+=text[i]>0xffff?2u:1u;}
    guint candidates=BB10_SPAN_CANDIDATE_SCALAR|BB10_SPAN_CANDIDATE_UTF16;
    for(gsize i=0;i<span_count;i++){
        BB10IMESpan span;memcpy(&span,(const guint8*)spans+i*sizeof(span),sizeof(span));
        if(span.start<0 || span.end<span.start)return NULL;
        if((gsize)span.end>=length)candidates&=~BB10_SPAN_CANDIDATE_SCALAR;
        if((gsize)span.end>=utf16_length)candidates&=~BB10_SPAN_CANDIDATE_UTF16;
    }
    if(!candidates)return NULL;
    BB10IMERichText* value=g_try_new0(BB10IMERichText,1);if(!value)return NULL;
    value->length=length;value->span_count=span_count;value->relative_cursor=relative_cursor;value->span_index_candidates=candidates;
    if(length){value->text=g_try_new(guint32,length);if(!value->text){bb10_ime_rich_text_free(value);return NULL;}memcpy(value->text,text,length*sizeof(*text));}
    if(span_count){value->spans=g_try_new(BB10IMESpan,span_count);if(!value->spans){bb10_ime_rich_text_free(value);return NULL;}memcpy(value->spans,spans,span_count*sizeof(*spans));}
    return value;
}
