#include "bb10-address-input.h"
#include <string.h>

static int is_space(unsigned char c){return c==' ' || c=='\t' || c=='\n' || c=='\r' || c=='\f' || c=='\v';}
static int is_alpha(unsigned char c){return (c>='a' && c<='z') || (c>='A' && c<='Z');}
static int is_digit(unsigned char c){return c>='0' && c<='9';}
static int has_prefix_nocase(const char* text,size_t length,const char* prefix)
{
    size_t n=strlen(prefix);if(length<n)return 0;
    for(size_t i=0;i<n;i++){unsigned char c=(unsigned char)text[i];if(c>='A' && c<='Z')c=(unsigned char)(c+32);if(c!=(unsigned char)prefix[i])return 0;}
    return 1;
}
/* "scheme:" per RFC 3986: ALPHA *( ALPHA / DIGIT / "+" / "-" / "." ) ":" */
static size_t scheme_length(const char* text,size_t length)
{
    if(!length || !is_alpha((unsigned char)text[0]))return 0;
    for(size_t i=1;i<length;i++){
        unsigned char c=(unsigned char)text[i];
        if(c==':')return i;
        if(!is_alpha(c) && !is_digit(c) && c!='+' && c!='-' && c!='.')return 0;
    }
    return 0;
}
static int valid_port(const char* text,size_t length)
{
    if(!length || length>5)return 0;
    unsigned value=0;
    for(size_t i=0;i<length;i++){if(!is_digit((unsigned char)text[i]))return 0;value=value*10+(unsigned)(text[i]-'0');}
    return value<=65535;
}
static int is_ipv4(const char* host,size_t length)
{
    int parts=0;size_t i=0;
    while(i<length){
        size_t start=i;unsigned value=0;
        while(i<length && is_digit((unsigned char)host[i])){value=value*10+(unsigned)(host[i]-'0');if(value>255)return 0;i++;}
        if(i==start || i-start>3)return 0;
        parts++;
        if(i<length){if(host[i]!='.' || i+1==length)return 0;i++;}
    }
    return parts==4;
}
/* Labels of letters, digits, hyphen or non-ASCII bytes; at least one dot;
 * the last label is two or more letters or contains non-ASCII (IDN). */
static int is_domain(const char* host,size_t length)
{
    if(!length || length>253)return 0;
    size_t label=0,labels=0,last_start=0;int last_alpha=1,last_nonascii=0;
    for(size_t i=0;i<=length;i++){
        if(i==length || host[i]=='.'){
            if(!label || label>63 || host[i-1]=='-')return 0;
            labels++;
            if(i<length){label=0;last_start=i+1;last_alpha=1;last_nonascii=0;}
            continue;
        }
        unsigned char c=(unsigned char)host[i];
        if(c>=0x80)last_nonascii=1;
        else if(is_alpha(c)){}
        else if(is_digit(c) || (c=='-' && label)){last_alpha=0;}
        else return 0;
        label++;
    }
    if(labels<2)return 0;
    size_t last=length-last_start;
    /* Punycode top-level labels ("xn--fiqs8s") contain digits. */
    if(last>4 && has_prefix_nocase(host+last_start,last,"xn--"))return 1;
    return last_nonascii || (last_alpha && last>=2);
}
/* Classify text without a scheme. Returns 1 for https, 2 for http, 0 if it
 * is not an address. */
static int bare_address(const char* text,size_t length)
{
    size_t host_end=0;
    while(host_end<length && text[host_end]!='/' && text[host_end]!='?' && text[host_end]!='#')host_end++;
    if(!host_end)return 0;
    const char* host=text;size_t host_length=host_end;
    if(host[0]=='['){
        size_t close=1;while(close<host_length && host[close]!=']')close++;
        if(close==host_length || close<3)return 0;
        for(size_t i=1;i<close;i++){unsigned char c=(unsigned char)host[i];if(!is_digit(c) && !((c|32)>='a' && (c|32)<='f') && c!=':' && c!='.')return 0;}
        if(close+1<host_length && (host[close+1]!=':' || !valid_port(host+close+2,host_length-close-2)))return 0;
        return 2;
    }
    /* user@host is not accepted from the address bar. */
    for(size_t i=0;i<host_length;i++)if(host[i]=='@')return 0;
    size_t colon=host_length;
    for(size_t i=0;i<host_length;i++)if(host[i]==':'){colon=i;break;}
    if(colon<host_length && !valid_port(host+colon+1,host_length-colon-1))return 0;
    host_length=colon;
    if(has_prefix_nocase(host,host_length,"localhost") && host_length==9)return 2;
    if(is_ipv4(host,host_length))return 2;
    return is_domain(host,host_length)?1:0;
}
static int append(char* out,size_t size,size_t* used,const char* text,size_t length)
{
    if(*used+length+1>size)return 0;
    memcpy(out+*used,text,length);*used+=length;out[*used]='\0';return 1;
}
static int append_query(char* out,size_t size,size_t* used,const char* text,size_t length)
{
    static const char hex[]="0123456789ABCDEF";
    for(size_t i=0;i<length;i++){
        unsigned char c=(unsigned char)text[i];
        if(is_alpha(c) || is_digit(c) || c=='-' || c=='_' || c=='.' || c=='~'){if(!append(out,size,used,(const char*)&c,1))return 0;}
        else if(c==' '){if(!append(out,size,used,"+",1))return 0;}
        else {char escaped[3]={'%',hex[c>>4],hex[c&15]};if(!append(out,size,used,escaped,3))return 0;}
    }
    return 1;
}

BB10AddressKind bb10_address_resolve(const char* input,const char* search_template,char* url,size_t url_size)
{
    if(url && url_size)url[0]='\0';
    if(!input || !url || !url_size)return BB10_ADDRESS_NONE;
    size_t length=strlen(input);
    while(length && is_space((unsigned char)input[length-1]))length--;
    while(length && is_space((unsigned char)*input)){input++;length--;}
    if(!length)return BB10_ADDRESS_NONE;
    int spaces=0,control=0;
    for(size_t i=0;i<length;i++){unsigned char c=(unsigned char)input[i];if(is_space(c))spaces=1;else if(c<0x20 || c==0x7f)control=1;}
    size_t used=0;
    if(!spaces && !control){
        if(has_prefix_nocase(input,length,"http://") || has_prefix_nocase(input,length,"https://")){
            size_t skip=has_prefix_nocase(input,length,"https://")?8:7;
            /* A scheme with nothing after it is not an address. */
            if(length>skip && input[skip]!='/' && append(url,url_size,&used,input,length))return BB10_ADDRESS_URL;
            if(length>skip && input[skip]!='/'){url[0]='\0';return BB10_ADDRESS_NONE;}
        } else {
            size_t scheme=scheme_length(input,length);
            /* "host:8080" looks like a scheme; treat it as one only when
             * what follows is not a port. */
            size_t after=scheme+1,port_end=after;
            while(scheme && port_end<length && input[port_end]!='/' && input[port_end]!='?' && input[port_end]!='#')port_end++;
            int port_like=scheme && valid_port(input+after,port_end-after);
            if(!scheme || port_like){
                int kind=bare_address(input,length);
                if(kind){
                    const char* prefix=kind==1?"https://":"http://";
                    if(append(url,url_size,&used,prefix,strlen(prefix)) && append(url,url_size,&used,input,length))return BB10_ADDRESS_URL;
                    url[0]='\0';return BB10_ADDRESS_NONE;
                }
            }
        }
    }
    if(!search_template)return BB10_ADDRESS_NONE;
    const char* marker=strstr(search_template,"%s");
    if(!marker || strstr(marker+2,"%s")){return BB10_ADDRESS_NONE;}
    used=0;
    if(append(url,url_size,&used,search_template,(size_t)(marker-search_template)) && append_query(url,url_size,&used,input,length) &&
       append(url,url_size,&used,marker+2,strlen(marker+2)))return BB10_ADDRESS_SEARCH;
    url[0]='\0';return BB10_ADDRESS_NONE;
}
