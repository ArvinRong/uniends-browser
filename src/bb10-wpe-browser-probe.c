#include "bb10-wpe-view.h"
#include <wpe/WebKitWebView.h>
#include <wpe/WebKitNetworkSession.h>
#include <wpe/WebKitSettings.h>
#include <wpe/WebKitOptionMenu.h>
#include <wpe/WebKitImage.h>
#include <wpe/WebKitEditingCommands.h>
#include <wpe/WebKitCookieManager.h>
#include <wpe/WebKitError.h>
#include <wpe/WebKitWebViewSessionState.h>
#include <wpe/WebKitBackForwardList.h>
#include <wpe/WebKitNavigationAction.h>
#include <wpe/WebKitPolicyDecision.h>
#include <wpe/WebKitNavigationPolicyDecision.h>
#include <wpe/WebKitURIRequest.h>
#include <wpe/WPEEvent.h>
#include <wpe/WPEKeyUnicode.h>
#include <wpe/WPEKeysyms.h>
#include <wpe/WebKitUserContent.h>
#include <jsc/JSCValue.h>
#include <math.h>
#include <sys/keycodes.h>
#include "bb10-ime-dispatch.h"
#include "bb10-ime-session-registry.h"
#include "bb10-imf-service.h"
#include "bb10-tls-backend.h"
#include "bb10-script-dialog.h"
#include "bb10-selection-geometry.h"
#include "bb10-selection-gesture.h"
#include "bb10-screen-presenter.h"
#include "bb10-loop-profile.h"
#include "bb10-login-widget-trace.inc"

/* Root-shell research API: this is not an application-facing browser API. */
#define BB10_RESEARCH_API __attribute__((visibility("default")))
#include "bb10-download.inc"
void bb10_webkit_web_view_scale_at(WebKitWebView*,double,int,int);
void bb10_webkit_web_view_set_layout_zoom(WebKitWebView*,double);
void bb10_webkit_web_view_get_pinch_snapshot(WebKitWebView*,int,int,int,int,int,int,GAsyncReadyCallback,gpointer);
BB10_RESEARCH_API int bb10_research_browser_probe_imf_cursor_fixture(guint32 pid,guint32 component,int32_t cursor)
{return bb10_imf_research_cursor_fixture(pid,component,cursor);}
BB10_RESEARCH_API int bb10_research_browser_probe_tls_distrust_fixture(void)
{return bb10_tls_sandbox_distrust_fixture();}
BB10_RESEARCH_API int bb10_research_browser_probe_tls_multistore_fixture(void)
{return bb10_tls_sandbox_multistore_fixture();}
typedef struct { WPEDisplay* display;WebKitWebView* webview;WPEView* view;int finished,failed,screen_route,screen_alt_down,screen_alt_key_down;unsigned frames,tls_errors;
    int desktop,layout_zoom_percent;
    gboolean incognito;
    guint recovery_source;
    void (*screen_touch_handler)(void*,unsigned,unsigned,int,int,long long);
    void* screen_touch_data;
    /* One-shot Ctrl for the shell's key strip: the Q10 keyboard has no Ctrl,
     * so the shell latches one and the next physical key spends it here. */
    int ctrl_latch;
    /* Keep keyup paired with the translated keydown across modifier release. */
    unsigned char keypad_down[27];
    /* JavaScript dialog waiting for the host; referenced until answered or abandoned. */
    WebKitScriptDialog* dialog;BB10ScriptDialogPolicy dialog_policy;unsigned dialog_serial;int dialog_offer_suppress;
    /* <select> popup waiting for the host; referenced until answered or closed by WebKit. */
    WebKitOptionMenu* option_menu;unsigned option_serial,option_next;
    /* Last main-frame load failure for the host's error page, and a counter
     * of committed main-frame loads for history. */
    int error_pages;unsigned failure_serial,failure_tls,commit_serial,main_resource_serial;int failure_kind;char* failure_uri;char* failure_message;
    gboolean starting_error_page, displaying_error_page;
    /* Tabs share this one view: the empty session captured before the first
     * load resets it for a new tab; a page's request for a new window is
     * recorded for the host to open as a tab. */
    WebKitWebViewSessionState* blank_session;unsigned new_window_serial;char* new_window_uri;
    /* A link whose scheme belongs to another app (baiduboxapp://, intent://,
     * mailto:) is refused rather than loaded: WebKit would fail it as an
     * unknown protocol and replace the page the user was reading. The host
     * reads the serial to tell the user what was refused. */
    unsigned blocked_serial;char* blocked_uri;
    /* A refused app link often carries the page it meant to open (Baidu wraps
     * the real result in url=, Android intents in browser_fallback_url=). The
     * host loads that target instead of failing the tap. */
    unsigned unwrap_serial;char* unwrap_uri;
    /* Last URI the host asked for. A page that fires an app scheme while that
     * load is still provisional kills it before our refusal can take effect,
     * so the refusal alone would leave a blank view; this is what we reload. */
    char* requested_uri;
    /* One recovery per host navigation. A page that fires its beacon on every
     * load would otherwise make us reload forever: each reload is displaced by
     * the same beacon before it can commit. */
    char* recovered_for; } BrowserProbe;
/* Schemes this shell can actually render. Anything else is another app's
 * business: WebKit has no handler, so the load dies as "unknown protocol" and
 * the user loses the page they were on (seen with baiduboxapp:// from Baidu
 * result pages). Keep the allow list explicit; unknown schemes are refused. */
static gboolean bb10_navigation_scheme_allowed(const char* uri)
{
    if(!uri || !*uri)return TRUE;               /* relative or empty: WebKit resolves it */
    /* Scan a scheme-shaped prefix. The old loop stopped on `n<=8` and then
     * tested uri[n] for ':', so a longer scheme ("baiduboxapp", 11 chars)
     * exited with uri[9]=='p', looked like "no scheme", and was allowed
     * through — the guard never ran on the one URI it existed for. */
    gsize n=0;
    while(uri[n] && n<=32){
        char c=uri[n];
        if(c==':')break;
        if(!(g_ascii_isalnum(c)||c=='+'||c=='-'||c=='.'))return TRUE; /* '/', '?', '#': a path */
        ++n;
    }
    if(uri[n]!=':')return TRUE;                 /* no scheme at all */
    if(n==0 || n>8)return FALSE;                /* empty or longer than any scheme we accept */
    char scheme[9];
    for(gsize i=0;i<n;++i)scheme[i]=(char)g_ascii_tolower(uri[i]);
    scheme[n]='\0';
    return !g_strcmp0(scheme,"http")||!g_strcmp0(scheme,"https")||!g_strcmp0(scheme,"about")
        || !g_strcmp0(scheme,"data")||!g_strcmp0(scheme,"blob")||!g_strcmp0(scheme,"file");
}
/* Reload the page an app-scheme beacon displaced. Only used when nothing is
 * committed, so a page that was already showing is never disturbed. */
typedef struct { void* browser;char* uri; } BB10RecoverLoad;
static void free_recover_load(gpointer data)
{
    BB10RecoverLoad* r=data;g_free(r->uri);g_free(r);
}
static gboolean recover_load_cb(gpointer data)
{
    BB10RecoverLoad* r=data;BrowserProbe* b=r->browser;
    b->recovery_source=0;
    const char* current=b->webview?webkit_web_view_get_uri(b->webview):NULL;
    if(b->webview && (!current||!*current) && !webkit_web_view_is_loading(b->webview)){
        if(!b->incognito && g_getenv("BB10_RESEARCH_NAV_TRACE"))g_printerr("NAV_RECOVER uri=%s\n",r->uri);
        webkit_web_view_load_uri(b->webview,r->uri);
    }
    return G_SOURCE_REMOVE;
}
/* `notify` is 0 for navigations the page fired by itself (a script or a timer,
 * gesture=0). Those are beacons — Baidu fires one on every homepage load — and
 * telling the user "this link needs another app" for them would be noise; only
 * a link the user actually tapped is worth a message. Both are logged. */
static void record_blocked_navigation(BrowserProbe* b,const char* uri,const char* source,int notify)
{
    if(!b->incognito && g_getenv("BB10_RESEARCH_NAV_TRACE"))g_printerr("NAV_BLOCKED source=%s notify=%d uri=%s\n",source,notify?1:0,uri?uri:"");
    if(!notify)return;
    g_free(b->blocked_uri);b->blocked_uri=g_strdup(uri?uri:"");
    if(!++b->blocked_serial)b->blocked_serial=1;
}
/* Pull the web page out of an app link. Both conventions seen in the wild put
 * a percent-encoded http(s) URL in a parameter: Baidu uses url=, Android's
 * intent:// uses S.browser_fallback_url=. Returns a decoded, verified URL or
 * NULL when the link carries nothing the browser could show. */
static char* app_link_web_target(const char* uri)
{
    static const char* keys[]={"url=","browser_fallback_url="};
    for(guint k=0;k<G_N_ELEMENTS(keys);++k){
        const char* p=g_strstr_len(uri,-1,keys[k]);
        while(p && p>uri && p[-1]!='?' && p[-1]!='&' && p[-1]!=';')p=g_strstr_len(p+1,-1,keys[k]);
        if(!p)continue;
        p+=strlen(keys[k]);
        gsize n=0;while(p[n] && p[n]!='&' && p[n]!='#')++n;
        if(!n)continue;
        char* encoded=g_strndup(p,n);
        char* decoded=g_uri_unescape_string(encoded,NULL);
        g_free(encoded);
        if(decoded && (g_str_has_prefix(decoded,"http://")||g_str_has_prefix(decoded,"https://")))return decoded;
        g_free(decoded);
    }
    return NULL;
}
/* Refuse the navigation before it starts. Only main-frame navigations and
 * window.open() are inspected; subresources keep their default policy so an
 * image served from another scheme is not turned into a page-level error.
 *
 * The log records who asked for it. A page that fires the scheme from script
 * (Baidu's mobile results call baiduboxapp:// to hand the tap to its own app)
 * arrives with gesture=0; a link the user actually tapped arrives with
 * gesture=1 and its own redirect flag. Without that split, "Baidu popped up an
 * app" is a symptom with no author. */
static gboolean decide_policy(WebKitWebView* webview,WebKitPolicyDecision* decision,WebKitPolicyDecisionType type,gpointer data)
{
    BrowserProbe* b=data;
    if(type==WEBKIT_POLICY_DECISION_TYPE_RESPONSE && download_observer){
        WebKitResponsePolicyDecision* response=WEBKIT_RESPONSE_POLICY_DECISION(decision);
        guint status=webkit_uri_response_get_status_code(webkit_response_policy_decision_get_response(response));
        if(webkit_response_policy_decision_is_main_frame_main_resource(response)
            && !webkit_response_policy_decision_is_mime_type_supported(response)
            && status>=200 && status<300 && status!=204 && status!=205){
            webkit_policy_decision_download(decision);
            return TRUE;
        }
    }
    if(type!=WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION && type!=WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION)return FALSE;
    WebKitNavigationAction* action=webkit_navigation_policy_decision_get_navigation_action(WEBKIT_NAVIGATION_POLICY_DECISION(decision));
    WebKitURIRequest* request=action?webkit_navigation_action_get_request(action):NULL;
    const char* uri=request?webkit_uri_request_get_uri(request):NULL;
    /* Record the decision even when it is allowed. Without this line a refused
     * app link that bypasses the policy (session restore, an unsupported-URL
     * short cut) looks identical to one we never saw. */
    if(!b->incognito && g_getenv("BB10_RESEARCH_NAV_TRACE") && action)g_printerr("NAV_POLICY type=%d gesture=%d redirect=%d window=%d uri=%s\n",
        (int)type,webkit_navigation_action_is_user_gesture(action)?1:0,
        webkit_navigation_action_is_redirect(action)?1:0,
        type==WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION?1:0,uri?uri:"");
    if(bb10_navigation_scheme_allowed(uri))return FALSE;
    webkit_policy_decision_ignore(decision);
    if(!b->incognito && action && g_getenv("BB10_RESEARCH_NAV_TRACE"))g_printerr("NAV_BLOCKED_DETAIL gesture=%d redirect=%d window=%d type=%d from=%s\n",
        webkit_navigation_action_is_user_gesture(action)?1:0,
        webkit_navigation_action_is_redirect(action)?1:0,
        type==WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION?1:0,
        (int)webkit_navigation_action_get_navigation_type(action),
        webview?webkit_web_view_get_uri(webview):"");
    /* Prefer the page the link was really about: "open in app" wrappers exist
     * to move the tap into another client, but the destination is ordinary
     * web content this browser can render. */
    char* target=uri?app_link_web_target(uri):NULL;
    if(target){
        g_free(b->unwrap_uri);b->unwrap_uri=target;
        if(!++b->unwrap_serial)b->unwrap_serial=1;
        if(!b->incognito && g_getenv("BB10_RESEARCH_NAV_TRACE"))g_printerr("NAV_UNWRAP uri=%s target=%s serial=%u\n",uri?uri:"",b->unwrap_uri,b->unwrap_serial);
        return TRUE;
    }
    int notify=(action && webkit_navigation_action_is_user_gesture(action))?1:0;
    record_blocked_navigation(b,uri,"page",notify);
    /* Refusing the navigation does not always save the load it displaced: the
     * new (unrenderable) navigation is already provisional when we are asked,
     * and the page that was loading gets cancelled with it. If nothing was
     * committed yet, put the host's last target back after the dust settles. */
    const char* current=webview?webkit_web_view_get_uri(webview):NULL;
    gboolean already=b->recovered_for && !g_strcmp0(b->recovered_for,b->requested_uri);
    /* A page that is still loading must not be "recovered": Baidu fires a
     * baiduboxapp:// beacon during its homepage load, and a bare empty
     * get_uri() at that moment would reload the page underneath the user,
     * stealing the focus the instant it lands (search box "focuses then
     * loses it"). Only a truly displaced load — nothing loading — is put back. */
    if((!current||!*current) && b->requested_uri && !already
        && !webkit_web_view_is_loading(webview)
        && bb10_navigation_scheme_allowed(b->requested_uri)){
        BB10RecoverLoad* r=g_new0(BB10RecoverLoad,1);
        r->browser=b;r->uri=g_strdup(b->requested_uri);
        g_free(b->recovered_for);b->recovered_for=g_strdup(b->requested_uri);
        if(b->recovery_source)g_source_remove(b->recovery_source);
        b->recovery_source=g_timeout_add_full(G_PRIORITY_DEFAULT,500,recover_load_cb,r,free_recover_load);
    }
    return TRUE;
}
/* window.open()/target=_blank: no second view exists, so the request is
 * handed to the host (which opens a tab) and no view is returned. Only
 * user-initiated requests are recorded; others are dropped like a blocked
 * popup. */
static WebKitWebView* create_window(WebKitWebView* webview,WebKitNavigationAction* action,gpointer data)
{
    BrowserProbe* b=data;
    WebKitURIRequest* request=action ? webkit_navigation_action_get_request(action) : NULL;
    const char* uri=request ? webkit_uri_request_get_uri(request) : NULL;
    if(uri && *uri && webkit_navigation_action_is_user_gesture(action) && bb10_navigation_scheme_allowed(uri)){
        g_free(b->new_window_uri);b->new_window_uri=g_strdup(uri);
        if(!++b->new_window_serial)b->new_window_serial=1;
    }
    return NULL;
}
static void option_menu_release(BrowserProbe* b)
{
    WebKitOptionMenu* menu=b->option_menu;b->option_menu=NULL;b->option_serial=0;
    if(menu){g_signal_handlers_disconnect_by_data(menu,b);g_object_unref(menu);}
}
/* WebKit closed the popup itself (navigation, element removed, view hidden)
 * or our own webkit_option_menu_close() completed. */
static void option_menu_closed(WebKitOptionMenu* menu,gpointer data)
{BrowserProbe* b=data;if(b->option_menu==menu){g_printerr("OPTION_MENU closed_by_webkit serial=%u\n",b->option_serial);option_menu_release(b);}}
static gboolean show_option_menu(WebKitWebView* webview,WebKitOptionMenu* menu,WebKitRectangle* rectangle,gpointer data)
{
    (void)webview;(void)rectangle;BrowserProbe* b=data;
    /* One popup per view; WebKit cancels tracking before showing another, but
     * never keep two. Returning FALSE makes WebKit treat it as not shown. */
    if(b->option_menu){g_printerr("BB10 option menu rejected: pending=%u\n",b->option_serial);return FALSE;}
    if(!webkit_option_menu_get_n_items(menu))return FALSE;
    if(!b->option_next)b->option_next=1;
    b->option_menu=g_object_ref(menu);b->option_serial=b->option_next++;
    g_signal_connect(menu,"close",G_CALLBACK(option_menu_closed),b);
    return TRUE;
}
static void option_menu_cancel(BrowserProbe* b)
{
    /* Ends the popup without a change. Release first so our "close" handler
     * only ever reports closes that WebKit initiated. */
    WebKitOptionMenu* menu=b->option_menu;
    if(menu){g_object_ref(menu);option_menu_release(b);webkit_option_menu_close(menu);g_object_unref(menu);}
}
static void dialog_abandon(BrowserProbe* b)
{
    /* Completes the dialog with WebKit's defaults; the host sees no pending
     * serial on its next poll and must dismiss its own dialog. */
    WebKitScriptDialog* dialog=b->dialog;b->dialog=NULL;b->dialog_serial=0;b->dialog_offer_suppress=0;
    bb10_script_dialog_abandon(&b->dialog_policy);
    if(dialog){webkit_script_dialog_close(dialog);webkit_script_dialog_unref(dialog);}
}
static int dialog_type(WebKitScriptDialogType type)
{
    switch(type){
    case WEBKIT_SCRIPT_DIALOG_ALERT:return BB10_SCRIPT_DIALOG_ALERT;
    case WEBKIT_SCRIPT_DIALOG_CONFIRM:return BB10_SCRIPT_DIALOG_CONFIRM;
    case WEBKIT_SCRIPT_DIALOG_PROMPT:return BB10_SCRIPT_DIALOG_PROMPT;
    case WEBKIT_SCRIPT_DIALOG_BEFORE_UNLOAD_CONFIRM:return BB10_SCRIPT_DIALOG_BEFORE_UNLOAD;
    }
    return 0;
}
static gboolean script_dialog(WebKitWebView* webview,WebKitScriptDialog* dialog,gpointer data)
{
    (void)webview;BrowserProbe* b=data;unsigned serial=0;int offer=0;
    BB10ScriptDialogDecision decision=bb10_script_dialog_offer(&b->dialog_policy,dialog_type(webkit_script_dialog_get_dialog_type(dialog)),&serial,&offer);
    if(decision==BB10_SCRIPT_DIALOG_SHOW){
        b->dialog=webkit_script_dialog_ref(dialog);b->dialog_serial=serial;b->dialog_offer_suppress=offer;return TRUE;
    }
    if(decision==BB10_SCRIPT_DIALOG_REJECT)g_printerr("BB10 script dialog rejected: type=%d pending=%u\n",(int)webkit_script_dialog_get_dialog_type(dialog),b->dialog_serial);
    /* Handled without a reference: WebKit completes it with its defaults
     * (alert dismissed, confirm false, prompt null). */
    return TRUE;
}
static void load_changed(WebKitWebView* webview,WebKitLoadEvent event,gpointer data)
{
    BrowserProbe* b=data;
    if(g_getenv("BB10_RESEARCH_NAV_TRACE"))
        g_printerr("NAV_LOAD time_ms=%" G_GINT64_FORMAT " phase=%d\n",g_get_monotonic_time()/1000,(int)event);
    if(event==WEBKIT_LOAD_STARTED){
        b->finished=0;b->failed=0;b->tls_errors=0;
        b->displaying_error_page = b->starting_error_page;
        b->starting_error_page = FALSE;
    }
    else if(event==WEBKIT_LOAD_COMMITTED){
        g_object_set_data(G_OBJECT(webview),"bb10-home-snapshot",NULL);
        if(webkit_web_view_get_magnification(webview)!=1.0)webkit_web_view_set_magnification(webview,1.0);
        bb10_script_dialog_page_changed(&b->dialog_policy);
        if(!++b->commit_serial)b->commit_serial=1;
    }else if(event==WEBKIT_LOAD_FINISHED)b->finished=1;
}

static void main_resource_sent(WebKitWebResource* resource,WebKitURIRequest* request,
    WebKitURIResponse* redirected,gpointer serial)
{
    (void)resource;(void)request;
    g_printerr("NAV_MAIN time_ms=%" G_GINT64_FORMAT " serial=%u phase=sent redirect=%d\n",
        g_get_monotonic_time()/1000,GPOINTER_TO_UINT(serial),redirected!=NULL);
}

static void main_resource_response(WebKitWebResource* resource,GParamSpec* property,gpointer serial)
{
    (void)property;
    WebKitURIResponse* response=webkit_web_resource_get_response(resource);
    if(response)g_printerr("NAV_MAIN time_ms=%" G_GINT64_FORMAT " serial=%u phase=response status=%u\n",
        g_get_monotonic_time()/1000,GPOINTER_TO_UINT(serial),webkit_uri_response_get_status_code(response));
}

static void main_resource_finished(WebKitWebResource* resource,gpointer serial)
{
    (void)resource;
    g_printerr("NAV_MAIN time_ms=%" G_GINT64_FORMAT " serial=%u phase=finished\n",
        g_get_monotonic_time()/1000,GPOINTER_TO_UINT(serial));
}

static void resource_load_started(WebKitWebView* webview,WebKitWebResource* resource,
    WebKitURIRequest* request,gpointer data)
{
    (void)request;
    if(resource!=webkit_web_view_get_main_resource(webview))return;
    BrowserProbe* b=data;
    unsigned serial=++b->main_resource_serial;
    g_printerr("NAV_MAIN time_ms=%" G_GINT64_FORMAT " serial=%u phase=started\n",g_get_monotonic_time()/1000,serial);
    g_signal_connect(resource,"sent-request",G_CALLBACK(main_resource_sent),GUINT_TO_POINTER(serial));
    g_signal_connect(resource,"notify::response",G_CALLBACK(main_resource_response),GUINT_TO_POINTER(serial));
    g_signal_connect(resource,"finished",G_CALLBACK(main_resource_finished),GUINT_TO_POINTER(serial));
}
static gboolean load_failed(WebKitWebView* webview,WebKitLoadEvent event,const char* uri,GError* error,gpointer data)
{
    (void)webview;(void)event;BrowserProbe* b=data;
    if(!b->incognito)g_printerr("WebKit load failed: %s uri=%s\n",error ? error->message : "unknown",uri?uri:"");
    /* A stopped or superseded load is not an error to show, and must not leave
     * the view marked failed: a redirect that replaced this load would
     * otherwise make a perfectly good page report "failed" until the next one
     * starts. */
    if(!error || g_error_matches(error,WEBKIT_NETWORK_ERROR,WEBKIT_NETWORK_ERROR_CANCELLED) ||
       g_error_matches(error,WEBKIT_POLICY_ERROR,WEBKIT_POLICY_ERROR_FRAME_LOAD_INTERRUPTED_BY_POLICY_CHANGE) ||
       g_error_matches(error,WEBKIT_MEDIA_ERROR,WEBKIT_MEDIA_ERROR_WILL_HANDLE_LOAD))return FALSE;
    b->failed=1;
    g_free(b->failure_uri);g_free(b->failure_message);
    b->failure_uri=g_strdup(uri ? uri : "");b->failure_message=g_strdup(error->message ? error->message : "");
    b->failure_kind=b->tls_errors ? 2 : 1;b->failure_tls=b->tls_errors;
    if(!++b->failure_serial)b->failure_serial=1;
    /* With host error pages enabled, suppress WebKit's bare default page;
     * the host loads its own through ..._show_error_page(). */
    return b->error_pages ? TRUE : FALSE;
}
static gboolean load_tls_failed(WebKitWebView* webview,const char* uri,GTlsCertificate* certificate,GTlsCertificateFlags errors,gpointer data)
{(void)webview;(void)uri;(void)certificate;((BrowserProbe*)data)->tls_errors=(unsigned)errors;if(g_getenv("BB10_RESEARCH_TLS_TRACE"))g_printerr("BB10 TLS verification flags=%u\n",(unsigned)errors);return FALSE;}
static void web_process_terminated(WebKitWebView* webview,WebKitWebProcessTerminationReason reason,gpointer data)
{
    BrowserProbe* b=data;
    /* A terminated page cannot complete its pending load. Expose failure to
     * the host immediately; a subsequent LOAD_STARTED clears this state. */
    b->failed=1;b->finished=1;
    dialog_abandon(b);option_menu_cancel(b);
    if (b->error_pages && reason != WEBKIT_WEB_PROCESS_TERMINATED_BY_API
        && !b->starting_error_page && !b->displaying_error_page) {
        g_free(b->failure_uri);
        g_clear_pointer(&b->failure_message, g_free);
        const char* uri = webkit_web_view_get_uri(webview);
        b->failure_uri = g_strdup(uri ? uri : "about:blank");
        b->failure_kind = 3;
        b->failure_tls = 0;
        if (!++b->failure_serial)
            b->failure_serial = 1;
    }
    g_printerr("BB10_WEB_PROCESS_TERMINATED reason=%d failed=%d finished=%d\n",(int)reason,b->failed,b->finished);
}
static void rendered(WPEView* view,WPEBuffer* buffer,gpointer data)
{(void)view;(void)buffer;((BrowserProbe*)data)->frames++;}
/* A UA selects a site's server-side variant; zoom additionally changes the
 * CSS viewport. Neither can guarantee that every site has a mobile layout. */
static void set_desktop_mode(BrowserProbe* b,int desktop)
{
    static const char mobile[]="Mozilla/5.0 (iPhone; CPU iPhone OS 17_5 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/17.5 Mobile/15E148 Safari/604.1";
    static const char desktop_ua[]="Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/17.5 Safari/605.1.15";
    WebKitSettings* settings = webkit_web_view_get_settings(b->webview);
    webkit_settings_set_user_agent(settings, desktop ? desktop_ua : mobile);
    /* The Q10's 720x720 panel is only 3.1 inches, so at devicePixelRatio 1 a
     * 16 px page font is physically tiny. Enlarge text only (zoom-text-only):
     * the layout keeps its width and images their size, only the glyphs grow,
     * which is what a small high-DPI screen needs — not the pinch-zoom that
     * shrinks the viewport and reflows the page. The desktop variant keeps a
     * compact whole-page zoom so a full desktop layout still fits. Overridable
     * via BB10_RESEARCH_TEXT_ZOOM so the value can be tuned on device without
     * a rebuild. */
    static double text_zoom = 0.0;
    if (text_zoom <= 0.0) {
        const char* env = g_getenv("BB10_RESEARCH_TEXT_ZOOM");
        text_zoom = env ? g_ascii_strtod(env, NULL) : 1.1;
        if (text_zoom < 0.5 || text_zoom > 4.0)
            text_zoom = 1.1;
    }
    b->desktop=desktop;
    webkit_settings_set_zoom_text_only(settings, desktop ? FALSE : TRUE);
    if(!desktop)webkit_web_view_set_zoom_level(b->webview,text_zoom);
    const int percent=b->layout_zoom_percent?b->layout_zoom_percent:100;
    bb10_webkit_web_view_set_layout_zoom(b->webview,(desktop?0.65:1.0)*percent/100);
}
BB10_RESEARCH_API int bb10_research_browser_probe_set_layout_zoom(void* handle,int percent)
{
    BrowserProbe* b=handle;
    if(!b||!b->webview||percent<50||percent>200)return 0;
    b->layout_zoom_percent=percent;
    bb10_webkit_web_view_set_layout_zoom(b->webview,(b->desktop?0.65:1.0)*percent/100);
    return 1;
}
BB10_RESEARCH_API double bb10_research_browser_probe_magnification(void* handle)
{
    BrowserProbe* b=handle;
    return b&&b->webview?webkit_web_view_get_magnification(b->webview):1.0;
}
BB10_RESEARCH_API int bb10_research_browser_probe_magnify_at(void* handle,double scale,int x,int y)
{
    BrowserProbe* b=handle;
    if(!b||!b->webview||!b->view||!isfinite(scale)||scale<1.0||scale>4.0)return 0;
    const int width=wpe_view_get_width(b->view),height=wpe_view_get_height(b->view);
    if(width<=0||height<=0)return 0;
    /* WebPage converts the negated origin through the current scroll offset,
     * then multiplies by new/old scale. Pass the displacement needed to keep
     * the focal point fixed, rather than passing its absolute position. */
    const double displacement=webkit_web_view_get_magnification(b->webview)/scale-1.0;
    bb10_webkit_web_view_scale_at(b->webview,scale,
        lround(CLAMP(x,0,width-1)*displacement),lround(CLAMP(y,0,height-1)*displacement));
    return 1;
}
BB10_RESEARCH_API int bb10_research_browser_probe_magnification_ready(void* handle)
{
    BrowserProbe* b=handle;
    if(!b||!b->webview)return 0;
    gpointer request=g_object_get_data(G_OBJECT(b->webview),"bb10-scale-request");
    return request && request==g_object_get_data(G_OBJECT(b->webview),"bb10-scale-ready");
}
static gboolean ensure_fcc_world(WebKitWebView* view);
/* The mobile Baidu feed schedules a one-shot scrollTo(0,0) when it initializes.
 * On a slow load the user can already be reading further down the feed.
 * Match only that startup callback and remove the observer after startup. */
static void install_baidu_feed_scroll_quirk(WebKitWebView* view)
{
    const char* pages[] = { "https://www.baidu.com/*", NULL };
    static const char source[] =
        "(() => {\n"
        "    const home = () => location.pathname === '/' && !location.search && !location.hash;\n"
        "    if (!home()) return;\n"
        "    const schedule = window.setTimeout;\n"
        "    let startY, userScrolled = false;\n"
        "    const passive = {capture:true, passive:true};\n"
        "    function start(e) {\n"
        "        startY = e.isTrusted && e.touches.length === 1 ? e.touches[0].clientY : undefined;\n"
        "    }\n"
        "    function move(e) {\n"
        "        if (e.isTrusted && startY !== undefined && e.touches.length === 1 &&\n"
        "            Math.abs(e.touches[0].clientY - startY) >= 5) userScrolled = true;\n"
        "    }\n"
        "    function cleanup() {\n"
        "        if (window.setTimeout === watch) window.setTimeout = schedule;\n"
        "        window.removeEventListener('touchstart', start, true);\n"
        "        window.removeEventListener('touchmove', move, true);\n"
        "        window.removeEventListener('pagehide', cleanup);\n"
        "    }\n"
        "    function watch(fn, delay, ...args) {\n"
        "        if (delay !== 300 || typeof fn !== 'function' ||\n"
        "            !/^function\\s*\\(\\s*\\)\\s*\\{\\s*window\\.scrollTo\\(0,\\s*0\\);?\\s*\\}$/.test(Function.prototype.toString.call(fn)) ||\n"
        "            !/https:\\/\\/ms\\.bdstatic\\.com\\/se\\/wiseindex\\/bottom-script\\/wise\\/static\\/start\\/index-[\\da-f]+\\.js[:?]/.test(new Error().stack || ''))\n"
        "            return Reflect.apply(schedule, this, arguments);\n"
        "        if (window.setTimeout === watch) window.setTimeout = schedule;\n"
        "        return Reflect.apply(schedule, this, [function() {\n"
        "            const keepPosition = userScrolled && home() && window.scrollY > 0;\n"
        "            cleanup();\n"
        "            if (!keepPosition) return Reflect.apply(fn, this, arguments);\n"
        "        }, delay, ...args]);\n"
        "    }\n"
        "    window.addEventListener('touchstart', start, passive);\n"
        "    window.addEventListener('touchmove', move, passive);\n"
        "    window.addEventListener('pagehide', cleanup, {once:true});\n"
        "    window.setTimeout = watch;\n"
        "    window.addEventListener('load', () => schedule.call(window, cleanup, 15000), {once:true});\n"
        "})();\n";
    WebKitUserScript* script = webkit_user_script_new(source, WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START, pages, NULL);
    webkit_user_content_manager_add_script(webkit_web_view_get_user_content_manager(view), script);
    webkit_user_script_unref(script);
}
/* An ephemeral diagnostic can collect test traces. Incognito user pages never opt in. */
typedef enum { SESSION_NORMAL, SESSION_INCOGNITO, SESSION_EPHEMERAL_PROBE } BrowserSessionMode;
static BrowserSessionMode probe_session_mode(void)
{return !g_strcmp0(g_getenv("BB10_RESEARCH_EPHEMERAL"),"1")?SESSION_EPHEMERAL_PROBE:SESSION_NORMAL;}
static void* create_browser(const char* group,const char* id,int width,int height,BrowserSessionMode mode)
{
    BrowserProbe* b=g_new0(BrowserProbe,1);GError* error=NULL;
    const gboolean ephemeral=mode!=SESSION_NORMAL,incognito=mode==SESSION_INCOGNITO;
    b->incognito=incognito;
    bb10_script_dialog_policy_init(&b->dialog_policy);
    b->display=id ? bb10_wpe_display_new_identified(group,id) : bb10_wpe_display_new(NULL);
    if(!b->display || !wpe_display_connect(b->display,&error))goto fail;
    /* The shell reads the same boundary before forwarding finger motion. */
    if(!wpe_settings_set_uint32(wpe_display_get_settings(b->display),WPE_SETTING_DRAG_THRESHOLD,
        12,WPE_SETTINGS_SOURCE_APPLICATION,&error))goto fail;
    if(ephemeral){
        WebKitNetworkSession* session=webkit_network_session_new_ephemeral();
        if(!session)goto fail;
        b->webview=g_object_new(WEBKIT_TYPE_WEB_VIEW,"display",b->display,"network-session",session,NULL);
        g_object_unref(session);
    } else b->webview=g_object_new(WEBKIT_TYPE_WEB_VIEW,"display",b->display,NULL);
    if(!b->webview || webkit_network_session_is_ephemeral(webkit_web_view_get_network_session(b->webview))!=ephemeral)goto fail;
    ensure_fcc_world(b->webview);
    install_baidu_feed_scroll_quirk(b->webview);
    if(!incognito)install_login_widget_observer(b->webview);
    if(!ephemeral){
        /* Keep cookies (logins) across restarts in the app's data directory. */
        WebKitNetworkSession* session=webkit_web_view_get_network_session(b->webview);
        char* directory=g_build_filename(g_get_user_data_dir(),"bb10-browser",(char*)NULL);
        char* cookies=g_build_filename(directory,"cookies.sqlite",(char*)NULL);
        if(session && g_mkdir_with_parents(directory,0700)==0){
            WebKitCookieManager* manager=webkit_network_session_get_cookie_manager(session);
            if(!g_object_get_data(G_OBJECT(manager),"bb10-storage-configured")){
                webkit_cookie_manager_set_persistent_storage(manager,cookies,WEBKIT_COOKIE_PERSISTENT_STORAGE_SQLITE);
                g_object_set_data(G_OBJECT(manager),"bb10-storage-configured",GINT_TO_POINTER(1));
            }
        }else g_printerr("BB10 cookie storage unavailable; cookies last for this run only\n");
        g_free(cookies);g_free(directory);
    }
    set_desktop_mode(b,0);
    g_signal_connect(b->webview,"load-changed",G_CALLBACK(load_changed),b);
    if(!incognito && g_getenv("BB10_RESEARCH_NAV_TRACE"))
        g_signal_connect(b->webview,"resource-load-started",G_CALLBACK(resource_load_started),b);
    g_signal_connect(b->webview,"load-failed",G_CALLBACK(load_failed),b);
    g_signal_connect(b->webview,"web-process-terminated",G_CALLBACK(web_process_terminated),b);
    g_signal_connect(b->webview,"load-failed-with-tls-errors",G_CALLBACK(load_tls_failed),b);
    g_signal_connect(b->webview,"script-dialog",G_CALLBACK(script_dialog),b);
    g_signal_connect(b->webview,"show-option-menu",G_CALLBACK(show_option_menu),b);
    g_signal_connect(b->webview,"create",G_CALLBACK(create_window),b);
    g_signal_connect(b->webview,"decide-policy",G_CALLBACK(decide_policy),b);
    /* Before any load: an empty back/forward list to reset to for new tabs. */
    b->blank_session=webkit_web_view_get_session_state(b->webview);
    b->view=bb10_wpe_display_ref_last_view(b->display);
    if(!b->view)goto fail;
    g_signal_connect(b->view,"buffer-rendered",G_CALLBACK(rendered),b);
    if(id){wpe_view_resized(b->view,width,height);wpe_view_map(b->view);}
    observe_session_downloads(b->webview);
    wpe_display_set_primary(b->display);
    return b;
fail:
    if(b->blank_session)webkit_web_view_session_state_unref(b->blank_session);
    g_clear_error(&error);g_clear_object(&b->view);g_clear_object(&b->webview);g_clear_object(&b->display);g_free(b);return NULL;
}
BB10_RESEARCH_API int bb10_research_browser_probe_prepare_window(void* handle,int width,int height)
{
    BrowserProbe* b=handle;
    return b && bb10_wpe_view_prepare_window(b->view,width,height);
}
BB10_RESEARCH_API void* bb10_research_browser_probe_new(void)
{return create_browser(NULL,NULL,0,0,probe_session_mode());}
BB10_RESEARCH_API void* bb10_research_browser_probe_new_identified(const char* group,const char* id,int width,int height)
{if(!group || !id || width<=0 || height<=0)return NULL;return create_browser(group,id,width,height,probe_session_mode());}
BB10_RESEARCH_API void* bb10_research_browser_probe_new_session(const char* group,const char* id,int width,int height,int incognito)
{
    if(incognito!=0 && incognito!=1)return NULL;
    BrowserSessionMode mode=incognito?SESSION_INCOGNITO:SESSION_NORMAL;
    if(!group && !id)return create_browser(NULL,NULL,0,0,mode);
    if(!group || !id || width<=0 || height<=0)return NULL;
    return create_browser(group,id,width,height,mode);
}
BB10_RESEARCH_API int bb10_research_browser_probe_identified(void* handle,const char* group,const char* id)
{BrowserProbe* b=handle;return b && bb10_wpe_view_native_matches(b->view,group,id);}
BB10_RESEARCH_API void bb10_research_browser_probe_resize(void* handle,int width,int height)
{BrowserProbe* b=handle;if(b && width>0 && height>0)wpe_view_resized(b->view,width,height);}
BB10_RESEARCH_API int bb10_research_browser_probe_native_visible(void* handle,int visible)
{BrowserProbe* b=handle;return b && bb10_wpe_view_set_native_visible(b->view,visible);}
BB10_RESEARCH_API int bb10_research_browser_probe_focus(void* handle,int focused)
{
    BrowserProbe* b=handle;if(!b || !b->view || (focused!=0 && focused!=1))return 0;
    if(focused){bb10_wpe_display_sync_clipboard(b->display);wpe_view_focus_in(b->view);}else {b->screen_alt_down=b->screen_alt_key_down=0;memset(b->keypad_down,0,sizeof(b->keypad_down));wpe_view_focus_out(b->view);}
    return 1;
}
BB10_RESEARCH_API int bb10_research_browser_probe_reclaim_ime(void* handle)
{
    BrowserProbe* b=handle;
    if(!b || !b->display)return 0;
    WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(b->display);
    gboolean reclaimed=bb10_wpe_ime_reclaim_focus(context);
    g_clear_object(&context);
    return reclaimed;
}
BB10_RESEARCH_API int bb10_research_browser_probe_native_size(void* handle,int width,int height)
{BrowserProbe* b=handle;return b && bb10_wpe_view_native_matches_size(b->view,width,height);}
BB10_RESEARCH_API int bb10_research_browser_probe_native_sample(void* handle,unsigned char pixel[4],int* visible)
{BrowserProbe* b=handle;return b && bb10_wpe_view_native_sample(b->view,pixel,visible);}
/* Pixels of the frame on screen, for the selection magnifier: premultiplied
 * ARGB8888, dst_stride bytes per row. Only this process's own window is
 * read. Returns 1 and fills view_width/view_height on success. */
BB10_RESEARCH_API int bb10_research_browser_probe_frame_region(void* handle,int x,int y,int w,int h,
                                                              unsigned char* dst,int dst_stride,int* view_width,int* view_height)
{BrowserProbe* b=handle;return b && bb10_wpe_view_frame_region(b->view,x,y,w,h,dst,dst_stride,view_width,view_height);}

typedef struct {
    unsigned serial;
    gboolean complete;
    WebKitImage* image;
} BrowserSnapshot;

enum { HomeThumbnailSide=180 };

static void browser_snapshot_free(gpointer data)
{
    BrowserSnapshot* snapshot=data;
    g_clear_object(&snapshot->image);
    g_free(snapshot);
}

static void browser_snapshot_ready(GObject* view,GAsyncResult* result,gpointer data,const char* key)
{
    WebKitImage* image=webkit_web_view_get_snapshot_finish(WEBKIT_WEB_VIEW(view),result,NULL);
    BrowserSnapshot* snapshot=g_object_get_data(view,key);
    if(snapshot&&snapshot->serial==GPOINTER_TO_UINT(data)){
        snapshot->image=g_steal_pointer(&image);
        snapshot->complete=TRUE;
    }
    g_clear_object(&image);
}
static void home_snapshot_ready(GObject* view,GAsyncResult* result,gpointer data)
{browser_snapshot_ready(view,result,data,"bb10-home-snapshot");}

static void pinch_snapshot_ready(GObject* view,GAsyncResult* result,gpointer data)
{browser_snapshot_ready(view,result,data,"bb10-pinch-snapshot");}

static void store_snapshot(WebKitWebView* view,const char* key,unsigned serial)
{
    BrowserSnapshot* snapshot=g_new0(BrowserSnapshot,1);
    snapshot->serial=serial;
    g_object_set_data_full(G_OBJECT(view),key,snapshot,browser_snapshot_free);
}

BB10_RESEARCH_API int bb10_research_browser_probe_home_snapshot_request(void* handle,unsigned commit)
{
    BrowserProbe* b=handle;
    if(!b||!b->webview||!commit||commit!=b->commit_serial||!b->finished||b->failed)return 0;
    int width=wpe_view_get_width(b->view),height=wpe_view_get_height(b->view);
    int side=MIN(width,height);
    if(side<=0)return 0;
    store_snapshot(b->webview,"bb10-home-snapshot",commit);
    /* A finished load may still have the preceding document's Screen buffer.
     * Paint the committed document directly into a tile-sized bitmap. */
    bb10_webkit_web_view_get_pinch_snapshot(b->webview,(width-side)/2,0,side,side,
        HomeThumbnailSide,HomeThumbnailSide,home_snapshot_ready,GUINT_TO_POINTER(commit));
    return 1;
}

BB10_RESEARCH_API int bb10_research_browser_probe_pinch_snapshot_request(void* handle,unsigned serial,
    int x,int y,int width,int height,int pixel_width,int pixel_height)
{
    BrowserProbe* b=handle;
    if(!b||!b->webview||!serial||x>0||y>0||x < -8192||y < -8192||
        width<1||height<1||width>8192||height>8192||pixel_width<1||pixel_height<1||
        pixel_width>2048||pixel_height>2048||b->failed)return 0;
    BrowserSnapshot* pending=g_object_get_data(G_OBJECT(b->webview),"bb10-pinch-snapshot");
    if(pending&&!pending->complete)return -1;
    store_snapshot(b->webview,"bb10-pinch-snapshot",serial);
    bb10_webkit_web_view_get_pinch_snapshot(b->webview,x,y,width,height,pixel_width,pixel_height,
        pinch_snapshot_ready,GUINT_TO_POINTER(serial));
    return 1;
}

/* Borrowed pixels are copied synchronously on the browser's main context. */
static int snapshot_pixels(BrowserProbe* b,const char* key,unsigned serial,
    const unsigned char** pixels,int* width,int* height,int* stride)
{
    if(!b||!b->webview||!pixels||!width||!height||!stride)return 0;
    BrowserSnapshot* snapshot=g_object_get_data(G_OBJECT(b->webview),key);
    if(!snapshot||snapshot->serial!=serial)return 0;
    if(!snapshot->complete)return -1;
    if(!snapshot->image)return 0;
    const guint w=webkit_image_get_width(snapshot->image);
    const guint h=webkit_image_get_height(snapshot->image);
    const guint pitch=webkit_image_get_stride(snapshot->image);
    GBytes* bytes=webkit_image_as_bytes(snapshot->image);
    if(!w||!h||w>2048||h>2048||pitch<w*4||pitch>16384||
        !bytes||g_bytes_get_size(bytes)<(gsize)pitch*h)return 0;
    *pixels=g_bytes_get_data(bytes,NULL);
    *width=(int)w;*height=(int)h;*stride=(int)pitch;
    return 1;
}
BB10_RESEARCH_API int bb10_research_browser_probe_home_snapshot_result(void* handle,unsigned commit,
    const unsigned char** pixels,int* width,int* height,int* stride)
{
    BrowserProbe* b=handle;
    if(!b||commit!=b->commit_serial)return 0;
    const int status=snapshot_pixels(b,"bb10-home-snapshot",commit,pixels,width,height,stride);
    return status==1&&(*width<64||*height<64)?0:status;
}
BB10_RESEARCH_API void bb10_research_browser_probe_release_home_snapshot(void* handle,unsigned commit)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview)return;
    BrowserSnapshot* current=g_object_get_data(G_OBJECT(b->webview),"bb10-home-snapshot");
    if(current && current->serial==commit)
        g_object_set_data(G_OBJECT(b->webview),"bb10-home-snapshot",NULL);
}
BB10_RESEARCH_API int bb10_research_browser_probe_pinch_snapshot_result(void* handle,unsigned serial,
    const unsigned char** pixels,int* width,int* height,int* stride)
{return snapshot_pixels(handle,"bb10-pinch-snapshot",serial,pixels,width,height,stride);}

/* The auxiliary Cascades WebView is offline. Only a bounded, plain text field
 * from the top frame is mirrored. Keep the element and value in an isolated
 * world so a delayed native result cannot modify a replacement field. */
typedef struct {
    unsigned serial;
    char* sample;
} FccSnapshot;

static void free_fcc_snapshot(gpointer data)
{
    FccSnapshot* snapshot=data;
    g_free(snapshot->sample);
    g_free(snapshot);
}

static void unref_fcc_world(gpointer data)
{
    webkit_user_script_unref(data);
}

static void receive_fcc_snapshot(GObject* source,GAsyncResult* result,gpointer data)
{
    JSCValue* value=webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(source),result,NULL);
    FccSnapshot* snapshot=g_object_get_data(source,"bb10-fcc-snapshot");
    if(value && snapshot && snapshot->serial==GPOINTER_TO_UINT(data) && jsc_value_is_string(value))
        snapshot->sample=jsc_value_to_string(value);
    g_clear_object(&value);
}

static gboolean ensure_fcc_world(WebKitWebView* view)
{
    if(!g_object_get_data(G_OBJECT(view),"bb10-fcc-world")){
        /* Named evaluate_javascript worlds are held weakly. Keep a script
         * object as this view's owner of the world; no script is installed. */
        WebKitUserScript* world=webkit_user_script_new_for_world("",WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
            WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,"bb10-fcc",NULL,NULL);
        if(!world)return FALSE;
        g_object_set_data_full(G_OBJECT(view),"bb10-fcc-world",world,unref_fcc_world);
    }
    return TRUE;
}

BB10_RESEARCH_API void bb10_research_browser_probe_fcc_snapshot(void* handle,int x,int y,unsigned serial)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview || !b->view || !ensure_fcc_world(b->webview))return;
    const int width=wpe_view_get_width(b->view),height=wpe_view_get_height(b->view);
    if(width<=0 || height<=0)return;
    FccSnapshot* snapshot=g_new0(FccSnapshot,1);
    snapshot->serial=serial;
    g_object_set_data_full(G_OBJECT(b->webview),"bb10-fcc-snapshot",snapshot,free_fcc_snapshot);
    char* script=g_strdup_printf(
        "(()=>{"
        "const state=globalThis.bb10FCC||(globalThis.bb10FCC={keys:new WeakMap(),next:0});"
        "const v=visualViewport;"
        "const x=%d*v.width/%d,y=%d*v.height/%d;"
        "const serial=%u,hit=document.elementFromPoint(x,y),label=hit?.closest('label');"
        "const eligible=n=>n&&((n.tagName==='INPUT'&&(n.type==='text'||n.type==='search'))"
        "||n.tagName==='TEXTAREA')&&!n.disabled&&!n.readOnly&&n.value.length<=512"
        "&&!/password|credit|cc-|one-time-code/i.test(n.autocomplete||'')&&n.selectionStart!=null;"
        "let n=hit,moved=false;"
        "state.element=null;"
        // Wait for a label that opens its editor at a different position.
        "if(!eligible(n)&&(label||state.labelSerial===serial)){"
        "state.labelSerial=serial;n=document.activeElement;"
        "if(!eligible(n))return 'label-pending';moved=true;}"
        "if(!eligible(n))return hit?'unsupported|'+hit.tagName+'|'+(hit.tagName==='INPUT'?hit.type:''):'';"
        "if(!state.keys.has(n))state.keys.set(n,++state.next);"
        "const active=document.activeElement===n;"
        "const id=state.keys.get(n);"
        "if(!active)return id+'|0';"
        "const r=n.getBoundingClientRect(),s=getComputedStyle(n);"
        "if(!r.width||!r.height||r.right<=0||r.left>=v.width"
        "||r.bottom<=0||r.top>=v.height)return moved?'label-pending':'';"
        "let above=0,below=v.height,previous=null;"
        "const controls=document.querySelectorAll('input,textarea,[contenteditable]');"
        "for(let i=0;i<Math.min(controls.length,256);i++){"
        "const control=controls[i],q=control.getBoundingClientRect();"
        "if(control===n||control.disabled||!q.width||!q.height||q.right<=r.left||q.left>=r.right)continue;"
        "if(q.bottom<=r.top&&q.bottom>above){above=q.bottom;previous=q;}"
        "if(q.top>=r.bottom)below=Math.min(below,q.top);"
        "}"
        // WPE and the stock WebView can resolve the same CSS family to
        // different device fonts. Record the actual advance of this line.
        "let advance=0;if(n.tagName==='INPUT'&&n.value){const run=document.createElement('input');run.type='text';"
        "run.tabIndex=-1;run.style.cssText='all:initial;position:fixed;left:-10000px;top:0;visibility:hidden;width:1px;min-width:0;padding:0;border:0';"
        "for(const k of ['fontFamily','fontSize','fontWeight','fontStyle','letterSpacing','wordSpacing','textTransform','direction'])run.style[k]=s[k];"
        "document.documentElement.appendChild(run);try{run.value=n.value;advance=run.scrollWidth;}finally{run.remove();}}"
        "let lineHeight=parseFloat(s.lineHeight)||0;"
        "if(n.tagName==='TEXTAREA'&&n.value){const run=document.createElement('span');"
        "run.style.cssText='all:initial;position:fixed;left:-10000px;top:0;visibility:hidden;white-space:pre';"
        "for(const k of ['fontFamily','fontSize','fontWeight','fontStyle','fontStretch','lineHeight','letterSpacing',"
        "'wordSpacing','textTransform','direction','tabSize'])run.style[k]=s[k];"
        "run.textContent=n.value.split('\\n').find(line=>line.trim().length)||'';"
        "document.documentElement.appendChild(run);try{const box=run.getBoundingClientRect();"
        "advance=box.width;lineHeight=lineHeight||box.height;}finally{run.remove();}}"
        // Soft wrapping preserves offsets in the control's text node. On
        // explicit line breaks use the actual selection WebKit delivered.
        "const point=!moved&&!n.value.includes('\\n')&&document.caretPositionFromPoint?.(x,y);"
        "const tap=point?.offsetNode===n?point.offset:-1;"
        "state.element=n;state.type=n.type;state.value=n.value;state.serial=serial;"
        "return [id,moved?2:1,r.left,r.top,r.width,r.height,v.width,n.selectionStart,n.selectionEnd,"
        "n.scrollLeft,parseFloat(s.fontSize),parseFloat(s.paddingLeft),parseFloat(s.paddingRight),"
        "parseFloat(s.borderLeftWidth),parseFloat(s.borderRightWidth),encodeURIComponent(n.value),"
        "encodeURIComponent(s.fontFamily),s.fontWeight,s.fontStyle,parseFloat(s.letterSpacing)||0,"
        "s.textAlign,s.direction,above,below,"
        "previous?previous.left:0,previous?previous.top:0,previous?.width||0,previous?.height||0,n.tagName,"
        "parseFloat(s.paddingTop),parseFloat(s.paddingBottom),parseFloat(s.borderTopWidth),parseFloat(s.borderBottomWidth),"
        "lineHeight,n.scrollTop,n.wrap==='off'?0:1,advance,tap,parseFloat(s.wordSpacing)||0,"
        "encodeURIComponent(s.textTransform),encodeURIComponent(s.tabSize)].join('|');"
        "})()",x,width,y,height,serial);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,
        receive_fcc_snapshot,GUINT_TO_POINTER(serial));
    g_free(script);
}

BB10_RESEARCH_API int bb10_research_browser_probe_fcc_result(void* handle,unsigned serial,char* data,unsigned capacity)
{
    BrowserProbe* b=handle;
    FccSnapshot* snapshot=b && b->webview?g_object_get_data(G_OBJECT(b->webview),"bb10-fcc-snapshot"):NULL;
    if(!snapshot || snapshot->serial!=serial || !snapshot->sample || !data || !capacity)
        return 0;
    return g_strlcpy(data,snapshot->sample,capacity)<capacity;
}

static void receive_fcc_range(GObject* source,GAsyncResult* result,gpointer data)
{
    GError* error=NULL;
    JSCValue* value=webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(source),result,&error);
    char* status=value && jsc_value_is_string(value)?jsc_value_to_string(value):NULL;
    g_printerr("FCC_DOM serial=%u status=%s\n",GPOINTER_TO_UINT(data),
        status?status:error?"evaluation-failed":"no-result");
    g_free(status);
    g_clear_error(&error);
    g_clear_object(&value);
}

BB10_RESEARCH_API void bb10_research_browser_probe_fcc_range(void* handle,unsigned serial,int start,int end)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview || start<0 || end<start || end>512)return;
    char* script=g_strdup_printf(
        "(()=>{const s=globalThis.bb10FCC,n=s&&s.element;"
        "if(!n||s.serial!==%u)return 'stale-snapshot';"
        "if(document.activeElement!==n)return 'focus-moved';"
        "if(!n.isConnected||n.value!==s.value||n.disabled||n.readOnly||n.type!==s.type||%d>n.value.length)"
        "return 'text-or-field-changed';"
        "n.setSelectionRange(%d,%d);return n.selectionStart+'-'+n.selectionEnd;"
        "})()",serial,end,start,end);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,
        receive_fcc_range,GUINT_TO_POINTER(serial));
    g_free(script);
}
BB10_RESEARCH_API void bb10_research_browser_probe_fcc_clear(void* handle,unsigned serial)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview)return;
    char* script=g_strdup_printf(
        "(()=>{const s=globalThis.bb10FCC;if(!s||s.serial!==%u)return;"
        "s.element=null;})()",serial);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,NULL,NULL);
    g_free(script);
}

static void receive_fcc_exchange(GObject* source,GAsyncResult* result,gpointer data)
{
    JSCValue* value=webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(source),result,NULL);
    FccSnapshot* reply=g_object_get_data(source,"bb10-fcc-exchange");
    if(reply && reply->serial==GPOINTER_TO_UINT(data))
        reply->sample=value && jsc_value_is_string(value)?jsc_value_to_string(value):g_strdup("closed");
    g_clear_object(&value);
}

static void fcc_exchange(void* handle,unsigned serial,unsigned request,
    int mode,const char* expected,const char* desired,int start,int end,double scroll_left)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview || !b->view)return;
    const int width=wpe_view_get_width(b->view),height=wpe_view_get_height(b->view);
    if(width<=0 || height<=0)return;
    FccSnapshot* reply=g_new0(FccSnapshot,1);
    reply->serial=request;
    g_object_set_data_full(G_OBJECT(b->webview),"bb10-fcc-exchange",reply,free_fcc_snapshot);
    char* old_value=g_uri_escape_string(expected,NULL,FALSE);
    char* new_value=g_uri_escape_string(desired,NULL,FALSE);
    char scroll[G_ASCII_DTOSTR_BUF_SIZE]="null";
    if(isfinite(scroll_left))g_ascii_dtostr(scroll,sizeof(scroll),scroll_left);
    char* script=g_strdup_printf(
        "(()=>{const state=globalThis.bb10FCC,n=state?.element;"
        "const valid=()=>n&&state.serial===%u&&n.isConnected&&document.activeElement===n&&"
        "!n.disabled&&!n.readOnly&&n.type===state.type&&n.selectionStart!=null&&n.value.length<=512;"
        "if(!valid())return 'closed';"
        "const mode=%d,a=%d,z=%d,expected=decodeURIComponent(decodeURIComponent(\"%s\")),"
        "desired=decodeURIComponent(decodeURIComponent(\"%s\")),scroll=%s;"
        "if(mode===2){"
        "if(n.value!==expected||desired.length>512)return 'conflict';"
        // Use the editing pipeline so the page sees a real edit and receives
        // the normal input notification and undo history for the changed span.
        "const old=[...expected],next=[...desired];let first=0,tail=0;"
        "while(first<old.length&&first<next.length&&old[first]===next[first])first++;"
        "while(tail<old.length-first&&tail<next.length-first&&old[old.length-tail-1]===next[next.length-tail-1])tail++;"
        "n.setSelectionRange(old.slice(0,first).join('').length,old.slice(0,old.length-tail).join('').length);"
        "const insert=next.slice(first,next.length-tail).join('');"
        "document.execCommand(insert?'insertText':'delete',false,insert);"
        "if(!valid())return 'closed';if(n.value!==desired)return 'conflict';"
        "}"
        "if((mode||scroll!==null)&&n.value===desired&&a>=0&&z>=a&&z<=n.value.length){"
        "if(mode&&(a!==n.selectionStart||z!==n.selectionEnd))n.setSelectionRange(a,z);"
        "if(scroll!==null)n.scrollLeft=scroll;"
        "}"
        "state.value=n.value;const r=n.getBoundingClientRect(),v=visualViewport,sx=%d/v.width,sy=%d/v.height;"
        "return [encodeURIComponent(n.value),n.selectionStart,n.selectionEnd,n.scrollLeft,"
        "(r.left)*sx,(r.top)*sy,r.width*sx,r.height*sy].join('|');"
        "})()",serial,mode,start,end,old_value,new_value,scroll,width,height);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,
        receive_fcc_exchange,GUINT_TO_POINTER(request));
    g_free(script);
    g_free(new_value);
    g_free(old_value);
}

BB10_RESEARCH_API void bb10_research_browser_probe_fcc_exchange(void* handle,unsigned serial,unsigned request,
    int mode,const char* expected,const char* desired,int start,int end)
{
    fcc_exchange(handle,serial,request,mode,expected,desired,start,end,NAN);
}

BB10_RESEARCH_API void bb10_research_browser_probe_fcc_exchange_scroll(void* handle,unsigned serial,unsigned request,
    int mode,const char* expected,const char* desired,int start,int end,double scroll_left)
{
    fcc_exchange(handle,serial,request,mode,expected,desired,start,end,scroll_left);
}

BB10_RESEARCH_API int bb10_research_browser_probe_fcc_exchange_result(void* handle,unsigned request,char* data,unsigned capacity)
{
    BrowserProbe* b=handle;
    FccSnapshot* reply=b && b->webview?g_object_get_data(G_OBJECT(b->webview),"bb10-fcc-exchange"):NULL;
    return reply && reply->serial==request && reply->sample && data && capacity
        && g_strlcpy(data,reply->sample,capacity)<capacity;
}

BB10_RESEARCH_API void bb10_research_browser_probe_fcc_blur_outside(void* handle,unsigned serial,int x,int y)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview || !b->view)return;
    const int width=wpe_view_get_width(b->view),height=wpe_view_get_height(b->view);
    if(width<=0 || height<=0)return;
    char* script=g_strdup_printf(
        "(()=>{const s=globalThis.bb10FCC,n=s?.element;if(!n||s.serial!==%u||document.activeElement!==n)return;"
        "const v=visualViewport,hit=document.elementFromPoint(%d*v.width/%d,%d*v.height/%d);"
        "if(hit&&!hit.closest('input,textarea,select,button,a,label,[contenteditable],[role=button]'))n.blur();"
        "})()",serial,x,width,y,height);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,NULL,NULL);
    g_free(script);
}

/* Prepare a word before long-press confirmation and retain the real DOM
 * range throughout the native selection session. */
typedef struct {
    unsigned serial;
    int status;
    char* native_sample;
    char* grip_sample;
    char* action_text;
    int action_text_status;
} PageWord;

static void free_page_word(gpointer data)
{
    PageWord* word=data;
    g_free(word->native_sample);
    g_free(word->grip_sample);
    g_free(word->action_text);
    g_free(word);
}

static void finish_page_word(GObject* source,GAsyncResult* result,gpointer data)
{
    WebKitWebView* view=WEBKIT_WEB_VIEW(source);
    JSCValue* value=webkit_web_view_evaluate_javascript_finish(view,result,NULL);
    PageWord* request=g_object_get_data(source,"bb10-page-word");
    if(!request || request->serial!=GPOINTER_TO_UINT(data))
        request=g_object_get_data(source,"bb10-page-word-candidate");
    if(request && request->serial==GPOINTER_TO_UINT(data)){
        request->status=value && jsc_value_is_number(value)?jsc_value_to_int32(value):0;
        if(request->status==12){
            if(g_file_test("data/bb10-browser/grip-trace.flag",G_FILE_TEST_EXISTS))
                g_printerr("PAGE_WORD revealed suppressed selection paint\n");
            request->status=2;
        }
    }
    g_clear_object(&value);
}

BB10_RESEARCH_API void bb10_research_browser_probe_prepare_page_word(void* handle,int x,int y,unsigned serial)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview || !b->view || !ensure_fcc_world(b->webview))return;
    const int width=wpe_view_get_width(b->view),height=wpe_view_get_height(b->view);
    if(width<=0 || height<=0)return;
    PageWord* request=g_new0(PageWord,1);
    request->serial=serial;
    request->status=-1;
    g_object_set_data_full(G_OBJECT(b->webview),"bb10-page-word-candidate",request,free_page_word);
    char* script=g_strdup_printf(
        "(()=>{globalThis.bb10WordCandidate=null;"
        "const v=visualViewport,x=%d*v.width/%d,y=%d*v.height/%d;"
        "const blocked=e=>!e||e.isContentEditable||e.closest('input,textarea,select,button,img,video,canvas,[inert]');"
        "if(blocked(document.elementFromPoint(x,y)))return 0;"
        "const segmenter=new Intl.Segmenter(undefined,{granularity:'word'}),unit=v.height/%d;"
        // The physical contact centre can land just past the glyph bounds.
        // Keep x fixed and probe the nearest visible text above or below it.
        "for(const dy of [0,-8,8,-16,16,-24,24,-28,28]){"
        "const row=y+dy*unit,hit=document.elementFromPoint(x,row);if(blocked(hit))continue;"
        "const r=document.caretRangeFromPoint(x,row),n=r&&r.startContainer;"
        "if(!n||n.nodeType!==3||!hit.contains(n))continue;"
        "const text=n.data,segments=segmenter.segment(text),at=r.startOffset;"
        "for(const i of [at,at-1]){if(i<0||i>=text.length)continue;"
        "const word=segments.containing(i);if(!word.isWordLike)continue;"
        "const a=word.index,z=a+word.segment.length;"
        "r.setStart(n,a);r.setEnd(n,z);"
        "if(!Array.from(r.getClientRects()).some(b=>x>=b.left&&x<=b.right&&row>=b.top&&row<=b.bottom))continue;"
        "globalThis.bb10WordCandidate={n,text,a,z,serial:%u};return 1;}}return 0;})()",
        x,width,y,height,height,serial);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,
        finish_page_word,GUINT_TO_POINTER(serial));
    g_free(script);
}

BB10_RESEARCH_API int bb10_research_browser_probe_page_word_status(void* handle,unsigned serial)
{
    BrowserProbe* b=handle;
    PageWord* request=b && b->webview?g_object_get_data(G_OBJECT(b->webview),"bb10-page-word"):NULL;
    if(b && b->webview && (!request || request->serial!=serial))
        request=g_object_get_data(G_OBJECT(b->webview),"bb10-page-word-candidate");
    return request && request->serial==serial?request->status:0;
}

BB10_RESEARCH_API void bb10_research_browser_probe_apply_page_word(void* handle,unsigned serial)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview)return;
    PageWord* request=g_object_get_data(G_OBJECT(b->webview),"bb10-page-word-candidate");
    if(!request || request->serial!=serial || request->status!=1)return;
    g_object_steal_data(G_OBJECT(b->webview),"bb10-page-word-candidate");
    g_object_set_data_full(G_OBJECT(b->webview),"bb10-page-word",request,free_page_word);
    request->status=-1;
    char* script=g_strdup_printf(
        "(()=>{const w=globalThis.bb10WordCandidate,s=window.getSelection();"
        "if(!w||w.serial!==%u)return 0;"
        // The host cancels the touch before selecting a word, so WebKit's
        // normal click default action will not blur the previous editor.
        "const editor=document.activeElement;"
        "if(editor&&(editor.matches('input,textarea')||editor.isContentEditable))editor.blur();"
        "if(!w.n.isConnected||w.n.data!==w.text||w.n.parentElement.isContentEditable)return 0;"
        // A result card can suppress WebKit's selection paint with inherited
        // -webkit-user-select even though a script-created DOM range exists.
        // Opt in only the text covered by this explicit browser selection.
        "if (globalThis.bb10PageWord?.restorePaint) globalThis.bb10PageWord.restorePaint(); "
        "const property='-webkit-user-select', changed=new Map(); "
        "function restore(element, old) { "
        "if (element.style.getPropertyValue(property)!=='text' || element.style.getPropertyPriority(property)!=='important') return; "
        "if (old.value) element.style.setProperty(property, old.value, old.priority); "
        "else element.style.removeProperty(property); "
        "if (!old.hadStyle && !element.getAttribute('style')) element.removeAttribute('style'); "
        "} "
        "function release() { "
        "document.removeEventListener('selectionchange', changedSelection); "
        "window.removeEventListener('pagehide', release); "
        "for (const [element,old] of changed) restore(element,old); "
        "changed.clear(); "
        "} "
        "function changedSelection() { "
        "const live=s.rangeCount && !s.isCollapsed && s.getRangeAt(0), owned=w.range; "
        "if (!live || !owned || live.startContainer!==owned.startContainer || live.startOffset!==owned.startOffset "
        "|| live.endContainer!==owned.endContainer || live.endOffset!==owned.endOffset) release(); "
        "} "
        "function revealText(node) { "
        "const e=node.parentElement; "
        "if (!e || changed.has(e) || e.isContentEditable || e.closest('button,select,textarea,input,[inert],script,style')) return; "
        "if (getComputedStyle(e).getPropertyValue(property)!=='none') return; "
        "changed.set(e,{value:e.style.getPropertyValue(property),priority:e.style.getPropertyPriority(property),hadStyle:e.hasAttribute('style')}); "
        "e.style.setProperty(property,'text','important'); "
        "} "
        "w.reveal=(r)=>{ "
        "for (const [e,old] of changed) if (!r.intersectsNode(e)) { restore(e,old); changed.delete(e); } "
        "const root=r.commonAncestorContainer; "
        "if (root.nodeType===3) revealText(root); "
        "else { "
        "const walker=document.createTreeWalker(root,NodeFilter.SHOW_ELEMENT|NodeFilter.SHOW_TEXT, "
        "{acceptNode(n){return !r.intersectsNode(n)?NodeFilter.FILTER_REJECT:n.nodeType===3?NodeFilter.FILTER_ACCEPT:NodeFilter.FILTER_SKIP;}}); "
        "for(let n=walker.nextNode();n;n=walker.nextNode()) revealText(n); "
        "} "
        "}; "
        "w.restorePaint=release; "
        "document.addEventListener('selectionchange',changedSelection); "
        "window.addEventListener('pagehide',release); "
        "const r=document.createRange();r.setStart(w.n,w.a);r.setEnd(w.n,w.z);w.reveal(r);"
        "s.removeAllRanges();s.addRange(r);"
        "globalThis.bb10PageWord=w;w.range=r.cloneRange();return changed.size?12:2;})()",serial);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,
        finish_page_word,GUINT_TO_POINTER(serial));
    g_free(script);
}

BB10_RESEARCH_API void bb10_research_browser_probe_extend_page_word(void* handle,int x,int y,unsigned serial)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview || !b->view)return;
    const int width=wpe_view_get_width(b->view),height=wpe_view_get_height(b->view);
    PageWord* request=g_object_get_data(G_OBJECT(b->webview),"bb10-page-word");
    if(width<=0 || height<=0 || !request || request->serial!=serial || request->status!=2)return;
    request->status=-1;
    char* script=g_strdup_printf(
        "(()=>{const w=globalThis.bb10PageWord,s=window.getSelection();"
        "if(!w||w.serial!==%u||!w.n.isConnected||w.n.data!==w.text)return 0;"
        "const v=visualViewport,x=%d*v.width/%d,y=%d*v.height/%d;"
        "const point=document.caretRangeFromPoint(x,y),n=point&&point.startContainer;"
        "if(!n||n.nodeType!==3||n.parentElement.isContentEditable)return 2;"
        "if(n.parentElement.closest('input,textarea,button,select,[inert]'))return 2;"
        "const at=point.startOffset,r=document.createRange();r.setStart(w.n,w.a);r.setEnd(w.n,w.z);"
        "const side=r.comparePoint(n,at);"
        "if(side<0)r.setStart(n,at);if(side>0)r.setEnd(n,at);"
        "w.reveal(r);s.removeAllRanges();s.addRange(r);"
        "w.range=r.cloneRange();return 2;})()",serial,x,width,y,height);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,
        finish_page_word,GUINT_TO_POINTER(serial));
    g_free(script);
}

BB10_RESEARCH_API void bb10_research_browser_probe_expand_page_word(void* handle,unsigned serial,unsigned stage)
{
    BrowserProbe* b=handle;
    PageWord* request=b && b->webview?g_object_get_data(G_OBJECT(b->webview),"bb10-page-word"):NULL;
    if(!request || request->serial!=serial || request->status!=2 || stage<1 || stage>3)return;
    request->status=-1;
    char* script=g_strdup_printf(
        "(()=>{const w=globalThis.bb10PageWord,stage=%u;"
        "if(!w||w.serial!==%u||!w.n.isConnected||w.n.data!==w.text)return 0;"
        "const parent=w.n.parentElement,body=document.body;"
        "let block=parent;"
        "while(block!==body&&!/^(block|list-item|table-cell|table-caption|flow-root|flex|grid)$/.test(getComputedStyle(block).display))"
        "block=block.parentElement;"
        "const scope=stage===3?body:block;"
        "const nodes=[],walker=document.createTreeWalker(scope,NodeFilter.SHOW_TEXT);"
        "let text='',anchor=-1;"
        "for(let n=walker.nextNode();n;n=walker.nextNode()){"
        "const e=n.parentElement;"
        "if(!n.length||e.closest('script,style,noscript,input,textarea,select,button,[contenteditable=true]')"
        "||e.closest('[inert]')||!e.getClientRects().length)continue;"
        "if(n===w.n)anchor=text.length+w.a;"
        "nodes.push({n,at:text.length});text+=n.data;"
        "}"
        "if(anchor<0||!text.trim())return 2;"
        "let a=0,z=text.length;"
        "if(stage===1){const sentence=new Intl.Segmenter(undefined,{granularity:'sentence'}).segment(text).containing(anchor);"
        "a=sentence.index;z=a+sentence.segment.length;}"
        "while(a<z&&/\\s/.test(text[a]))a++;while(z>a&&/\\s/.test(text[z-1]))z--;"
        "if(a>=z)return 2;"
        "const start=nodes.find(s=>a<s.at+s.n.length),end=nodes.find(s=>z<=s.at+s.n.length);"
        "const r=document.createRange();r.setStart(start.n,a-start.at);r.setEnd(end.n,z-end.at);"
        "const s=window.getSelection();w.reveal(r);s.removeAllRanges();s.addRange(r);w.range=r.cloneRange();return 2;})()",
        stage,serial);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,
        finish_page_word,GUINT_TO_POINTER(serial));
    g_free(script);
}

static void finish_page_word_native(GObject* source,GAsyncResult* result,gpointer data)
{
    JSCValue* value=webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(source),result,NULL);
    PageWord* request=g_object_get_data(source,"bb10-page-word");
    if(request && request->serial==GPOINTER_TO_UINT(data)){
        g_free(request->native_sample);
        request->native_sample=value && jsc_value_is_string(value)?jsc_value_to_string(value):g_strdup("retry");
    }
    g_clear_object(&value);
}

BB10_RESEARCH_API void bb10_research_browser_probe_page_word_native(void* handle,unsigned serial)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview || !b->view)return;
    PageWord* request=g_object_get_data(G_OBJECT(b->webview),"bb10-page-word");
    if(!request || request->serial!=serial)return;
    g_clear_pointer(&request->native_sample,g_free);
    const int width=wpe_view_get_width(b->view),height=wpe_view_get_height(b->view);
    if(width<=0 || height<=0)return;
    // On this WPE port client rects and point hit tests already use the
    // visual viewport origin, including when the page is magnified.
    char* script=g_strdup_printf(
        "(()=>{const w=globalThis.bb10PageWord,r=w&&w.range;"
        "if(!r||w.serial!==%u||r.collapsed||!r.startContainer.isConnected||!r.endContainer.isConnected)return '';"
        "const sel=getSelection();if(!sel.rangeCount||sel.isCollapsed)return '';"
        "const live=sel.getRangeAt(0);if(live.startContainer!==r.startContainer||live.startOffset!==r.startOffset"
        "||live.endContainer!==r.endContainer||live.endOffset!==r.endOffset)return '';"
        "w.geometry=(r,sx,sy)=>{const b=r.getBoundingClientRect();"
        "const anchor=[b.left*sx,b.top*sy,b.width*sx,b.height*sy];"
        "const ends=[];for(const start of [true,false]){const c=r.cloneRange();c.collapse(start);"
        "const v=Array.from(c.getClientRects()).find(q=>q.height>0);"
        "if(!v)return ['menu',...anchor].join('|');ends.push(v.x*sx,v.y*sy,v.height*sy);}"
        "return ['grips',...ends,...anchor].join('|');};"
        "return w.geometry(r,%d/visualViewport.width,%d/visualViewport.height);})()",serial,width,height);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,
        finish_page_word_native,GUINT_TO_POINTER(serial));
    g_free(script);
}

BB10_RESEARCH_API int bb10_research_browser_probe_page_word_native_result(
    void* handle,unsigned serial,char* data,unsigned capacity)
{
    BrowserProbe* b=handle;
    PageWord* request=b && b->webview?g_object_get_data(G_OBJECT(b->webview),"bb10-page-word"):NULL;
    if(!request || request->serial!=serial || !request->native_sample || !data || !capacity)return 0;
    return g_strlcpy(data,request->native_sample,capacity)<capacity;
}

static void finish_page_word_copy(GObject* source,GAsyncResult* result,gpointer data)
{
    WebKitWebView* view=WEBKIT_WEB_VIEW(source);
    JSCValue* value=webkit_web_view_evaluate_javascript_finish(view,result,NULL);
    PageWord* request=g_object_get_data(source,"bb10-page-word");
    if(request && request->serial==GPOINTER_TO_UINT(data) && value
        && jsc_value_is_boolean(value) && jsc_value_to_boolean(value))
        webkit_web_view_execute_editing_command(view,WEBKIT_EDITING_COMMAND_COPY);
    g_clear_object(&value);
}

static void evaluate_current_page_word(BrowserProbe* b,unsigned serial,const char* value_on_match,GAsyncReadyCallback callback)
{
    char* script=g_strdup_printf(
        "(()=>{const w=globalThis.bb10PageWord,s=window.getSelection();"
        "if(!w||w.serial!==%u||!w.range||s.isCollapsed||!s.rangeCount)return null;"
        "const r=s.getRangeAt(0);"
        "if(r.compareBoundaryPoints(Range.START_TO_START,w.range)!==0||"
        "r.compareBoundaryPoints(Range.END_TO_END,w.range)!==0)return null;"
        "return %s;})()",serial,value_on_match);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,
        callback,GUINT_TO_POINTER(serial));
    g_free(script);
}

BB10_RESEARCH_API void bb10_research_browser_probe_copy_page_word(void* handle,unsigned serial)
{
    BrowserProbe* b=handle;
    if(b && b->webview)evaluate_current_page_word(b,serial,"true",finish_page_word_copy);
}

static void finish_page_word_text(GObject* source,GAsyncResult* result,gpointer data)
{
    JSCValue* value=webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(source),result,NULL);
    PageWord* request=g_object_get_data(source,"bb10-page-word");
    if(request && request->serial==GPOINTER_TO_UINT(data)){
        request->action_text=value && jsc_value_is_string(value)?jsc_value_to_string(value):NULL;
        request->action_text_status=request->action_text && *request->action_text?1:0;
    }
    g_clear_object(&value);
}

BB10_RESEARCH_API void bb10_research_browser_probe_fetch_page_word_text(void* handle,unsigned serial)
{
    BrowserProbe* b=handle;
    PageWord* request=b && b->webview?g_object_get_data(G_OBJECT(b->webview),"bb10-page-word"):NULL;
    if(!request || request->serial!=serial || request->action_text_status<0)return;
    g_clear_pointer(&request->action_text,g_free);
    request->action_text_status=-1;
    evaluate_current_page_word(b,serial,"s.toString()",finish_page_word_text);
}

/* text is borrowed until the next selection or fetch. */
BB10_RESEARCH_API int bb10_research_browser_probe_page_word_text_result(void* handle,unsigned serial,const char** text)
{
    BrowserProbe* b=handle;
    PageWord* request=b && b->webview?g_object_get_data(G_OBJECT(b->webview),"bb10-page-word"):NULL;
    if(!request || request->serial!=serial || !text)return 0;
    *text=request->action_text;
    return request->action_text_status;
}

static void finish_grip_move(GObject* source,GAsyncResult* result,gpointer data)
{
    JSCValue* value=webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(source),result,NULL);
    PageWord* w=g_object_get_data(source,"bb10-page-word");
    if(w && w->serial==GPOINTER_TO_UINT(data)){
        g_free(w->grip_sample);
        w->grip_sample=value && jsc_value_is_string(value)?jsc_value_to_string(value):g_strdup("");
    }
    g_clear_object(&value);
}

BB10_RESEARCH_API void bb10_research_browser_probe_move_grip(void* handle,unsigned serial,int side,int x,int y)
{
    BrowserProbe* b=handle;
    PageWord* w=b?g_object_get_data(G_OBJECT(b->webview),"bb10-page-word"):NULL;
    if(!w || w->serial!=serial)return;
    g_clear_pointer(&w->grip_sample,g_free);
    const int width=wpe_view_get_width(b->view),height=wpe_view_get_height(b->view);
    char* js=g_strdup_printf(
        "(()=>{const w=globalThis.bb10PageWord;if(!w||!w.geometry||w.serial!==%u)return '';"
        "const v=visualViewport,sx=%d/v.width,sy=%d/v.height;"
        "const p=document.caretRangeFromPoint(%d/sx,%d/sy),s=getSelection();"
        "let r=w.range,side=%d;"
        "if(!r||!r.startContainer.isConnected||!r.endContainer.isConnected||s.rangeCount!==1||s.isCollapsed)return '';"
        "const live=s.getRangeAt(0);"
        "if(live.compareBoundaryPoints(Range.START_TO_START,r)!==0||"
        "live.compareBoundaryPoints(Range.END_TO_END,r)!==0)return '';"
        "const node=p&&p.startContainer,parent=node&&node.parentElement;"
        "if(node&&node.nodeType===3&&parent&&!parent.closest('input,textarea,button,select,[inert]')&&!parent.isContentEditable){"
        "const moving=side===0?r.startContainer:r.endContainer,offset=side===0?r.startOffset:r.endOffset;"
        "if(node!==moving||p.startOffset!==offset){"
        // The opposite endpoint remains the anchor when the dragged endpoint
        // crosses it. Keep the previous range at the exact meeting point.
        "const anchor=r.cloneRange();anchor.collapse(side!==0);"
        "const order=p.compareBoundaryPoints(Range.START_TO_START,anchor);"
        "if(order){const next=anchor.cloneRange();if(order<0)next.setStart(node,p.startOffset);else next.setEnd(node,p.startOffset);"
        "w.reveal(next);s.setBaseAndExtent(anchor.startContainer,anchor.startOffset,node,p.startOffset);"
        "if(!s.rangeCount||s.isCollapsed)return '';"
        "r=s.getRangeAt(0);w.range=r.cloneRange();side=order<0?0:1;}}}"
        "return w.geometry(r,sx,sy)+'|'+side;})()",serial,width,height,x,y,side);
    webkit_web_view_evaluate_javascript(b->webview,js,-1,"bb10-fcc",NULL,NULL,finish_grip_move,GUINT_TO_POINTER(serial));
    g_free(js);
}

BB10_RESEARCH_API int bb10_research_browser_probe_grip_result(void* handle,unsigned serial,char* data,unsigned size)
{
    BrowserProbe* b=handle;
    PageWord* w=b?g_object_get_data(G_OBJECT(b->webview),"bb10-page-word"):NULL;
    if(!w || w->serial!=serial)return -1;
    if(!w->grip_sample)return 0;
    return *w->grip_sample && g_strlcpy(data,w->grip_sample,size)<size?1:-1;
}

BB10_RESEARCH_API void bb10_research_browser_probe_load(void* handle,const char* html)
{
    BrowserProbe* b=handle;if(!b || !html)return;
    b->finished=0;b->failed=0;webkit_web_view_load_html(b->webview,html,NULL);
}
/* Fixed developer fixture. Report only numeric layout and an on-device hash
 * so successive drags can be matched without recording list text or URLs. */
static void scroll_lab_geometry(GObject* source, GAsyncResult* result, gpointer unused)
{
    (void)unused;
    JSCValue* value=webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(source),result,NULL);
    if (value && jsc_value_is_string(value)) {
        char* numbers=jsc_value_to_string(value);
        if (numbers && strlen(numbers)<100 && strspn(numbers,"0123456789,-")==strlen(numbers))
            g_printerr("SCROLL_LAB layout=%s\n",numbers);
        g_free(numbers);
    }
    g_clear_object(&value);
}
/* One-shot observations in a private script world on the Bing mobile homepage.
 * Only fixed-point hit geometry and trusted touch/click metadata are read. */
static void close_lab_result(GObject* source, GAsyncResult* result, gpointer unused)
{
    (void)unused;
    JSCValue* value=webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(source),result,NULL);
    if(value && jsc_value_is_string(value)){
        char* line=jsc_value_to_string(value);
        if(line && strlen(line)<3500 && !strchr(line,'\n'))
            g_printerr("CLOSE_LAB %s\n",line);
        g_free(line);
    }
    g_clear_object(&value);
}
BB10_RESEARCH_API void bb10_research_browser_probe_close_lab(void* handle)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview)return;
    const char* uri=webkit_web_view_get_uri(b->webview);
    if(!uri || !g_str_has_prefix(uri,"https://cn.bing.com/"))return;
    if(!g_strcmp0(g_getenv("BB10_RESEARCH_EPHEMERAL"),"1") && g_str_has_prefix(uri,"https://cn.bing.com/search?")
        && !unlink("data/bb10-browser/menu-lab-top.once"))
        webkit_web_view_evaluate_javascript(b->webview,"window.scrollTo(0,0)",-1,"bb10-fcc",NULL,NULL,NULL,NULL);
    const char* script=
        "(()=>{if(location.hostname!=='cn.bing.com'||!['/','/search'].includes(location.pathname))return 'outside';"
        "const v=visualViewport,x=694*v.width/720,y=24*v.height/686;"
        "function desc(n){if(!n||!n.tagName)return '-';"
        "const r=n.getBoundingClientRect();const id=String(n.id||'').replace(/[^a-z0-9_-]/ig,'').slice(0,40);"
        "const cls=(n.getAttribute('class')||'').replace(/[^a-z0-9_ -]/ig,'').slice(0,65);"
        "return [n.tagName,id,cls,[r.x,r.y,r.width,r.height].map(Math.round).join('/')].join(':')}"
        "if(!window.__bbCloseTrace){const buf=[];window.__bbCloseTrace=buf;"
        "for(const type of ['touchstart','touchend','pointerdown','pointerup','pointercancel','mousedown','mouseup','click'])"
        "window.addEventListener(type,e=>{if(!e.isTrusted)return;"
        "const p=e.changedTouches?e.changedTouches[0]:e;if(!p)return;"
        "buf.push([type,Math.round(p.clientX),Math.round(p.clientY),desc(e.target)].join(','));if(buf.length>10)buf.shift()},true);}"
        "if(location.pathname==='/search'){const ids=['#mHamburger','#b_header','#b_headerMenu','#hb_s','#id_h','#b_scopeContainer'];"
        "const list=Array.from(document.querySelectorAll('[id*=hamburger i],[id*=hbm i]')).slice(0,8);"
        "const menu=document.querySelector('#mHamburger');return 'scale='+[v.scale,v.width,v.height,v.offsetLeft,v.offsetTop,v.pageLeft,v.pageTop].map(z=>Math.round(z*100)/100).join('/')+"
        "' controls='+ids.map(q=>desc(document.querySelector(q))).join(';')+' parts='+list.map(desc).join(';')+"
        "' expanded='+menu?.getAttribute('aria-expanded')+' events='+window.__bbCloseTrace.splice(0).join('|');}"
        "const svg=document.getElementById('bnp_close_icon'),p=svg?.parentElement;"
        "const meta=svg?[desc(svg),desc(p),desc(p?.parentElement),getComputedStyle(svg).position,"
        "getComputedStyle(svg).paddingTop,getComputedStyle(svg).marginTop,desc(svg.querySelector('path'))].join(';'):'gone';"
        "const nodes=document.elementsFromPoint(x,y).slice(0,4);return 'viewport='+[v.width,v.height,v.scale].join('/')+"
        "' control='+meta+' glyph='+nodes.map(desc).join(';')+' near='+desc(document.elementFromPoint(683*v.width/720,34*v.height/686))+' events='+window.__bbCloseTrace.splice(0).join('|');})()";
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-fcc",NULL,NULL,close_lab_result,NULL);
}
BB10_RESEARCH_API void bb10_research_browser_probe_scroll_lab(void* handle, int align)
{
    BrowserProbe* b=handle;
    if (!b || !b->webview) return;
    const char* uri=webkit_web_view_get_uri(b->webview);
    if (!uri || !g_str_has_prefix(uri,"https://www.baidu.com/")) return;
    char* script=g_strdup_printf(
        "(()=>{const el=(y)=>document.elementFromPoint(innerWidth*.55,innerHeight*y);"
        "let root=el(.5);while(root&&!(root.scrollHeight>root.clientHeight+20&&"
        "/auto|scroll/.test(getComputedStyle(root).overflowY)))root=root.parentElement;"
        "root=root||document.scrollingElement;if(!root)return '';"
        "if(%d)root.scrollTop=2800;"
        "let hash=2166136261;for(const y of [.25,.5,.75]){const hit=el(y);"
        "const s=hit?(hit.tagName+'|'+(hit.textContent||'').trim().slice(0,100)):'';"
        "for(let i=0;i<s.length;i++)hash=Math.imul(hash^s.charCodeAt(i),16777619);}"
        "return [Math.round(root.scrollTop),root.scrollHeight,innerWidth,innerHeight,hash>>>0].join(',');})()",
        align!=0);
    webkit_web_view_evaluate_javascript(b->webview,script,-1,"bb10-scroll-lab",NULL,NULL,scroll_lab_geometry,NULL);
    g_free(script);
}

BB10_RESEARCH_API void bb10_research_browser_probe_load_uri(void* handle,const char* uri)
{
    BrowserProbe* b=handle;if(!b || !uri)return;
    /* The address bar and history can hand us a scheme this engine cannot
     * render; refusing here keeps the current page instead of replacing it
     * with a load error. */
    if(!bb10_navigation_scheme_allowed(uri)){record_blocked_navigation(b,uri,"host",1);return;}
    g_free(b->requested_uri);b->requested_uri=g_strdup(uri);
    g_free(b->recovered_for);b->recovered_for=NULL;
    b->finished=0;b->failed=0;b->tls_errors=0;webkit_web_view_load_uri(b->webview,uri);
}
BB10_RESEARCH_API unsigned bb10_research_browser_probe_blocked_serial(void* handle)
{BrowserProbe* b=handle;return b?b->blocked_serial:0;}
BB10_RESEARCH_API const char* bb10_research_browser_probe_blocked_uri(void* handle)
{BrowserProbe* b=handle;return b && b->blocked_uri?b->blocked_uri:"";}
BB10_RESEARCH_API unsigned bb10_research_browser_probe_unwrap_serial(void* handle)
{BrowserProbe* b=handle;return b?b->unwrap_serial:0;}
BB10_RESEARCH_API const char* bb10_research_browser_probe_unwrap_uri(void* handle)
{BrowserProbe* b=handle;return b && b->unwrap_uri?b->unwrap_uri:"";}
BB10_RESEARCH_API int bb10_research_browser_probe_go_back(void* handle)
{
    BrowserProbe* b=handle;if(!b || !webkit_web_view_can_go_back(b->webview))return 0;
    b->finished=0;b->failed=0;webkit_web_view_go_back(b->webview);return 1;
}
BB10_RESEARCH_API int bb10_research_browser_probe_can_go_back(void* handle)
{return handle && webkit_web_view_can_go_back(((BrowserProbe*)handle)->webview);}
BB10_RESEARCH_API int bb10_research_browser_probe_can_go_forward(void* handle)
{return handle && webkit_web_view_can_go_forward(((BrowserProbe*)handle)->webview);}
BB10_RESEARCH_API int bb10_research_browser_probe_go_forward(void* handle)
{
    BrowserProbe* b=handle;if(!b || !webkit_web_view_can_go_forward(b->webview))return 0;
    b->finished=0;b->failed=0;webkit_web_view_go_forward(b->webview);return 1;
}
BB10_RESEARCH_API void bb10_research_browser_probe_reload(void* handle)
{
    BrowserProbe* b=handle;if(!b)return;b->finished=0;b->failed=0;webkit_web_view_reload(b->webview);
}
BB10_RESEARCH_API int bb10_research_browser_probe_set_desktop_mode(void* handle,int desktop)
{
    BrowserProbe* b=handle;if(!b || (desktop!=0 && desktop!=1))return 0;
    set_desktop_mode(b,desktop);return 1;
}
BB10_RESEARCH_API int bb10_research_browser_probe_has_reloadable_uri(void* handle)
{
    BrowserProbe* b=handle;if(!b)return 0;const char* uri=webkit_web_view_get_uri(b->webview);
    return uri && *uri && g_strcmp0(uri,"about:blank")!=0;
}
BB10_RESEARCH_API unsigned bb10_research_browser_probe_tls_errors(void* handle)
{return handle ? ((BrowserProbe*)handle)->tls_errors : 0;}
BB10_RESEARCH_API void bb10_research_browser_probe_click(void* handle,double x,double y)
{
    BrowserProbe* b=handle;if(!b || !b->view)return;
    wpe_view_focus_in(b->view);
    guint32 now=(guint32)(g_get_monotonic_time()/1000);
    WPEEvent* down=wpe_event_pointer_button_new(WPE_EVENT_POINTER_DOWN,b->view,WPE_INPUT_SOURCE_MOUSE,now,0,WPE_BUTTON_PRIMARY,x,y,1);
    WPEEvent* up=wpe_event_pointer_button_new(WPE_EVENT_POINTER_UP,b->view,WPE_INPUT_SOURCE_MOUSE,now+1,WPE_MODIFIER_POINTER_BUTTON1,WPE_BUTTON_PRIMARY,x,y,0);
    if(down){wpe_view_event(b->view,down);wpe_event_unref(down);}
    if(up){wpe_view_event(b->view,up);wpe_event_unref(up);}
}
/* phase: 0 down, 1 move, 2 up, 3 cancel. The embedding host owns the
 * sequence ID and must keep it stable for the life of each contact. */
BB10_RESEARCH_API int bb10_research_browser_probe_timed_touch(void* handle,unsigned phase,unsigned sequence,double x,double y,guint32 now)
{
    BrowserProbe* b=handle;if(!b || !b->view || phase>3)return 0;
    bb10_wpe_view_set_dragging(b->view,phase==1);
    const WPEEventType types[]={WPE_EVENT_TOUCH_DOWN,WPE_EVENT_TOUCH_MOVE,WPE_EVENT_TOUCH_UP,WPE_EVENT_TOUCH_CANCEL};
    if(!phase&&!wpe_view_get_has_focus(b->view))
        bb10_research_browser_probe_focus(b,1);
    gint64 input_time=g_get_monotonic_time();
    WPEEvent* event=wpe_event_touch_new(types[phase],b->view,WPE_INPUT_SOURCE_TOUCHSCREEN,now,0,sequence,x,y);
    if(!event)return 0;
    if(g_getenv("BB10_RESEARCH_SCROLL_TRACE"))
        g_printerr("SCROLL_TRACE stage=touch_ui us=%" G_GINT64_FORMAT " phase=%u input_ms=%u\n",
            input_time,phase,now);
    if(g_getenv("BB10_RESEARCH_TOUCH_TRACE"))g_printerr("TOUCH_SEND time_ms=%" G_GINT64_FORMAT " phase=%u\n",g_get_monotonic_time()/1000,phase);
    wpe_view_event(b->view,event);wpe_event_unref(event);return 1;
}
BB10_RESEARCH_API int bb10_research_browser_probe_touch(void* handle,unsigned phase,unsigned sequence,double x,double y)
{
    return bb10_research_browser_probe_timed_touch(handle,phase,sequence,x,y,(guint32)(g_get_monotonic_time()/1000));
}
BB10_RESEARCH_API int bb10_research_browser_probe_viewport_touch_allowed(void* handle)
{
    BrowserProbe* b=handle;
    return b && b->view && !g_object_get_data(G_OBJECT(b->view),"bb10-viewport-touch-blocked");
}
BB10_RESEARCH_API unsigned bb10_research_browser_probe_drag_threshold(void* handle)
{
    BrowserProbe* b=handle;
    return b&&b->display?wpe_settings_get_uint32(wpe_display_get_settings(b->display),
        WPE_SETTING_DRAG_THRESHOLD,NULL):8;
}
BB10_RESEARCH_API int bb10_research_browser_probe_key(void* handle,int down,unsigned keycode,unsigned keyval,unsigned modifiers)
{
    BrowserProbe* b=handle;if(!b || !b->view)return 0;
    guint32 now=(guint32)(g_get_monotonic_time()/1000);
    WPEEvent* event=wpe_event_keyboard_new(down ? WPE_EVENT_KEYBOARD_KEY_DOWN : WPE_EVENT_KEYBOARD_KEY_UP,b->view,WPE_INPUT_SOURCE_KEYBOARD,now,(WPEModifiers)modifiers,keycode,keyval);
    if(!event)return 0;wpe_view_event(b->view,event);wpe_event_unref(event);return 1;
}
/* QNX exposes key symbols/keycaps, whereas WPE consumes XKB key values and
 * XKB hardware codes. These mappings cover ordinary QWERTY and navigation;
 * unrecognized physical keycaps remain unidentified, never invented. */
int bb10_wpe_replay_qnx_key(WPEView* view,int down,unsigned cap,unsigned symbol,unsigned modifiers)
{
    if(!view)return 0;
    unsigned val=0,code=0;
    /* A modifier keycap carries its own 0xf0xx value in the symbol field, and
     * U+F0xx passes g_unichar_validate(): the generic Unicode fallback below
     * therefore turned every Shift press into U+F0E2, a private-use glyph the
     * page renders as a hollow box (the log showed the field growing by the
     * three bytes of EF 83 A2 on each Shift press). A modifier must become a
     * real modifier key event, never text. */
    switch(cap){
    case KEYCODE_LEFT_SHIFT:val=WPE_KEY_Shift_L;code=0x2a;break;
    case KEYCODE_RIGHT_SHIFT:val=WPE_KEY_Shift_R;code=0x36;break;
    case KEYCODE_LEFT_CTRL:val=WPE_KEY_Control_L;code=0x1d;break;
    case KEYCODE_RIGHT_CTRL:val=WPE_KEY_Control_R;code=0x61;break;
    case KEYCODE_LEFT_ALT:val=WPE_KEY_Alt_L;code=0x38;break;
    case KEYCODE_RIGHT_ALT:val=WPE_KEY_Alt_R;code=0x64;break;
    default:break;
    }
    if(!val){
        /* Cascades reports the physical Q10 backspace cap as KEYCODE_BACKSPACE,
         * but reports its key value as Unicode BS (8), not the QNX keysym. */
        if(cap==KEYCODE_BACKSPACE && symbol==8)symbol=KEYCODE_BACKSPACE;
        /* The Q10 Enter cap similarly arrives with Unicode carriage return. */
        if(cap==KEYCODE_RETURN && symbol==13)symbol=KEYCODE_RETURN;
        switch(symbol){
        case KEYCODE_BACKSPACE:val=WPE_KEY_BackSpace;break;
        case KEYCODE_RETURN:val=WPE_KEY_Return;break;
        case KEYCODE_TAB:val=WPE_KEY_Tab;break;
        case KEYCODE_ESCAPE:val=WPE_KEY_Escape;break;
        case KEYCODE_DELETE:val=WPE_KEY_Delete;break;
        case KEYCODE_LEFT:val=WPE_KEY_Left;break;
        case KEYCODE_RIGHT:val=WPE_KEY_Right;break;
        case KEYCODE_UP:val=WPE_KEY_Up;break;
        case KEYCODE_DOWN:val=WPE_KEY_Down;break;
        case KEYCODE_HOME:val=WPE_KEY_Home;break;
        case KEYCODE_END:val=WPE_KEY_End;break;
        case KEYCODE_PG_UP:val=WPE_KEY_Page_Up;break;
        case KEYCODE_PG_DOWN:val=WPE_KEY_Page_Down;break;
        default:if(g_unichar_validate(symbol) && !g_unichar_iscntrl(symbol))val=wpe_unicode_to_keyval(symbol);break;
        }
        if(!val){
            if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("KEY_REPLAY_SKIP reason=map down=%d cap=0x%x sym=0x%x mod=0x%x\n",down,cap,symbol,modifiers);
            return 0;
        }
        if(cap>='A' && cap<='Z')cap+=('a'-'A');
        if(cap>='a' && cap<='z'){
            static const unsigned char codes[26]={38,56,54,40,26,41,42,43,31,44,45,46,58,57,32,33,24,27,39,28,30,55,25,53,29,52};
            code=codes[cap-'a'];
        } else switch(cap){
        case KEYCODE_BACKSPACE:code=0x16;break;case KEYCODE_RETURN:code=0x24;break;
        case KEYCODE_TAB:code=0x17;break;case KEYCODE_ESCAPE:code=0x09;break;
        case KEYCODE_DELETE:code=0x77;break;case KEYCODE_LEFT:code=0x71;break;
        case KEYCODE_RIGHT:code=0x72;break;case KEYCODE_UP:code=0x6f;break;
        case KEYCODE_DOWN:code=0x74;break;case KEYCODE_HOME:code=0x6e;break;
        case KEYCODE_END:code=0x73;break;case KEYCODE_PG_UP:code=0x70;break;
        case KEYCODE_PG_DOWN:code=0x75;break;case KEYCODE_SPACE:code=0x41;break;
        default:break;
        }
    }
    guint32 now=(guint32)(g_get_monotonic_time()/1000);
    if(g_getenv("BB10_RESEARCH_IME_TRACE"))g_printerr("KEY_REPLAY down=%d cap=0x%x sym=0x%x mod=0x%x val=0x%x code=0x%x\n",down,cap,symbol,modifiers,val,code);
    WPEEvent* event=wpe_event_keyboard_new(down ? WPE_EVENT_KEYBOARD_KEY_DOWN : WPE_EVENT_KEYBOARD_KEY_UP,view,WPE_INPUT_SOURCE_KEYBOARD,now,(WPEModifiers)modifiers,code,val);
    if(!event)return 0;wpe_view_event(view,event);wpe_event_unref(event);return 1;
}
/* Screen normally translates the Q10's printed number into SYM. Forwarded
 * keyboard events can retain just the keycap and Alt lock, or just the
 * translated digit without a transient Alt bit. Do not pass either form
 * through the predictive letter path. Preserve the physical DOM code. */
static int deliver_keypad_digit(BrowserProbe* b,int down,unsigned cap,unsigned symbol,unsigned modifiers,int locked)
{
    unsigned lower=cap>='A' && cap<='Z'?cap+('a'-'A'):cap;
    if(lower!='0' && (lower<'a' || lower>'z'))return 0;
    unsigned index=lower=='0'?26:lower-'a';
    unsigned digit=b->keypad_down[index];
    if(down || !digit){
        if(modifiers&WPE_MODIFIER_KEYBOARD_CONTROL)return 0;
        if(symbol>='0' && symbol<='9' && (symbol!=cap || locked || (modifiers&WPE_MODIFIER_KEYBOARD_ALT)))
            digit=symbol;
        else if(locked && (symbol==cap || symbol==lower)){
            /* Embedded 35-key keypad as listed in Q10 keypad_bb35.conf. */
            const char* caps="0wersdfzxc";
            const char* physical=strchr(caps,(int)lower);
            if(!physical)return 0;
            digit='0'+(unsigned)(physical-caps);
        }else return 0;
    }
    b->keypad_down[index]=down?(unsigned char)digit:0;
    return bb10_wpe_replay_qnx_key(b->view,down,cap,digit,modifiers&~WPE_MODIFIER_KEYBOARD_ALT);
}
BB10_RESEARCH_API int bb10_research_browser_probe_qnx_key(void* handle,int down,unsigned cap,unsigned symbol,unsigned modifiers)
{
    BrowserProbe* b=handle;if(!b)return 0;
    return deliver_keypad_digit(b,down,cap,symbol,modifiers,0) || bb10_wpe_replay_qnx_key(b->view,down,cap,symbol,modifiers);
}
BB10_RESEARCH_API int bb10_research_browser_probe_ime_update(void* handle,const char* text,unsigned utf16_cursor)
{
    BrowserProbe* b=handle;if(!b)return 0;WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(b->display);
    if(!context)return 0;int result=bb10_wpe_ime_update(context,text,utf16_cursor);g_object_unref(context);return result;
}
BB10_RESEARCH_API int bb10_research_browser_probe_style_fixture(void* handle,unsigned style)
{
    BrowserProbe* browser=handle;
    if(!browser)return 0;
    WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(browser->display);
    if(!context)return 0;
    int result=bb10_wpe_ime_test_style(context,style);
    g_object_unref(context);return result;
}
BB10_RESEARCH_API int bb10_research_browser_probe_ime_commit(void* handle,const char* text)
{
    BrowserProbe* b=handle;if(!b)return 0;WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(b->display);
    if(!context)return 0;int result=bb10_wpe_ime_commit(context,text);g_object_unref(context);return result;
}
BB10_RESEARCH_API int bb10_research_browser_probe_native_key_fixture(void* handle)
{
    BrowserProbe* b=handle;if(!b)return 0;WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(b->display);
    if(!context)return 0;int result=bb10_wpe_ime_test_native_key(context);g_object_unref(context);return result;
}
BB10_RESEARCH_API int bb10_research_browser_probe_native_alt_fixture(void* handle,int pressed)
{
    BrowserProbe* b=handle;if(!b)return 0;WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(b->display);
    if(!context)return 0;int result=bb10_wpe_ime_test_native_alt(context,pressed);g_object_unref(context);return result;
}
BB10_RESEARCH_API int bb10_research_browser_probe_native_modifier_fixture(void* handle,int pressed,unsigned cap,unsigned modifiers)
{
    BrowserProbe* b=handle;if(!b)return 0;WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(b->display);
    if(!context)return 0;int result=bb10_wpe_ime_test_native_modifier(context,pressed,cap,modifiers);g_object_unref(context);return result;
}
static gboolean ime_fence_navigation(unsigned cap)
{
    switch(cap){case KEYCODE_LEFT:case KEYCODE_RIGHT:case KEYCODE_UP:case KEYCODE_DOWN:case KEYCODE_HOME:case KEYCODE_END:case KEYCODE_TAB:
    case KEYCODE_LEFT_SHIFT:case KEYCODE_RIGHT_SHIFT:case KEYCODE_LEFT_CTRL:case KEYCODE_RIGHT_CTRL:case KEYCODE_LEFT_ALT:case KEYCODE_RIGHT_ALT:return TRUE;default:return FALSE;}
}
BB10_RESEARCH_API int bb10_research_browser_probe_physical_key_fixture(void* handle,int pressed,unsigned cap,unsigned symbol,unsigned qnx_modifiers,unsigned wpe_modifiers)
{
    BrowserProbe* b=handle;if(!b)return 0;WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(b->display);
    if(bb10_wpe_ime_test_fence_blocks(context) && !ime_fence_navigation(cap)){if(context)g_object_unref(context);g_printerr("IMF_IDENTITY_BLOCK key=1\n");return 1;}
    int result=deliver_keypad_digit(b,pressed,cap,symbol,wpe_modifiers,!!(qnx_modifiers&(KEYMOD_ALT_LOCK|KEYMOD_NUM_LOCK)));
    if(!result && context)result=bb10_wpe_ime_test_physical_key(context,pressed,cap,symbol,qnx_modifiers,wpe_modifiers);
    if(context)g_object_unref(context);
    return result;
}
BB10_RESEARCH_API unsigned bb10_research_browser_probe_native_key_callbacks(void* handle)
{
    BrowserProbe* b=handle;if(!b)return 0;WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(b->display);
    if(!context)return 0;unsigned result=bb10_wpe_ime_native_key_callbacks(context);g_object_unref(context);return result;
}
BB10_RESEARCH_API unsigned bb10_research_browser_probe_native_key_match(void* handle)
{
    BrowserProbe* b=handle;if(!b)return 0;WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(b->display);
    if(!context)return 0;unsigned result=bb10_wpe_ime_native_key_match(context);g_object_unref(context);return result;
}
/* Test-only asynchronous adapter. The caller must join all posting threads
 * and close the returned queue on the UI thread before freeing the browser;
 * this is not wired to a system input session. */
static void async_ime_deliver(BB10IMEMessage kind,const char* text,guint cursor,gpointer data)
{
    WPEInputMethodContext* context=data;
    if(kind==BB10_IME_PREEDIT)bb10_wpe_ime_update(context,text,cursor);
    else bb10_wpe_ime_commit(context,text);
}
BB10_RESEARCH_API void* bb10_research_browser_probe_async_ime_open(void* handle,guint64* epoch)
{
    BrowserProbe* b=handle;if(!b || !epoch)return NULL;
    WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(b->display);if(!context)return NULL;
    GMainContext* owner=g_main_context_default();
    if(!g_main_context_acquire(owner)){g_object_unref(context);return NULL;}
    BB10IMEDispatch* queue=bb10_ime_dispatch_new(owner,async_ime_deliver,context,(GDestroyNotify)g_object_unref);
    if(!queue){g_main_context_release(owner);g_object_unref(context);return NULL;}
    *epoch=bb10_ime_dispatch_focus(queue);g_main_context_release(owner);
    return queue;
}
BB10_RESEARCH_API int bb10_research_browser_probe_async_ime_post(void* queue,guint64 epoch,int kind,const guint32* text,gsize count,guint cursor)
{return bb10_ime_dispatch_post(queue,epoch,(BB10IMEMessage)kind,text,count,cursor);}
/* Synthetic session routing only; these are not system IMF callbacks. */
BB10_RESEARCH_API int bb10_research_browser_probe_ime_route_register(void* queue,guint64 epoch,guint32 pid,guint32 component)
{return bb10_ime_session_register(pid,component,queue,epoch);}
BB10_RESEARCH_API int bb10_research_browser_probe_ime_route_post(guint32 pid,guint32 component,int kind,const guint32* text,gsize count,guint cursor)
{return bb10_ime_session_post(pid,component,(BB10IMEMessage)kind,text,count,cursor);}
BB10_RESEARCH_API int bb10_research_browser_probe_ime_route_retire(guint32 pid,guint32 component)
{return bb10_ime_session_retire(pid,component);}
BB10_RESEARCH_API int bb10_research_browser_probe_async_ime_close(void* queue)
{
    GMainContext* owner=g_main_context_default();if(!queue || !g_main_context_acquire(owner))return 0;
    bb10_ime_dispatch_close(queue);bb10_ime_dispatch_unref(queue);g_main_context_release(owner);return 1;
}
/* Qt handles the touchscreen while WPE dispatches IPC through GLib. Mirror
 * readable descriptors into the same GUI thread's dispatcher during a drag.
 * Only GLib consumes them. A changing/oversized poll set falls back to the timer. */
BB10_RESEARCH_API int bb10_research_browser_probe_poll_fds(void* handle,int* output,int capacity)
{
    GPollFD poll_fds[64];
    if(!handle || !output || capacity<=0)return 0;
    GMainContext* context=g_main_context_default();
    if(!g_main_context_acquire(context))return 0;
    gint priority,timeout;
    g_main_context_prepare(context,&priority);
    int size=g_main_context_query(context,priority,&timeout,poll_fds,G_N_ELEMENTS(poll_fds));
    int count=0;
    if(size<=(int)G_N_ELEMENTS(poll_fds)){
        for(int i=0;i<size && count<capacity;++i){
            if(poll_fds[i].fd>=0 && (poll_fds[i].events&G_IO_IN))output[count++]=poll_fds[i].fd;
        }
    }
    g_main_context_release(context);
    return count;
}
BB10_RESEARCH_API void bb10_research_browser_probe_screen_touch(void* handle,
    void (*handler)(void*,unsigned,unsigned,int,int,long long),void* data)
{
    BrowserProbe* b=handle;
    if(b){b->screen_touch_handler=handler;b->screen_touch_data=data;}
}

BB10_RESEARCH_API int bb10_research_dispatch_ready(void)
{
    return g_main_context_iteration(NULL,FALSE);
}
BB10_RESEARCH_API int bb10_research_browser_probe_iterate(void* handle)
{
    BrowserProbe* b=handle;if(!b)return g_main_context_iteration(NULL,FALSE);
    gboolean delivered_touch=FALSE;
    /* Keys reach the web view's own Screen window when the host forwards
     * keyboard input to it (ForeignWindowControl InputType::Keyboard); the
     * keyboard route reads them here. */
    /* Screen CREATE and CLOSE also bind the GPU child for the current
     * frame. The address bar can take keyboard ownership while the page
     * is resized, so keep draining this context with key routing off. */
    if(b->screen_touch_handler || b->screen_route || (g_getenv("BB10_RESEARCH_KEY_SELFTEST") && g_getenv("BB10_RESEARCH_SCREEN_KEY_TRACE"))){
        int flags=0,cap=0,symbol=0,modifiers=0,focused=0;
        BB10ScreenTouch touch;
        int result;
        gint64 drain_deadline=0;
        for(unsigned count=0; count<8; ++count){
            BB10LoopSample screen_sample=bb10_loop_sample();
            result=bb10_wpe_view_poll_screen_input(b->view,&flags,&cap,&symbol,&modifiers,&focused,
                                                  b->screen_route && b->screen_touch_handler?&touch:NULL);
            bb10_loop_report("screen_poll",screen_sample);
            if(result!=2)break;
            b->screen_touch_handler(b->screen_touch_data,touch.phase,touch.id,touch.x,touch.y,touch.timestamp);
            delivered_touch=TRUE;
            // The Q10 stamps physical contacts in monotonic nanoseconds. Catch up
            // on queued moves before paying for another GLib dispatch. Keep all
            // samples in order and yield at contact boundaries or a route change.
            if(touch.phase!=1 || touch.timestamp<=0 || !b->screen_route || !b->screen_touch_handler)break;
            gint64 now=g_get_monotonic_time();
            gint64 age=now-touch.timestamp/1000;
            if(age<16667 || age>5*G_USEC_PER_SEC)break;
            if(!drain_deadline)drain_deadline=now+4000;
            if(now>=drain_deadline)break;
        }
        if(result==1){
            gboolean pressed=!!(flags&KEY_DOWN);int routed=0;unsigned qnx_modifiers=0;
            if(b->screen_route && focused && (flags&KEY_CAP_VALID) && (flags&KEY_SYM_VALID)){
                WPEInputMethodContext* context=bb10_wpe_display_ref_last_ime(b->display);
                gboolean alt_key=(unsigned)cap==KEYCODE_LEFT_ALT || (unsigned)cap==KEYCODE_RIGHT_ALT;
                gboolean return_key=(unsigned)cap==KEYCODE_RETURN;
                if(alt_key)b->screen_alt_key_down=pressed;
                /* The Screen word mixes held state with the device's lock
                 * bookkeeping: a held Shift arrives as KEYMOD_SHIFT_LOCK
                 * (0x100) on every key that follows it -- "cap=0x73 sym=0x53
                 * mod=0x100" is Shift+s -- and only the Shift key's own press
                 * also carries the transient 0x1. Alt is the same story
                 * (0x404 while held). Passing that word through made the input
                 * service see "no shift" for a shifted cap and compose the
                 * lowercase letter, which is why nothing came out uppercase,
                 * and it also handed the chord a "locked Alt" the input
                 * service treats differently from a held one. Normalize to the
                 * transient bits; the raw word stays in the trace. */
                gboolean shift=!!(modifiers&(KEYMOD_SHIFT|KEYMOD_SHIFT_LOCK));
                gboolean ctrl=!!(modifiers&(KEYMOD_CTRL|KEYMOD_CTRL_LOCK));
                gboolean alt=alt_key || !!(modifiers&(KEYMOD_ALT|KEYMOD_ALT_LOCK)) || b->screen_alt_key_down;
                qnx_modifiers=(shift?KEYMOD_SHIFT:0u)|(ctrl?KEYMOD_CTRL:0u)|(alt?KEYMOD_ALT:0u);
                unsigned wpe_modifiers=(ctrl?1u:0u)|(shift?2u:0u)|(alt?4u:0u);
                /* The shell's latched Ctrl is applied here, not in the host
                 * listener: on this device physical keys arrive through the
                 * Screen queue (the Cascades listener sees nothing), so a
                 * host-side bit would never reach these events. One key
                 * spends the latch, and modifier keys do not spend it. */
                if(b->ctrl_latch && pressed && !ctrl && !alt_key && !((unsigned)cap>=0xf0e1 && (unsigned)cap<=0xf0ea)){
                    b->ctrl_latch=0;ctrl=TRUE;
                    qnx_modifiers|=KEYMOD_CTRL;wpe_modifiers|=1u;
                    if(g_getenv("BB10_RESEARCH_SCREEN_KEY_TRACE"))g_printerr("SHELL_KEY ctrl_latch=applied cap=0x%x\n",(unsigned)cap);
                }
                /* Alt+Return is the BB10 language-switch chord. A native field
                 * does not build a special event for it: it hands the physical
                 * key plus the Alt bit to the input service, which owns the
                 * chord. The earlier synthesized press/release pair was gated
                 * behind a fixture switch that the browser never sets, so its
                 * press fell through to the replay and submitted the form
                 * while the release was swallowed. Route every key -- Alt and
                 * Return included -- through the native physical path. */
                if(bb10_wpe_ime_test_fence_blocks(context) && !ime_fence_navigation((unsigned)cap)){routed=1;g_printerr("IMF_IDENTITY_BLOCK key=1\n");}
                else {
                    routed=deliver_keypad_digit(b,pressed,(unsigned)cap,(unsigned)symbol,wpe_modifiers,!!(modifiers&(KEYMOD_ALT_LOCK|KEYMOD_NUM_LOCK)));
                    if(!routed && context)routed=bb10_wpe_ime_test_physical_key(context,pressed,(unsigned)cap,(unsigned)symbol,qnx_modifiers,wpe_modifiers);
                }
                /* Alt+Return is reserved by BB10 for the input-method switch.
                 * A native field never submits a form on it, so the chord must
                 * never reach WebKit even when the service declines to answer:
                 * swallowing it here is what stops "Alt+Enter searches". */
                if(return_key && alt)routed=1;
                else if(!routed){
                    /* Alt+key with an alternate glyph is text, not an
                     * accelerator: the device already put ';' in `symbol` for
                     * Alt+j. Delivering the Alt bit too makes WebKit look for a
                     * shortcut and type nothing, so drop it for that case. */
                    unsigned replay_modifiers=wpe_modifiers;
                    if(alt && (unsigned)symbol!=(unsigned)cap)replay_modifiers&=~4u;
                    routed=bb10_wpe_replay_qnx_key(b->view,pressed,(unsigned)cap,(unsigned)symbol,replay_modifiers);
                }
                if(context)g_object_unref(context);
            }
            else if(g_getenv("BB10_RESEARCH_SCREEN_KEY_TRACE"))g_printerr("SCREEN_KEY_SKIP route=%d focused=%d cap_valid=%d sym_valid=%d cap=0x%x sym=0x%x mod=0x%x\n",(int)b->screen_route,!!focused,!!(flags&KEY_CAP_VALID),!!(flags&KEY_SYM_VALID),(unsigned)cap,(unsigned)symbol,(unsigned)modifiers);
            if(g_getenv("BB10_RESEARCH_SCREEN_KEY_TRACE"))g_printerr("SCREEN_KEY_TRACE pressed=%d repeat=%d cap_valid=%d sym_valid=%d focused=%d routed=%d alt_key=%d return_key=%d return_symbol=%d alt_mod=%d cap=0x%x sym=0x%x mod=0x%x norm=0x%x\n",pressed,!!(flags&KEY_REPEAT),!!(flags&KEY_CAP_VALID),!!(flags&KEY_SYM_VALID),!!focused,routed,(unsigned)cap==KEYCODE_LEFT_ALT || (unsigned)cap==KEYCODE_RIGHT_ALT,(unsigned)cap==KEYCODE_RETURN,symbol==13,!!(modifiers&KEYMOD_ALT),(unsigned)cap,(unsigned)symbol,(unsigned)modifiers,(unsigned)qnx_modifiers);return 1;
        }
        if(result<0){static int warned=0;if(!warned++){g_printerr("SCREEN_KEY_TRACE poll_error=%d\n",errno);}}
    }
    BB10LoopSample dispatch_sample=bb10_loop_sample();
    int dispatched=g_main_context_iteration(NULL,FALSE);
    bb10_loop_report("glib_iteration",dispatch_sample);
    return dispatched || delivered_touch;
}
/* Browser keyboard route: deliver physical keys that arrive on the web
 * view's Screen window to WebKit. Without an input method context (no
 * BB10_RESEARCH_IME) keys are delivered as plain key events. */
BB10_RESEARCH_API int bb10_research_browser_probe_set_keyboard_route(void* handle,int enabled)
{
    BrowserProbe* b=handle;if(!b || (enabled!=0 && enabled!=1))return 0;
    if(!enabled)memset(b->keypad_down,0,sizeof(b->keypad_down));
    b->screen_route=enabled;b->screen_alt_down=b->screen_alt_key_down=0;return 1;
}
/* Latch one Ctrl for the next physical key (the Q10 keyboard has no Ctrl key).
 * Returns the previous state so a caller can tell whether it changed. */
BB10_RESEARCH_API int bb10_research_browser_probe_set_ctrl_latch(void* handle,int latched)
{
    BrowserProbe* b=handle;if(!b)return -1;
    int previous=b->ctrl_latch;b->ctrl_latch=latched?1:0;return previous;
}
/* Remaining latch: 0 once a key spent it, 1 while still pending, -1 on error.
 * The host polls this to release the shell button. */
BB10_RESEARCH_API int bb10_research_browser_probe_ctrl_latch(void* handle)
{
    BrowserProbe* b=handle;return b?b->ctrl_latch:-1;
}
BB10_RESEARCH_API int bb10_research_browser_probe_set_screen_route(void* handle,int enabled)
{
    BrowserProbe* b=handle;if(!b || (enabled!=0 && enabled!=1) || !g_getenv("BB10_RESEARCH_KEY_SELFTEST") || !g_getenv("BB10_RESEARCH_SCREEN_KEY_ROUTE"))return 0;
    b->screen_route=enabled;b->screen_alt_down=b->screen_alt_key_down=0;return 1;
}
BB10_RESEARCH_API int bb10_research_browser_probe_note_alt(void* handle,int pressed)
{
    BrowserProbe* b=handle;if(!b || !b->screen_route || (pressed!=0 && pressed!=1))return 0;
    b->screen_alt_key_down=pressed;return 1;
}
BB10_RESEARCH_API int bb10_research_browser_probe_alt_held(void* handle)
{BrowserProbe* b=handle;return b && b->screen_route && b->screen_alt_key_down;}
BB10_RESEARCH_API int bb10_research_browser_probe_alt_enter_pending(void* handle)
{BrowserProbe* b=handle;return b && b->screen_route ? b->screen_alt_down : -1;}
BB10_RESEARCH_API void bb10_research_browser_probe_note_alt_enter(void* handle,int pressed,int sent)
{BrowserProbe* b=handle;if(b && b->screen_route)b->screen_alt_down=pressed && sent;}
BB10_RESEARCH_API int bb10_research_browser_probe_finished(void* handle)
{return handle ? ((BrowserProbe*)handle)->finished : 0;}
BB10_RESEARCH_API int bb10_research_browser_probe_failed(void* handle)
{return handle ? ((BrowserProbe*)handle)->failed : 1;}
BB10_RESEARCH_API int bb10_research_browser_probe_loading(void* handle)
{return handle ? webkit_web_view_is_loading(((BrowserProbe*)handle)->webview) : 0;}
BB10_RESEARCH_API const char* bb10_research_browser_probe_uri(void* handle)
{return handle ? webkit_web_view_get_uri(((BrowserProbe*)handle)->webview) : NULL;}
BB10_RESEARCH_API unsigned bb10_research_browser_probe_frames(void* handle)
{return handle ? ((BrowserProbe*)handle)->frames : 0;}
BB10_RESEARCH_API const char* bb10_research_browser_probe_title(void* handle)
{return handle ? webkit_web_view_get_title(((BrowserProbe*)handle)->webview) : NULL;}
/* Pending JavaScript dialog. Returns its serial (0 when none). The strings
 * stay valid until the dialog is answered or abandoned; the host must copy
 * them before calling iterate, respond or free. */
BB10_RESEARCH_API unsigned bb10_research_browser_probe_dialog_peek(void* handle,int* type,const char** message,const char** default_text,int* offer_suppress)
{
    BrowserProbe* b=handle;
    if(type)*type=0;
    if(message)*message=NULL;
    if(default_text)*default_text=NULL;
    if(offer_suppress)*offer_suppress=0;
    if(!b || !b->dialog || !b->dialog_serial)return 0;
    WebKitScriptDialogType kind=webkit_script_dialog_get_dialog_type(b->dialog);
    if(type)*type=dialog_type(kind);
    if(message)*message=webkit_script_dialog_get_message(b->dialog);
    if(default_text && kind==WEBKIT_SCRIPT_DIALOG_PROMPT)*default_text=webkit_script_dialog_prompt_get_default_text(b->dialog);
    if(offer_suppress)*offer_suppress=b->dialog_offer_suppress;
    return b->dialog_serial;
}
/* Answer the dialog with this serial. accepted: OK/leave page (1) or
 * cancel/stay (0). text is the prompt result and is used only when accepted;
 * a cancelled prompt returns null to the page. Returns 1 if applied, 0 if the
 * serial is stale or arguments are invalid (the answer is then ignored). */
BB10_RESEARCH_API int bb10_research_browser_probe_dialog_respond(void* handle,unsigned serial,int accepted,const char* text,int suppress)
{
    BrowserProbe* b=handle;
    if(!b || !b->dialog || (accepted!=0 && accepted!=1) || (suppress!=0 && suppress!=1))return 0;
    WebKitScriptDialogType kind=webkit_script_dialog_get_dialog_type(b->dialog);
    if(kind==WEBKIT_SCRIPT_DIALOG_PROMPT && accepted && (!text || !g_utf8_validate(text,-1,NULL)))return 0;
    if(!bb10_script_dialog_answer(&b->dialog_policy,serial,suppress))return 0;
    WebKitScriptDialog* dialog=b->dialog;b->dialog=NULL;b->dialog_serial=0;b->dialog_offer_suppress=0;
    if(kind==WEBKIT_SCRIPT_DIALOG_CONFIRM || kind==WEBKIT_SCRIPT_DIALOG_BEFORE_UNLOAD_CONFIRM)
        webkit_script_dialog_confirm_set_confirmed(dialog,accepted);
    else if(kind==WEBKIT_SCRIPT_DIALOG_PROMPT)
        webkit_script_dialog_prompt_set_text(dialog,accepted ? text : NULL);
    webkit_script_dialog_close(dialog);webkit_script_dialog_unref(dialog);
    return 1;
}
enum { BB10_OPTION_ENABLED=1, BB10_OPTION_GROUP_LABEL=2, BB10_OPTION_GROUP_CHILD=4, BB10_OPTION_SELECTED=8 };
/* Pending <select> popup. Returns its serial (0 when none) and item count. */
BB10_RESEARCH_API unsigned bb10_research_browser_probe_option_menu_peek(void* handle,unsigned* count)
{
    BrowserProbe* b=handle;if(count)*count=0;
    if(!b || !b->option_menu || !b->option_serial)return 0;
    if(count)*count=webkit_option_menu_get_n_items(b->option_menu);
    return b->option_serial;
}
/* One item of the pending popup. label stays valid until the popup is
 * answered or closed; copy it before iterating again. */
BB10_RESEARCH_API int bb10_research_browser_probe_option_menu_item(void* handle,unsigned serial,unsigned index,const char** label,int* flags)
{
    BrowserProbe* b=handle;if(label)*label=NULL;if(flags)*flags=0;
    if(!b || !b->option_menu || !serial || serial!=b->option_serial || index>=webkit_option_menu_get_n_items(b->option_menu))return 0;
    WebKitOptionMenuItem* item=webkit_option_menu_get_item(b->option_menu,index);if(!item)return 0;
    if(label)*label=webkit_option_menu_item_get_label(item);
    if(flags)*flags=(webkit_option_menu_item_is_enabled(item)?BB10_OPTION_ENABLED:0)|(webkit_option_menu_item_is_group_label(item)?BB10_OPTION_GROUP_LABEL:0)
        |(webkit_option_menu_item_is_group_child(item)?BB10_OPTION_GROUP_CHILD:0)|(webkit_option_menu_item_is_selected(item)?BB10_OPTION_SELECTED:0);
    return 1;
}
/* Answer the popup with this serial: index of an enabled option, or -1 to
 * cancel without a change. Returns 0 for a stale serial or an index that is
 * out of range, disabled or a group label (the popup then stays open). */
BB10_RESEARCH_API int bb10_research_browser_probe_option_menu_respond(void* handle,unsigned serial,int index)
{
    BrowserProbe* b=handle;
    if(!b || !b->option_menu || !serial || serial!=b->option_serial)return 0;
    if(index==-1){option_menu_cancel(b);return 1;}
    if(index<0 || (unsigned)index>=webkit_option_menu_get_n_items(b->option_menu))return 0;
    WebKitOptionMenuItem* item=webkit_option_menu_get_item(b->option_menu,(unsigned)index);
    if(!item || !webkit_option_menu_item_is_enabled(item) || webkit_option_menu_item_is_group_label(item))return 0;
    WebKitOptionMenu* menu=g_object_ref(b->option_menu);option_menu_release(b);
    webkit_option_menu_activate_item(menu,(unsigned)index);g_object_unref(menu);
    return 1;
}
enum { BB10_EDIT_COPY=1, BB10_EDIT_CUT=2, BB10_EDIT_PASTE=3, BB10_EDIT_SELECT_ALL=4 };
/* Run an editing command on the focused frame. Paste first reflects text
 * another app may have copied since the view gained focus. Returns 1 if the
 * command was issued; WebKit ignores it when it does not apply (for example
 * copy without a selection), which this call cannot observe. */
BB10_RESEARCH_API int bb10_research_browser_probe_edit(void* handle,int command)
{
    BrowserProbe* b=handle;if(!b || !b->webview)return 0;
    const char* name=NULL;
    switch(command){
    case BB10_EDIT_COPY:name=WEBKIT_EDITING_COMMAND_COPY;break;
    case BB10_EDIT_CUT:name=WEBKIT_EDITING_COMMAND_CUT;break;
    case BB10_EDIT_PASTE:name=WEBKIT_EDITING_COMMAND_PASTE;bb10_wpe_display_sync_clipboard(b->display);break;
    case BB10_EDIT_SELECT_ALL:name=WEBKIT_EDITING_COMMAND_SELECT_ALL;break;
    default:return 0;
    }
    webkit_web_view_execute_editing_command(b->webview,name);
    return 1;
}
/* Latest selection geometry from WebKit (see bb10-selection-geometry.h).
 * The host compares identifier to detect changes after each iterate. */
BB10_RESEARCH_API int bb10_research_browser_probe_selection_geometry(void* handle,BB10SelectionGeometry* geometry)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview){if(geometry)memset(geometry,0,sizeof(*geometry));return 0;}
    return bb10_webkit_web_view_get_selection_geometry(b->webview,geometry);
}
/* Touch text selection (see bb10-selection-gesture.h). mode is one of
 * BB10_SELECT_*: 1..3 start a word/sentence/paragraph selection at the point,
 * 4/5 drag one end of the current selection to the point. Returns 1 when the
 * script was queued; the selection and the text arrive asynchronously, and the
 * shell learns about them from selection_geometry. */
BB10_RESEARCH_API int bb10_research_browser_probe_select_text(void* handle,int x,int y,int mode)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview)return 0;
    int queued=bb10_webkit_web_view_bb10_select_text(b->webview,x,y,mode);
    if(g_getenv("BB10_RESEARCH_SELECT_TRACE"))g_printerr("SEL_TOUCH mode=%d x=%d y=%d queued=%d\n",mode,x,y,queued);
    return queued;
}
BB10_RESEARCH_API int bb10_research_browser_probe_clear_selection(void* handle)
{
    BrowserProbe* b=handle;if(!b || !b->webview)return 0;
    int queued=bb10_webkit_web_view_bb10_clear_selection(b->webview);
    if(g_getenv("BB10_RESEARCH_SELECT_TRACE"))g_printerr("SEL_TOUCH clear queued=%d\n",queued);
    return queued;
}
/* The loupe's ‹ › arrows: move the caret one character, no selection. */
BB10_RESEARCH_API int bb10_research_browser_probe_move_caret(void* handle,int dir)
{
    BrowserProbe* b=handle;if(!b || !b->webview)return 0;
    int queued=bb10_webkit_web_view_bb10_move_caret(b->webview,dir);
    if(g_getenv("BB10_RESEARCH_SELECT_TRACE"))g_printerr("SEL_TOUCH caret dir=%d queued=%d\n",dir,queued);
    return queued;
}
/* Selected text as of the last selection script this process ran. */
BB10_RESEARCH_API int bb10_research_browser_probe_selected_text(void* handle,char* buffer,int capacity)
{
    BrowserProbe* b=handle;if(!b || !b->webview)return 0;
    return bb10_webkit_web_view_bb10_selected_text(b->webview,buffer,capacity);
}
/* Is the given point editable (input, textarea or contenteditable)? The stock
 * browser shows its magnifier only there, so the host asks before drawing one.
 * The answer arrives asynchronously and is tagged with serial. */
BB10_RESEARCH_API int bb10_research_browser_probe_probe_editable(void* handle,int x,int y,unsigned serial)
{
    BrowserProbe* b=handle;if(!b || !b->webview)return 0;
    return bb10_webkit_web_view_bb10_probe_editable(b->webview,x,y,serial);
}
BB10_RESEARCH_API int bb10_research_browser_probe_editable_result(void* handle,unsigned* serial)
{
    BrowserProbe* b=handle;if(!b || !b->webview)return -1;
    return bb10_webkit_web_view_bb10_editable_result(b->webview,serial);
}
/* Estimated progress of the current load, 0.0 to 1.0. */
BB10_RESEARCH_API double bb10_research_browser_probe_progress(void* handle)
{BrowserProbe* b=handle;return b && b->webview ? webkit_web_view_get_estimated_load_progress(b->webview) : 0.0;}
BB10_RESEARCH_API void bb10_research_browser_probe_stop(void* handle)
{BrowserProbe* b=handle;if(b && b->webview)webkit_web_view_stop_loading(b->webview);}
/* Counter of committed main-frame loads (0 before the first). */
BB10_RESEARCH_API unsigned bb10_research_browser_probe_commit_serial(void* handle)
{BrowserProbe* b=handle;return b ? b->commit_serial : 0;}
/* Let the host render load failures: WebKit's default page is suppressed. */
BB10_RESEARCH_API int bb10_research_browser_probe_set_error_pages(void* handle,int enabled)
{BrowserProbe* b=handle;if(!b || (enabled!=0 && enabled!=1))return 0;b->error_pages=enabled;return 1;}
/* Last load failure that should be shown (cancelled loads are not
 * reported). Returns its serial (0: none yet). kind: 1 network or other,
 * 2 certificate (tls_flags holds GTlsCertificateFlags). Strings stay valid
 * until the next iterate or load call. */
BB10_RESEARCH_API unsigned bb10_research_browser_probe_failure_peek(void* handle,int* kind,const char** uri,const char** message,unsigned* tls_flags)
{
    BrowserProbe* b=handle;
    if(kind)*kind=0;
    if(uri)*uri=NULL;
    if(message)*message=NULL;
    if(tls_flags)*tls_flags=0;
    if(!b || !b->failure_serial)return 0;
    if(kind)*kind=b->failure_kind;
    if(uri)*uri=b->failure_uri;
    if(message)*message=b->failure_message;
    if(tls_flags)*tls_flags=b->failure_tls;
    return b->failure_serial;
}
/* Show host-provided HTML in place of a page that failed to load; uri is
 * the failed address, kept as the page URI so reload retries it. */
BB10_RESEARCH_API int bb10_research_browser_probe_show_error_page(void* handle,const char* html,const char* uri)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview || !html || !uri || !g_utf8_validate(html,-1,NULL))return 0;
    b->finished=0;b->failed=0;
    b->starting_error_page = TRUE;
    webkit_web_view_load_alternate_html(b->webview,html,uri,NULL);
    return 1;
}
/* Serialized session (back/forward list) of the view, for a tab being left.
 * Returns a buffer to release with ..._session_free(), or NULL. */
BB10_RESEARCH_API void* bb10_research_browser_probe_session_save(void* handle,size_t* length)
{
    BrowserProbe* b=handle;if(length)*length=0;
    if(!b || !b->webview || !length)return NULL;
    WebKitWebViewSessionState* state=webkit_web_view_get_session_state(b->webview);if(!state)return NULL;
    GBytes* bytes=webkit_web_view_session_state_serialize(state);webkit_web_view_session_state_unref(state);
    if(!bytes)return NULL;
    gsize size=0;gpointer data=g_bytes_unref_to_data(bytes,&size);
    if(!data || !size){g_free(data);return NULL;}
    *length=size;return data;
}
BB10_RESEARCH_API void bb10_research_browser_probe_session_free(void* data){g_free(data);}
/* Replace the view's back/forward list with a saved session and load its
 * current page. Returns 1 if a page is being loaded, 0 if the data was not
 * a valid session or it was empty (the view is unchanged in the first case,
 * empty in the second). Dialogs and popups of the page being left end. */
BB10_RESEARCH_API int bb10_research_browser_probe_session_restore(void* handle,const void* data,size_t length)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview || !data || !length)return 0;
    GBytes* bytes=g_bytes_new(data,length);
    WebKitWebViewSessionState* state=webkit_web_view_session_state_new(bytes);g_bytes_unref(bytes);
    if(!state)return 0;
    dialog_abandon(b);option_menu_cancel(b);
    webkit_web_view_restore_session_state(b->webview,state);webkit_web_view_session_state_unref(state);
    WebKitBackForwardListItem* current=webkit_back_forward_list_get_current_item(webkit_web_view_get_back_forward_list(b->webview));
    if(!current)return 0;
    b->finished=0;b->failed=0;b->tls_errors=0;
    webkit_web_view_go_to_back_forward_list_item(b->webview,current);
    return 1;
}
/* Empty the view for a new tab: stop loading and clear the back/forward
 * list. No blank page is loaded, because it would become the tab's first
 * history entry; the previous page stays in the view, hidden by the host's
 * home screen, until the tab's first navigation replaces it. The host must
 * not read uri/title for the tab until then. */
BB10_RESEARCH_API int bb10_research_browser_probe_session_reset(void* handle)
{
    BrowserProbe* b=handle;
    if(!b || !b->webview || !b->blank_session)return 0;
    dialog_abandon(b);option_menu_cancel(b);
    webkit_web_view_stop_loading(b->webview);
    webkit_web_view_restore_session_state(b->webview,b->blank_session);
    b->finished=1;b->failed=0;b->tls_errors=0;
    return 1;
}
/* A page asked for a new window (user-initiated). Returns the request's
 * serial (0: none yet); uri stays valid until the next iterate. */
BB10_RESEARCH_API unsigned bb10_research_browser_probe_new_window_peek(void* handle,const char** uri)
{
    BrowserProbe* b=handle;if(uri)*uri=NULL;
    if(!b || !b->new_window_serial)return 0;
    if(uri)*uri=b->new_window_uri;
    return b->new_window_serial;
}
BB10_RESEARCH_API void bb10_research_browser_probe_free(void* handle)
{
    BrowserProbe* b=handle;if(!b)return;
    if(b->recovery_source)g_source_remove(b->recovery_source);
    if(b->webview)g_signal_handlers_disconnect_by_data(b->webview,b);
    if(b->view)g_signal_handlers_disconnect_by_data(b->view,b);
    dialog_abandon(b);option_menu_cancel(b);
    if(b->webview)webkit_web_view_stop_loading(b->webview);
    if(b->view)bb10_wpe_view_shutdown(b->view);
    g_free(b->failure_uri);g_free(b->failure_message);g_free(b->new_window_uri);
    g_free(b->blocked_uri);g_free(b->unwrap_uri);g_free(b->requested_uri);g_free(b->recovered_for);
    if(b->blank_session)webkit_web_view_session_state_unref(b->blank_session);
    g_clear_object(&b->view);g_clear_object(&b->webview);
    g_clear_object(&b->display);g_free(b);
}
