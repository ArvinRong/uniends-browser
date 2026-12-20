#include "bb10-ime-offsets.h"

typedef enum { BYTES, SCALARS, UTF16 } Unit;
static gboolean convert(const char* text, gsize length, Unit input, gsize target,
                        gsize* byte, gsize* scalar, gsize* utf16)
{
    if(!text || length>G_MAXSSIZE || !g_utf8_validate(text,(gssize)length,NULL))return FALSE;
    gsize b=0,s=0,u=0;
    for(;;) {
        gsize current=input==BYTES?b:(input==SCALARS?s:u);
        if(current==target){if(byte)*byte=b;if(scalar)*scalar=s;if(utf16)*utf16=u;return TRUE;}
        if(current>target || b==length)return FALSE;
        gunichar ch=g_utf8_get_char(text+b);
        gsize next=(gsize)(g_utf8_next_char(text+b)-text);
        if(next>length)return FALSE;
        b=next;s++;u+=ch>0xffff?2:1;
    }
}
gboolean bb10_ime_byte_to_offsets(const char* text,gsize bytes,gsize byte,gsize* scalar,gsize* utf16)
{return scalar && utf16 && convert(text,bytes,BYTES,byte,NULL,scalar,utf16);}
gboolean bb10_ime_utf16_to_byte(const char* text,gsize bytes,gsize utf16,gsize* byte)
{return byte && convert(text,bytes,UTF16,utf16,byte,NULL,NULL);}
gboolean bb10_ime_scalar_to_byte(const char* text,gsize bytes,gsize scalar,gsize* byte)
{return byte && convert(text,bytes,SCALARS,scalar,byte,NULL,NULL);}
