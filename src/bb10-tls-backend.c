#include "bb10-tls-backend.h"
#include <gio/gio.h>
#include <string.h>
#include <unistd.h>
#ifdef BB10_RESEARCH_PKCS11_TLS
#include "bb10-tls-trust-path.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <gnutls/gnutls.h>
#include <gnutls/pkcs11.h>
#include <gnutls/x509.h>
#endif

/* glib-networking's existing static entry point only treats its argument as
 * a GTypeModule. Keep the registration module used until process exit. */
extern void g_io_gnutls_load(GIOModule* module);
typedef struct { GTypeModule parent; } BB10TLSModule;
typedef struct { GTypeModuleClass parent; } BB10TLSModuleClass;
G_DEFINE_TYPE(BB10TLSModule,bb10_tls_module,G_TYPE_TYPE_MODULE)
static gboolean module_load(GTypeModule* module) { g_io_gnutls_load((GIOModule*)module);return TRUE; }
static void module_unload(GTypeModule* module) { (void)module; }
static void bb10_tls_module_class_init(BB10TLSModuleClass* klass)
{
    GTypeModuleClass* parent=G_TYPE_MODULE_CLASS(klass);parent->load=module_load;parent->unload=module_unload;
}
static void bb10_tls_module_init(BB10TLSModule* module) { (void)module; }

gboolean bb10_tls_backend_initialize(GError** error)
{
    static gsize state=0;
    if(g_once_init_enter(&state)) {
        gboolean ok=TRUE;
#ifdef BB10_RESEARCH_PKCS11_TLS

        const char* provider=g_getenv("BB10_RESEARCH_PKCS11_MODULE");
        const char* trust_path=g_getenv("BB10_RESEARCH_PKCS11_TRUST_PATH");
        if(!provider || !*provider || !trust_path || !*trust_path) ok=FALSE;
        /* p11-kit's module argument parser accepts a path list and quoting.
         * The browser accepts only one simple absolute path, so
         * an environment value cannot inject additional module arguments. */
        if(trust_path && !bb10_tls_valid_trust_path(trust_path)) ok=FALSE;
        if(ok && gnutls_global_init()<0) ok=FALSE;
        if(ok && gnutls_pkcs11_init(GNUTLS_PKCS11_FLAG_MANUAL,NULL)<0) ok=FALSE;
        if(ok) {

            gchar* params=g_strdup_printf("trusted p11-kit:paths=%s",trust_path);
            if(gnutls_pkcs11_add_provider(provider,params)<0) ok=FALSE;
            g_free(params);

        }
#endif
        GIOExtensionPoint* point=g_io_extension_point_register(G_TLS_BACKEND_EXTENSION_POINT_NAME);
        g_io_extension_point_set_required_type(point,G_TYPE_TLS_BACKEND);
        GTypeModule* module=G_TYPE_MODULE(g_object_new(bb10_tls_module_get_type(),NULL));
        ok=ok && g_type_module_use(module) && g_tls_backend_supports_tls(g_tls_backend_get_default());

        /* The used type module intentionally remains referenced for process
         * lifetime; its registered dynamic types may outlive any TLS session. */
        g_once_init_leave(&state,ok ? 1 : 2);
    }
    if(state!=1){g_set_error_literal(error,G_IO_ERROR,G_IO_ERROR_FAILED,"QNX GIO TLS backend initialization failed");return FALSE;}
    return TRUE;
}
