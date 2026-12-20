#ifndef BB10_TLS_BACKEND_H
#define BB10_TLS_BACKEND_H
#include <glib.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Must run before any process code selects the default GIO TLS backend. */
gboolean bb10_tls_backend_initialize(GError** error);
/* Fixed synthetic certificate fixture in the calling app sandbox only. */
int bb10_tls_sandbox_distrust_fixture(void);
/* Enumerates only a synthetic app-sandbox fixture; not a trust approval. */
int bb10_tls_sandbox_multistore_fixture(void);
#ifdef __cplusplus
}
#endif
#endif
