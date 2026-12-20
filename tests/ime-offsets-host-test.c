#include "bb10-ime-offsets.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;} } while(0)
int main(void)
{
    const char text[]="A\xe4\xb8\xad\xf0\x9f\x98\x80" "e\xcc\x81";
    const gsize bytes[]={0,1,4,8,9,11},utf16[]={0,1,2,4,5,6};
    for(gsize i=0;i<G_N_ELEMENTS(bytes);i++){
        gsize scalar=99,u=99,b=99;
        CHECK(bb10_ime_byte_to_offsets(text,strlen(text),bytes[i],&scalar,&u));
        CHECK(scalar==i && u==utf16[i]);
        CHECK(bb10_ime_utf16_to_byte(text,strlen(text),utf16[i],&b) && b==bytes[i]);
        CHECK(bb10_ime_scalar_to_byte(text,strlen(text),i,&b) && b==bytes[i]);
    }
    gsize a=71,b=72;
    CHECK(!bb10_ime_byte_to_offsets(text,strlen(text),2,&a,&b) && a==71 && b==72);
    CHECK(!bb10_ime_utf16_to_byte(text,strlen(text),3,&a) && a==71);
    CHECK(!bb10_ime_scalar_to_byte(text,strlen(text),6,&a) && a==71);
    CHECK(!bb10_ime_byte_to_offsets("\xf0\x9f\x98",3,0,&a,&b));
    CHECK(!bb10_ime_byte_to_offsets("\xc0\x80",2,0,&a,&b));
    CHECK(!bb10_ime_byte_to_offsets("a\0b",3,0,&a,&b));
    CHECK(bb10_ime_utf16_to_byte("",0,0,&a) && a==0);
    CHECK(!bb10_ime_utf16_to_byte(NULL,0,0,&a));
    puts("PASS UTF-8 byte, Unicode scalar and UTF-16 boundary conversions");
    return 0;
}
