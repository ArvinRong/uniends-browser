#ifndef BB10_TLS_BACKEND_H
#define BB10_TLS_BACKEND_H
#include <glib.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Must run before any process code selects the default GIO TLS backend. */
gboolean bb10_tls_backend_initialize(GError** error);

#ifdef __cplusplus
}
#endif
#endif
