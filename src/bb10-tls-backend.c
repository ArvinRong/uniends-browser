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

#ifdef BB10_RESEARCH_PKCS11_TLS
static int bb10_tls_verify_sandbox_leaf(gnutls_x509_trust_list_t list,const char* sandbox,const char* file,unsigned* result)
{
    gchar* path=g_build_filename(sandbox,"app","native","assets",file,NULL);
    gnutls_datum_t pem={0};gnutls_x509_crt_t cert=NULL;int status=gnutls_load_file(path,&pem);g_free(path);
    if(status<0)return status;
    status=gnutls_x509_crt_init(&cert);
    if(status>=0)status=gnutls_x509_crt_import(cert,&pem,GNUTLS_X509_FMT_PEM);
    gnutls_free(pem.data);
    if(status>=0){gnutls_typed_vdata_st host={GNUTLS_DT_DNS_HOSTNAME,(unsigned char*)"bb10-fixture.test",0};status=gnutls_x509_trust_list_verify_crt2(list,&cert,1,&host,1,0,result,NULL);}
    if(cert)gnutls_x509_crt_deinit(cert);
    return status;
}
#endif

int bb10_tls_sandbox_multistore_fixture(void)
{
#ifdef BB10_RESEARCH_PKCS11_TLS
    const char* sandbox=g_getenv("SANDBOX");
    if(g_strcmp0(g_getenv("BB10_RESEARCH_TLS_MULTI_STORE_TEST"),"1") || !sandbox || !g_str_has_prefix(sandbox,"/accounts/1000/appdata/com.rongl.bb10.modernsandboxprobe."))return 0;
    GError* error=NULL;if(!bb10_tls_backend_initialize(&error)){if(error)g_error_free(error);return 0;}
    gnutls_pkcs11_obj_t* objects=NULL;unsigned count=0,matched=0;int status;
    const unsigned char expected[]={0xd3,0xf8,0x76,0x5d,0xaa,0xcc,0xee,0xa3,0x6e,0xc5,0x49,0xc4,0x49,0x6f,0xdc,0x28,0x1b,0x54,0xee,0x12,0x82,0x80,0x41,0xcc,0x33,0xab,0xd1,0xa2,0x2e,0xe1,0xe2,0x17};
    status=gnutls_pkcs11_obj_list_import_url4(&objects,&count,"pkcs11:",GNUTLS_PKCS11_OBJ_FLAG_CRT|GNUTLS_PKCS11_OBJ_FLAG_MARK_TRUSTED);
    for(unsigned i=0;i<count;i++){
        gnutls_datum_t der={0};unsigned char digest[32];size_t length=sizeof(digest);
        if(status>=0 && gnutls_pkcs11_obj_export3(objects[i],GNUTLS_X509_FMT_DER,&der)>=0){
            if(gnutls_fingerprint(GNUTLS_DIG_SHA256,&der,digest,&length)<0 || length!=sizeof(digest))status=-1;
            else if(!memcmp(digest,expected,sizeof(expected)))matched++;
            gnutls_free(der.data);
        }else status=-1;
        gnutls_pkcs11_obj_deinit(objects[i]);
    }
    gnutls_free(objects);
    g_printerr("SANDBOX_MULTI_STORE status=%d objects=%u synthetic_ca_matches=%u\n",status,count,matched);
    return status>=0 && count==121 && matched==1;
#else
    return 0;
#endif
}

int bb10_tls_sandbox_distrust_fixture(void)
{
#ifdef BB10_RESEARCH_PKCS11_TLS
    const char* mode=g_getenv("BB10_RESEARCH_TLS_DISTRUST_TEST"),*sandbox=g_getenv("SANDBOX");
    if(!mode || (g_strcmp0(mode,"before") && g_strcmp0(mode,"after")) || !sandbox || !g_str_has_prefix(sandbox,"/accounts/1000/appdata/com.rongl.bb10.modernsandboxprobe."))return 0;
    GError* error=NULL;if(!bb10_tls_backend_initialize(&error)){if(error)g_error_free(error);return 0;}
    gnutls_pkcs11_obj_t* objects=NULL;unsigned object_count=0;
    int object_status=gnutls_pkcs11_obj_list_import_url4(&objects,&object_count,"pkcs11:",GNUTLS_PKCS11_OBJ_FLAG_CRT|GNUTLS_PKCS11_OBJ_FLAG_MARK_TRUSTED);
    for(unsigned i=0;i<object_count;i++)gnutls_pkcs11_obj_deinit(objects[i]);
    gnutls_free(objects);
    if(object_status<0 || object_count!=1){g_printerr("SANDBOX_DISTRUST object_status=%d object_count=%u\n",object_status,object_count);return 0;}
    gchar* path=g_build_filename(sandbox,"app","native","assets","tls-test-leaf.pem",NULL);
    gnutls_datum_t pem={0};gnutls_x509_crt_t cert=NULL;gnutls_x509_trust_list_t list=NULL;
    int status=gnutls_load_file(path,&pem);g_free(path);
    if(status<0)return 0;
    status=gnutls_x509_crt_init(&cert);
    if(status>=0)status=gnutls_x509_crt_import(cert,&pem,GNUTLS_X509_FMT_PEM);
    gnutls_free(pem.data);
    if(status<0){if(cert)gnutls_x509_crt_deinit(cert);return 0;}
    status=gnutls_x509_trust_list_init(&list,0);
    if(status>=0)status=gnutls_x509_trust_list_add_system_trust(list,0,0);
    unsigned correct=0,wrong=0;
    gnutls_typed_vdata_st host={GNUTLS_DT_DNS_HOSTNAME,(unsigned char*)"bb10-fixture.test",0};
    gnutls_typed_vdata_st other={GNUTLS_DT_DNS_HOSTNAME,(unsigned char*)"wrong.example",0};
    if(status>=0)status=gnutls_x509_trust_list_verify_crt2(list,&cert,1,&host,1,0,&correct,NULL);
    if(status>=0)status=gnutls_x509_trust_list_verify_crt2(list,&cert,1,&other,1,0,&wrong,NULL);
    gboolean expected=!g_strcmp0(mode,"after") ? correct==0 : (correct&GNUTLS_CERT_SIGNER_NOT_FOUND)!=0;
    gboolean ok=status>=0 && expected && (wrong&GNUTLS_CERT_UNEXPECTED_OWNER)!=0;
    g_printerr("SANDBOX_DISTRUST mode=%s status=%d objects=%u correct=%u wrong=%u\n",mode,status,object_count,correct,wrong);
    if(ok && !g_strcmp0(mode,"after")){
        unsigned expired=0,unrelated=0;
        int e=bb10_tls_verify_sandbox_leaf(list,sandbox,"tls-expired-leaf.pem",&expired);
        int u=bb10_tls_verify_sandbox_leaf(list,sandbox,"tls-unrelated-leaf.pem",&unrelated);
        g_printerr("SANDBOX_DISTRUST_NEGATIVE expired_status=%d expired=%u unrelated_status=%d unrelated=%u\n",e,expired,u,unrelated);
        ok=e>=0 && u>=0 && (expired&GNUTLS_CERT_EXPIRED)!=0 && !(expired&GNUTLS_CERT_SIGNER_NOT_FOUND) && (unrelated&GNUTLS_CERT_SIGNER_NOT_FOUND)!=0;
    }
    if(list)gnutls_x509_trust_list_deinit(list,1);
    gnutls_x509_crt_deinit(cert);
    return ok?1:0;
#else
    return 0;
#endif
}

gboolean bb10_tls_backend_initialize(GError** error)
{
    static gsize state=0;
    if(g_once_init_enter(&state)) {
        gboolean ok=TRUE;
#ifdef BB10_RESEARCH_PKCS11_TLS
        /* This research build requires an explicit provider and deliberately
         * refuses the unrelated PEM fixture to avoid silently changing policy. */
        const char* provider=g_getenv("BB10_RESEARCH_PKCS11_MODULE");
        const char* trust_path=g_getenv("BB10_RESEARCH_PKCS11_TRUST_PATH");
        if(!provider || !*provider || g_getenv("BB10_RESEARCH_TLS_CAFILE")) ok=FALSE;
        /* p11-kit's module argument parser accepts a path list and quoting.
         * This research interface accepts only one simple absolute path, so
         * an environment value cannot inject additional module arguments. */
        if(trust_path && !bb10_tls_valid_trust_path(trust_path)) ok=FALSE;
        if(ok && gnutls_global_init()<0) ok=FALSE;
        if(ok && gnutls_pkcs11_init(GNUTLS_PKCS11_FLAG_MANUAL,NULL)<0) ok=FALSE;
        if(ok) {
            if(trust_path && g_strcmp0(g_getenv("BB10_RESEARCH_TLS_TRACE"),"1")==0){
                struct stat st;int sr=stat(trust_path,&st),se=errno;
                int fd=open(trust_path,O_RDONLY),oe=errno;char head[32];ssize_t size=fd>=0?read(fd,head,sizeof(head)):-1;
                int map_result=-1,map_error=0;
                if(fd>=0 && !sr && S_ISREG(st.st_mode) && st.st_size>0){
                    void* mapping=mmap(NULL,(size_t)st.st_size,PROT_READ,MAP_PRIVATE,fd,0);
                    if(mapping==MAP_FAILED)map_error=errno;else{map_result=0;munmap(mapping,(size_t)st.st_size);}
                }
                if(fd>=0)close(fd);
                g_printerr("BB10_P11_PATH pid=%ld euid=%ld egid=%ld stat=%d stat_errno=%d file_size=%ld open=%d open_errno=%d read=%ld mmap=%d mmap_errno=%d\n",
                    (long)getpid(),(long)geteuid(),(long)getegid(),sr,sr?se:0,sr?-1L:(long)st.st_size,fd<0?-1:0,fd<0?oe:0,(long)size,map_result,map_error);
            }
            gchar* params=trust_path ? g_strdup_printf("trusted p11-kit:paths=%s",trust_path) : g_strdup("trusted");
            if(gnutls_pkcs11_add_provider(provider,params)<0) ok=FALSE;
            g_free(params);
            if(ok && g_strcmp0(g_getenv("BB10_RESEARCH_TLS_TRACE"),"1")==0){
                g_printerr("BB10_P11_PROVIDER_READY pid=%ld custom_path=%d\n",(long)getpid(),trust_path!=NULL);
            }
            /* Detailed enumeration is a diagnostic action, not part of
             * normal startup: it can change lazy PKCS#11 initialization. */
            if(ok && g_strcmp0(g_getenv("BB10_RESEARCH_TLS_DETAIL"),"1")==0){
                gnutls_pkcs11_obj_t* objects=NULL;unsigned int object_count=0;
                int object_status=gnutls_pkcs11_obj_list_import_url4(&objects,&object_count,"pkcs11:",GNUTLS_PKCS11_OBJ_FLAG_CRT|GNUTLS_PKCS11_OBJ_FLAG_MARK_TRUSTED);
                g_printerr("BB10_P11_OBJECTS pid=%ld status=%d count=%u\n",(long)getpid(),object_status,object_count);
                for(unsigned int i=0;i<object_count;++i)gnutls_pkcs11_obj_deinit(objects[i]);gnutls_free(objects);
                objects=NULL;object_count=0;
                object_status=gnutls_pkcs11_obj_list_import_url4(&objects,&object_count,"pkcs11:",GNUTLS_PKCS11_OBJ_FLAG_PRESENT_IN_TRUSTED_MODULE|GNUTLS_PKCS11_OBJ_FLAG_CRT|GNUTLS_PKCS11_OBJ_FLAG_MARK_CA|GNUTLS_PKCS11_OBJ_FLAG_MARK_TRUSTED);
                g_printerr("BB10_P11_TRUSTED_CA pid=%ld status=%d count=%u\n",(long)getpid(),object_status,object_count);
                for(unsigned int i=0;i<object_count;++i)gnutls_pkcs11_obj_deinit(objects[i]);gnutls_free(objects);
                gnutls_x509_trust_list_t list=NULL;int list_status=gnutls_x509_trust_list_init(&list,0);
                if(list_status==0){list_status=gnutls_x509_trust_list_add_system_trust(list,0,0);gnutls_x509_trust_list_deinit(list,1);}
                g_printerr("BB10_P11_SYSTEM_TRUST pid=%ld status=%d\n",(long)getpid(),list_status);
                if(trust_path){
                    gnutls_datum_t pem={0};int file_status=gnutls_load_file(trust_path,&pem);
                    if(file_status==0){
                        gnutls_x509_crt_t* certs=NULL;unsigned int cert_count=0;
                        int parse_status=gnutls_x509_crt_list_import2(&certs,&cert_count,&pem,GNUTLS_X509_FMT_PEM,0);
                        g_printerr("BB10_P11_PEM pid=%ld status=%d count=%u\n",(long)getpid(),parse_status,cert_count);
                        for(unsigned int i=0;i<cert_count;++i)gnutls_x509_crt_deinit(certs[i]);gnutls_free(certs);gnutls_free(pem.data);
                    }else g_printerr("BB10_P11_PEM pid=%ld file_status=%d\n",(long)getpid(),file_status);
                }
            }
        }
#endif
        GIOExtensionPoint* point=g_io_extension_point_register(G_TLS_BACKEND_EXTENSION_POINT_NAME);
        g_io_extension_point_set_required_type(point,G_TYPE_TLS_BACKEND);
        GTypeModule* module=G_TYPE_MODULE(g_object_new(bb10_tls_module_get_type(),NULL));
        ok=ok && g_type_module_use(module) && g_tls_backend_supports_tls(g_tls_backend_get_default());
        /* Experimental fixture only. An invalid supplied trust file fails
         * initialization; it never turns off certificate verification. */
        const char* test_ca=g_getenv("BB10_RESEARCH_TLS_CAFILE");
        if(ok && test_ca) {
            GError* file_error=NULL;
            GTlsDatabase* database=g_tls_file_database_new(test_ca,&file_error);
            if(!database)ok=FALSE;
            else {g_tls_backend_set_default_database(g_tls_backend_get_default(),database);g_object_unref(database);}
            g_clear_error(&file_error);
        }
        if(ok && g_strcmp0(g_getenv("BB10_RESEARCH_TLS_TRACE"),"1")==0)
            g_printerr("BB10_RESEARCH_TLS_READY pid=%ld\n",(long)getpid());
        /* The used type module intentionally remains referenced for process
         * lifetime; its registered dynamic types may outlive any TLS session. */
        g_once_init_leave(&state,ok ? 1 : 2);
    }
    if(state!=1){g_set_error_literal(error,G_IO_ERROR,G_IO_ERROR_FAILED,"QNX GIO TLS backend initialization failed");return FALSE;}
    return TRUE;
}
