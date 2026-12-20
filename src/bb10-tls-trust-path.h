#ifndef BB10_TLS_TRUST_PATH_H
#define BB10_TLS_TRUST_PATH_H
#include <glib.h>
#include <string.h>
/* A p11-kit argument is parsed as shell-like tokens and ':' separates trust
 * paths. Accept one absolute path only, without argument metacharacters. */
static gboolean bb10_tls_valid_trust_path(const char* path)
{
    if(!path || !g_path_is_absolute(path))return FALSE;
    for(const unsigned char* p=(const unsigned char*)path;*p;++p)
        if(*p<0x20 || *p==0x7f || g_ascii_isspace(*p) || strchr(":'\"\\",*p))return FALSE;
    return TRUE;
}
#endif
