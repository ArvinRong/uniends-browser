// Uninstalled research host. It is not a daily-use browser or a release UI.
#include <bb/cascades/Application>
#include <clipboard/clipboard.h>
#include <stdlib.h>
#include <bb/MemoryInfo>
#include <bb/LowMemoryWarningLevel>
#include <bb/cascades/Page>
#include <bb/cascades/Container>
#include <bb/cascades/ForeignWindowControl>
#include <bb/cascades/ActionItem>
#include <bb/cascades/ActionSet>
#include <bb/cascades/LayoutUpdateHandler>
#include <bb/cascades/TouchBehavior>
#include <bb/cascades/ImageView>
#include <QtCore/QCryptographicHash>
#include <bb/cascades/StackLayout>
#include <bb/cascades/StackLayoutProperties>
#include <bb/cascades/LayoutOrientation>
#include <bb/cascades/TextField>
#include <bb/cascades/TextArea>
#include <bb/cascades/TextEditor>
#include <bb/cascades/TextFormat>
#include <bb/cascades/TextStyleDefinition>
#include <bb/cascades/FontSize>
#include <bb/cascades/TextFieldInputMode>
#include <bb/cascades/TextInputProperties>
#include <bb/cascades/Button>
#include <bb/cascades/Label>
#include <bb/cascades/TouchEvent>
#include <bb/cascades/TouchType>
#include <bb/cascades/KeyListener>
#include <bb/cascades/Window>
#include <bb/cascades/ScreenIdleMode>
#include <bb/cascades/KeyEvent>
#include <bb/cascades/FocusPolicy>
#include <bb/cascades/InputType>
#include <bb/cascades/WebPage>
#include <bb/cascades/WebPageEventHandler>
#include <bb/cascades/WebSettings>
#include <bb/cascades/WebView>
#include <bb/cascades/Invocation>
#include <bb/cascades/InvokeQuery>
#include <bb/PpsObject>
#include <bb/ImageData>
#include <bb/PixelFormat>
#include <QtCore/QVariant>
#include <QtCore/QBuffer>
#include <QtCore/QtConcurrentRun>
#include <QtGui/QImage>
#include <bb/cascades/PinchEvent>
#include <bb/cascades/PinchHandler>
#include <QtCore/QRect>
#include <QtCore/QRectF>
#include <QtCore/QTimer>
#include <QtCore/QAtomicInt>
#include <QtCore/QEvent>
#include <QtCore/QSocketNotifier>
#include <QtCore/QScopedValueRollback>
#include <QtCore/QTime>
#include <QtCore/QHash>
#include <QtCore/QUrl>
#include <QtCore/QCoreApplication>
#include <QtCore/QFile>
#include <QtCore/QTextStream>
#include <QtCore/QSettings>
#include <QtCore/QVector>
#include <QtCore/QSet>
#include <QtCore/qnumeric.h>
#include <bb/AbstractBpsEventHandler>
#include <bps/screen.h>
#include <screen/screen.h>
#include "bb10-loop-profile.h"
#include "browser-shell/browser-shell.h"
#include "browser-shell/browser-script-dialog.h"
#include "browser-shell/browser-option-menu.h"
#include "browser-shell/browser-downloads.h"
#include "browser-shell/browser-i18n.h"
#include "browser-shell/browser-library-controller.h"
#include "bb10-selection-geometry.h"
#include "bb10-address-input.h"
#include "bb10-tab-list.h"
#include <bb/cascades/AbsoluteLayoutProperties>
#include <bb/cascades/AbsoluteLayout>
#include <bb/cascades/Color>
#include <bb/cascades/TouchPropagationMode>
#include <bb/cascades/OverlapTouchPolicy>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/keycodes.h>
#include <sys/stat.h>
#include <pthread.h>
#include <stdint.h>
#include <cmath>
#include <unistd.h>
using namespace bb::cascades;
/* stdout is shared with child processes and is unbuffered; puts() can be
 * interleaved byte-by-byte with their traces. Emit a test marker in one write. */
static void reportFixtureMarker(const char* marker)
{(void)write(STDOUT_FILENO,marker,strlen(marker));}
static long long monotonicMilliseconds(){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (long long)t.tv_sec*1000+t.tv_nsec/1000000;}

static QByteArray encodeHomeThumbnail(const QImage& source)
{
    const int side=qMin(source.width(),source.height());
    const QImage tile=source.copy((source.width()-side)/2,0,side,side)
        .scaled(180,180,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    QByteArray thumbnail;
    QBuffer buffer(&thumbnail);
    if(!buffer.open(QIODevice::WriteOnly) || !tile.save(&buffer,"PNG"))return QByteArray();
    return thumbnail;
}
// Observe only the app's existing BPS stream. Cascades retains the Screen
// context and remains the sole source of input events forwarded to WebKit.
class ScreenTouchTrace : public bb::AbstractBpsEventHandler {
public:
    ScreenTouchTrace() { subscribe(screen_get_domain()); }
private:
    void event(bps_event_t* message) override {
        if (bps_event_get_code(message) != BPS_SCREEN_EVENT)
            return;
        screen_event_t raw = screen_event_get_event(message);
        int type = 0, pos[2] = { 0, 0 };
        long long timestamp = 0;
        if (!raw || screen_get_event_property_iv(raw, SCREEN_PROPERTY_TYPE, &type)
            || (type != SCREEN_EVENT_MTOUCH_TOUCH && type != SCREEN_EVENT_MTOUCH_MOVE && type != SCREEN_EVENT_MTOUCH_RELEASE)
            || screen_get_event_property_llv(raw, SCREEN_PROPERTY_TIMESTAMP, &timestamp)
            || screen_get_event_property_iv(raw, SCREEN_PROPERTY_POSITION, pos))
            return;
        struct timespec wall;
        if (clock_gettime(CLOCK_REALTIME, &wall))
            return;
        char line[176];
        int len = snprintf(line, sizeof(line), "SCROLL_TRACE stage=screen_delivery us=%lld raw_ns=%lld wall_ns=%lld type=%d y=%d\n",
            monotonicMilliseconds() * 1000, timestamp, (long long)wall.tv_sec * 1000000000 + wall.tv_nsec, type, pos[1]);
        if (len > 0 && len < (int)sizeof(line))
            (void)write(STDOUT_FILENO, line, len);
    }
};
static long long processCpuMicroseconds(){struct timespec t;if(clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t))return -1;return (long long)t.tv_sec*1000000+t.tv_nsec/1000;}
struct ResearchWPEColor {double red,green,blue,alpha;};
static int testUnderlineAPI(void* library){
    typedef void* (*Create)(unsigned,unsigned);typedef void* (*Copy)(void*);typedef void (*Free)(void*);
    typedef void (*Set)(void*,const ResearchWPEColor*);typedef const ResearchWPEColor* (*Get)(void*);typedef int (*Has)(void*);
    Create create=reinterpret_cast<Create>(dlsym(library,"wpe_input_method_underline_new"));
    Copy copy=reinterpret_cast<Copy>(dlsym(library,"wpe_input_method_underline_copy"));
    Free release=reinterpret_cast<Free>(dlsym(library,"wpe_input_method_underline_free"));
    Set set=reinterpret_cast<Set>(dlsym(library,"wpe_input_method_underline_set_color"));
    Get get=reinterpret_cast<Get>(dlsym(library,"wpe_input_method_underline_get_color"));
    Has has=reinterpret_cast<Has>(dlsym(library,"wpe_input_method_underline_has_color"));
    if(!create || !copy || !release || !set || !get || !has){puts("FAIL underline fixture symbol lookup");return 30;}
    void* original=create(1,4);if(!original){puts("FAIL underline fixture allocation");return 31;}
    const ResearchWPEColor* current=get(original);
    bool ok=current && !has(original) && current->red==0 && current->green==0 && current->blue==0 && current->alpha==1;
    ResearchWPEColor explicitColor={0.25,0.5,0.75,1},transparent={0,0,0,0};
    set(original,&explicitColor);current=get(original);
    ok=ok && has(original) && current && current->red==0.25 && current->green==0.5 && current->blue==0.75 && current->alpha==1;
    void* duplicate=copy(original);if(!duplicate){release(original);puts("FAIL underline fixture copy");return 32;}
    set(original,NULL);current=get(original);
    ok=ok && !has(original) && current && current->red==0 && current->green==0 && current->blue==0 && current->alpha==1;
    current=get(duplicate);
    ok=ok && has(duplicate) && current && current->red==0.25 && current->green==0.5 && current->blue==0.75 && current->alpha==1;
    set(original,&transparent);current=get(original);
    ok=ok && has(original) && current && current->alpha==0 && current->red==0 && current->green==0 && current->blue==0;
    release(duplicate);release(original);
    if(!ok){puts("FAIL underline fixture color semantics");return 33;}
    puts("PASS Q10 WPE underline default, explicit, reset and copy API; no rendering tested");return 0;
}
static bool applicationIsForeground(){
    bool fullscreen=false,awake=false;QObject* app=QCoreApplication::instance();
    return app && QMetaObject::invokeMethod(app,"isFullscreen",Qt::DirectConnection,Q_RETURN_ARG(bool,fullscreen))
        && QMetaObject::invokeMethod(app,"isAwake",Qt::DirectConnection,Q_RETURN_ARG(bool,awake)) && fullscreen && awake;
}
static QByteArray touchIsolationPath(const char* name){
    if(qgetenv("BB10_RESEARCH_KEY_SELFTEST")!="1" || qgetenv("BB10_RESEARCH_TOUCH_ISOLATION")!="1")return QByteArray();
    QByteArray sandbox=qgetenv("SANDBOX");if(sandbox.isEmpty())return QByteArray();
    return sandbox+"/data/"+name;
}
// The measured contact-minus-target bias belongs to this installation.
static const int defaultPageZoomPercent=120;
static const char pagePreferencesFile[]="data/bb10-browser/preferences.ini";
static const char pageZoomKey[]="browser/pageZoomPercent";

static int savedPageZoomPercent()
{
    QSettings settings(QLatin1String(pagePreferencesFile),QSettings::IniFormat);
    bool ok=false;
    const int percent=settings.value(QLatin1String(pageZoomKey)).toInt(&ok);
    return ok && percent>=50 && percent<=200 && percent%10==0 ? percent : defaultPageZoomPercent;
}

static QPoint readWebTouchBias()
{
    // Screen already supplies coordinates in view pixels. A per-user finger
    // bias may be tested explicitly, but must not shift ordinary hit tests.
    if(qgetenv("BB10_RESEARCH_TEST_TOUCH_BIAS")!="1")return QPoint();
    QFile file(QLatin1String("data/bb10-browser/web-touch-bias.txt"));
    if(!file.open(QIODevice::ReadOnly))return QPoint();
    const QList<QByteArray> axes=file.readLine(64).simplified().split(' ');
    if(axes.size()!=2)return QPoint();
    bool validX=false,validY=false;
    const int x=axes[0].toInt(&validX),y=axes[1].toInt(&validY);
    return validX&&validY&&x>=-64&&x<=64&&y>=-64&&y<=64?QPoint(x,y):QPoint();
}

static void traceApplicationState(const char* stage){
    if(qgetenv("BB10_RESEARCH_TOUCH_TRACE")!="1" && qgetenv("BB10_RESEARCH_FOREGROUND_TEST")!="1" && qgetenv("BB10_RESEARCH_CURSOR_FIXTURE")!="1")return;
    bool fullscreen=false,awake=false,thumbnail=false,invisible=false;
    QObject* app=QCoreApplication::instance();
    bool known=app && QMetaObject::invokeMethod(app,"isFullscreen",Qt::DirectConnection,Q_RETURN_ARG(bool,fullscreen))
        && QMetaObject::invokeMethod(app,"isAwake",Qt::DirectConnection,Q_RETURN_ARG(bool,awake))
        && QMetaObject::invokeMethod(app,"isThumbnailed",Qt::DirectConnection,Q_RETURN_ARG(bool,thumbnail))
        && QMetaObject::invokeMethod(app,"isInvisible",Qt::DirectConnection,Q_RETURN_ARG(bool,invisible));
    printf("TOUCH_APP_STATE stage=%s time_ms=%lld known=%d fullscreen=%d awake=%d thumbnail=%d invisible=%d\n",stage,monotonicMilliseconds(),known,fullscreen,awake,thumbnail,invisible);
}
static const char* scrollFixture="<!doctype html><html><head><title>SCROLL WAIT</title><meta name='viewport' content='width=device-width,initial-scale=1'></head><body style='height:5000px;margin:0;background:repeating-linear-gradient(#48b 0px,#48b 40px,#eba 40px,#eba 80px)'><script>var count=0,start=0;function step(t){if(!start)start=t;window.scrollTo(0,Math.min(1500,Math.floor((t-start)*0.5)));count++;if(t-start<3000)requestAnimationFrame(step);else document.title='SCROLL:'+count+':'+Math.floor(window.scrollY)}setTimeout(function(){requestAnimationFrame(step)},500)</script></body></html>";
static const char* keySelfTestFixture="<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'><title>KEY SELF TEST</title><style>body{font:16px sans-serif;margin:8px}input{width:95%;height:45px;font-size:22px}#status{margin-top:8px;color:#155}</style></head><body><b>网页输入框</b><p>测试输入法、候选、退格和回车。</p><form id='form'><input id='field' autocomplete='off'><button>提交</button></form><div id='status'>事件：等待输入</div><script>var f=document.getElementById('field'),s=document.getElementById('status'),active=false,n=0;function show(name){s.textContent='事件：'+name+'；长度：'+f.value.length+'；组合中：'+(active?'是':'否')+'；次数：'+(++n)}f.addEventListener('compositionstart',function(){active=true;show('组合开始')});f.addEventListener('compositionupdate',function(){show('组合更新')});f.addEventListener('compositionend',function(){active=false;show('组合结束')});f.addEventListener('input',function(){show('输入')});f.addEventListener('focus',function(){show('获得焦点')});f.addEventListener('blur',function(){show('失去焦点')});document.getElementById('form').addEventListener('submit',function(e){e.preventDefault();show('表单已提交')});</script></body></html>";
static const char* identityTraceFixture="<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'><title>IDENTITY TRACE</title><style>body{font:16px sans-serif}input{height:45px;width:90%}</style></head><body><p>焦点身份诊断：A → B → A</p><input id='a' value='a&#x1F600;b'><input id='b' value='test'><p id='status'>等待</p><script>var a=document.getElementById('a'),b=document.getElementById('b'),s=document.getElementById('status'),started=false;function inspect(){var v=a.value,bad=0,repl=0;for(var i=0;i<v.length;i++){var c=v.charCodeAt(i);if(c===65533)repl++;if(c>=55296&&c<=56319){if(i+1<v.length&&v.charCodeAt(i+1)>=56320&&v.charCodeAt(i+1)<=57343)i++;else bad++}else if(c>=56320&&c<=57343)bad++}s.textContent='孤立代理:'+bad+' 替换符:'+repl+' 长度:'+v.length+' 光标:'+a.selectionStart}function step(e,label){e.focus();if(e===a)e.setSelectionRange(1,3);if(e===b)e.setSelectionRange(4,4);s.textContent=label}a.addEventListener('input',inspect);function start(){if(started)return;started=true;setTimeout(function(){step(a,'A1')},400);setTimeout(function(){step(b,'B')},1600);setTimeout(function(){step(a,'A2')},2800);setTimeout(function(){a.setSelectionRange(2,2);inspect()},3400)}a.addEventListener('focus',start);b.addEventListener('focus',start)</script></body></html>";
struct RecordedPhysicalKey {int delay,cap,symbol,modifiers,pressed,repeat;};


struct Engine {
    void *library;
    void* (*create)(const char*,const char*,int,int);
    int (*prepareWindow)(void*,int,int)=0;
    void* (*createSession)(const char*,const char*,int,int,int)=0;
    void (*load)(void*,const char*);
    void (*load_html)(void*,const char*);
    int (*back)(void*);
    int (*forward)(void*);
    int (*can_back)(void*);
    int (*can_forward)(void*);
    void (*reload)(void*);
    int (*set_desktop)(void*,int);
    int (*has_reloadable_uri)(void*);
    void (*resize)(void*,int,int);
    int (*visible)(void*,int);
    int (*focus)(void*,int);
    int (*touch)(void*,unsigned,unsigned,double,double);
    int (*timedTouch)(void*,unsigned,unsigned,double,double,unsigned)=0;
    void (*memoryWarning)(int)=0;
    void (*reportProcessRoles)()=0;
    int (*pollFds)(void*,int*,int)=0;
    int (*qnx_key)(void*,int,unsigned,unsigned,unsigned);
    int (*screen_route)(void*,int);
    void (*screenTouch)(void*,void(*)(void*,unsigned,unsigned,int,int,long long),void*)=0;
    int (*screen_note_alt)(void*,int);
    int (*screen_alt_held)(void*);
    int (*screen_alt_enter_pending)(void*);
    void (*screen_note_alt_enter)(void*,int,int);
    int (*ime_update)(void*,const char*,unsigned);
    int (*ime_style_fixture)(void*,unsigned);
    int (*ime_commit)(void*,const char*);
    int (*imf_cursor_fixture)(uint32_t,uint32_t,int);
    int (*native_key_fixture)(void*);
    int (*native_alt_fixture)(void*,int);
    int (*native_modifier_fixture)(void*,int,unsigned,unsigned);
    int (*physical_key_fixture)(void*,int,unsigned,unsigned,unsigned,unsigned);
    unsigned (*native_key_callbacks)(void*);
    unsigned (*native_key_match)(void*);
    void* (*async_ime_open)(void*,uint64_t*);
    int (*async_ime_post)(void*,uint64_t,int,const uint32_t*,size_t,unsigned);
    int (*async_ime_close)(void*);
    int (*ime_route_register)(void*,uint64_t,uint32_t,uint32_t);
    int (*ime_route_post)(uint32_t,uint32_t,int,const uint32_t*,size_t,unsigned);
    int (*ime_route_retire)(uint32_t,uint32_t);
    int (*iterate)(void*);
    int (*finished)(void*);
    int (*failed)(void*);
    int (*loading)(void*);
    const char* (*uri)(void*);
    unsigned (*tls_errors)(void*);
    unsigned (*frames)(void*);
    void (*closeLab)(void*)=0;
    void (*scrollLab)(void*,int)=0;
    void (*setTouchReplyWake)(void (*)(void*),void*)=0;
    void (*setFrameWake)(void (*)(void*),void*)=0;
    void (*setOrderedInlineIPC)(int)=0;
    int (*dispatchReady)()=0;
    int (*viewportTouchAllowed)(void*)=0;
    const char* (*title)(void*);
    int (*sample)(void*,unsigned char*,int*);
    void (*destroy)(void*);
    /* Optional: JavaScript dialogs. Without them WebKit answers with defaults. */
    unsigned (*dialog_peek)(void*,int*,const char**,const char**,int*);
    int (*dialog_respond)(void*,unsigned,int,const char*,int);
    /* Optional: <select> popups. Without them a dropdown does not open. */
    unsigned (*option_peek)(void*,unsigned*);
    int (*option_item)(void*,unsigned,unsigned,const char**,int*);
    int (*option_respond)(void*,unsigned,int);
    /* Optional: selection geometry for handles and the magnifier. */
    int (*selection_geometry)(void*,BB10SelectionGeometry*);
    /* Optional: editing commands on the focused frame (1 copy .. 4 select all).
     * Paste first loads the system clipboard into the engine's own clipboard. */
    int (*edit)(void*,int);
    /* Optional: progress, stop, host-rendered error pages, commit counter. */
    double (*progress)(void*);
    void (*stop)(void*);
    unsigned (*commit_serial)(void*);
    int (*set_error_pages)(void*,int);
    unsigned (*failure_peek)(void*,int*,const char**,const char**,unsigned*);
    int (*show_error_page)(void*,const char*,const char*);
    /* Optional: tabs sharing the one view (saved sessions) and new-window requests. */
    void* (*session_save)(void*,size_t*);
    void (*session_free)(void*);
    int (*session_restore)(void*,const void*,size_t);
    int (*session_reset)(void*);
    unsigned (*new_window_peek)(void*,const char**);
    /* Optional: physical keys read from the web view's Screen window. */
    int (*keyboard_route)(void*,int);
    /* A link with a scheme this engine cannot render was refused. */
    unsigned (*blocked_serial)(void*);
    const char* (*blocked_uri)(void*);
    /* The web page an app link pointed at, recovered by the engine. */
    unsigned (*unwrap_serial)(void*);
    const char* (*unwrap_uri)(void*);
    void (*fcc_snapshot)(void*,int,int,unsigned)=0;
    int (*fcc_result)(void*,unsigned,char*,unsigned)=0;
    void (*fcc_range)(void*,unsigned,int,int)=0;
    void (*fcc_clear)(void*,unsigned)=0;
    void (*fcc_exchange)(void*,unsigned,unsigned,int,const char*,const char*,int,int)=0;
    void (*fcc_exchange_scroll)(void*,unsigned,unsigned,int,const char*,const char*,int,int,double)=0;
    int (*fcc_exchange_result)(void*,unsigned,char*,unsigned)=0;
    void (*fcc_blur_outside)(void*,unsigned,int,int)=0;
    int (*reclaim_ime)(void*)=0;
    double (*magnification)(void*)=0;
    int (*magnify_at)(void*,double,int,int)=0;
    int (*magnification_ready)(void*)=0;
    int (*frame_region)(void*,int,int,int,int,unsigned char*,int,int*,int*)=0;
    int (*pinch_snapshot_request)(void*,unsigned,int,int,int,int,int,int)=0;
    int (*pinch_snapshot_result)(void*,unsigned,const unsigned char**,int*,int*,int*)=0;
    unsigned (*drag_threshold)(void*)=0;
    int (*set_layout_zoom)(void*,int)=0;
    int (*home_snapshot_request)(void*,unsigned)=0;
    void (*release_home_snapshot)(void*,unsigned)=0;
    int (*home_snapshot_result)(void*,unsigned,const unsigned char**,int*,int*,int*)=0;
    void (*prepare_page_word)(void*,int,int,unsigned)=0;
    void (*extend_page_word)(void*,int,int,unsigned)=0;
    void (*expand_page_word)(void*,unsigned,unsigned)=0;
    int (*page_word_status)(void*,unsigned)=0;
    void (*apply_page_word)(void*,unsigned)=0;
    void (*page_word_native)(void*,unsigned)=0;
    int (*page_word_native_result)(void*,unsigned,char*,unsigned)=0;
    void (*move_grip)(void*,unsigned,int,int,int)=0;
    int (*grip_result)(void*,unsigned,char*,unsigned)=0;
    void (*copy_page_word)(void*,unsigned)=0;
    void (*fetch_page_word_text)(void*,unsigned)=0;
    int (*page_word_text_result)(void*,unsigned,const char**)=0;
    Engine():library(0),create(0),load(0),load_html(0),back(0),forward(0),can_back(0),can_forward(0),reload(0),set_desktop(0),has_reloadable_uri(0),resize(0),visible(0),focus(0),touch(0),qnx_key(0),screen_route(0),screen_note_alt(0),screen_alt_held(0),screen_alt_enter_pending(0),screen_note_alt_enter(0),ime_update(0),ime_style_fixture(0),ime_commit(0),imf_cursor_fixture(0),native_key_fixture(0),native_alt_fixture(0),native_modifier_fixture(0),physical_key_fixture(0),native_key_callbacks(0),native_key_match(0),async_ime_open(0),async_ime_post(0),async_ime_close(0),ime_route_register(0),ime_route_post(0),ime_route_retire(0),iterate(0),finished(0),failed(0),loading(0),uri(0),tls_errors(0),frames(0),title(0),sample(0),destroy(0),dialog_peek(0),dialog_respond(0),option_peek(0),option_item(0),option_respond(0),selection_geometry(0),edit(0),progress(0),stop(0),commit_serial(0),set_error_pages(0),failure_peek(0),show_error_page(0),session_save(0),session_free(0),session_restore(0),session_reset(0),new_window_peek(0),keyboard_route(0),blocked_serial(0),blocked_uri(0),unwrap_serial(0),unwrap_uri(0) {}
    bool open(const char* path) {
        library=dlopen(path,RTLD_NOW|RTLD_LOCAL);if(!library){printf("engine load: %s\n",dlerror());return false;}
        create=reinterpret_cast<void*(*)(const char*,const char*,int,int)>(dlsym(library,"bb10_research_browser_probe_new_identified"));
        prepareWindow=reinterpret_cast<int(*)(void*,int,int)>(dlsym(library,"bb10_research_browser_probe_prepare_window"));
        createSession=reinterpret_cast<void*(*)(const char*,const char*,int,int,int)>(dlsym(library,"bb10_research_browser_probe_new_session"));
        load=reinterpret_cast<void(*)(void*,const char*)>(dlsym(library,"bb10_research_browser_probe_load_uri"));
        load_html=reinterpret_cast<void(*)(void*,const char*)>(dlsym(library,"bb10_research_browser_probe_load"));
        back=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_go_back"));
        forward=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_go_forward"));
        can_back=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_can_go_back"));
        can_forward=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_can_go_forward"));
        reload=reinterpret_cast<void(*)(void*)>(dlsym(library,"bb10_research_browser_probe_reload"));
        set_desktop=reinterpret_cast<int(*)(void*,int)>(dlsym(library,"bb10_research_browser_probe_set_desktop_mode"));
        has_reloadable_uri=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_has_reloadable_uri"));
        resize=reinterpret_cast<void(*)(void*,int,int)>(dlsym(library,"bb10_research_browser_probe_resize"));
        visible=reinterpret_cast<int(*)(void*,int)>(dlsym(library,"bb10_research_browser_probe_native_visible"));
        focus=reinterpret_cast<int(*)(void*,int)>(dlsym(library,"bb10_research_browser_probe_focus"));
        touch=reinterpret_cast<int(*)(void*,unsigned,unsigned,double,double)>(dlsym(library,"bb10_research_browser_probe_touch"));
        timedTouch=reinterpret_cast<int(*)(void*,unsigned,unsigned,double,double,unsigned)>(dlsym(library,"bb10_research_browser_probe_timed_touch"));
        viewportTouchAllowed=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_viewport_touch_allowed"));
        memoryWarning=reinterpret_cast<void(*)(int)>(dlsym(library,"bb10_research_handle_memory_warning"));
        reportProcessRoles=reinterpret_cast<void(*)()>(dlsym(library,"bb10_research_report_process_roles"));
        if(!memoryWarning || !reportProcessRoles)return false;
        pollFds=reinterpret_cast<int(*)(void*,int*,int)>(dlsym(library,"bb10_research_browser_probe_poll_fds"));
        drag_threshold=reinterpret_cast<unsigned(*)(void*)>(dlsym(library,"bb10_research_browser_probe_drag_threshold"));
        qnx_key=reinterpret_cast<int(*)(void*,int,unsigned,unsigned,unsigned)>(dlsym(library,"bb10_research_browser_probe_qnx_key"));
        screen_route=reinterpret_cast<int(*)(void*,int)>(dlsym(library,"bb10_research_browser_probe_set_screen_route"));
        screenTouch=reinterpret_cast<decltype(screenTouch)>(dlsym(library,"bb10_research_browser_probe_screen_touch"));
        screen_note_alt=reinterpret_cast<int(*)(void*,int)>(dlsym(library,"bb10_research_browser_probe_note_alt"));
        screen_alt_held=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_alt_held"));
        screen_alt_enter_pending=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_alt_enter_pending"));
        screen_note_alt_enter=reinterpret_cast<void(*)(void*,int,int)>(dlsym(library,"bb10_research_browser_probe_note_alt_enter"));
        ime_update=reinterpret_cast<int(*)(void*,const char*,unsigned)>(dlsym(library,"bb10_research_browser_probe_ime_update"));
        ime_style_fixture=reinterpret_cast<int(*)(void*,unsigned)>(dlsym(library,"bb10_research_browser_probe_style_fixture"));
        ime_commit=reinterpret_cast<int(*)(void*,const char*)>(dlsym(library,"bb10_research_browser_probe_ime_commit"));
        imf_cursor_fixture=reinterpret_cast<int(*)(uint32_t,uint32_t,int)>(dlsym(library,"bb10_research_browser_probe_imf_cursor_fixture"));
        native_key_fixture=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_native_key_fixture"));
        native_alt_fixture=reinterpret_cast<int(*)(void*,int)>(dlsym(library,"bb10_research_browser_probe_native_alt_fixture"));
        native_modifier_fixture=reinterpret_cast<int(*)(void*,int,unsigned,unsigned)>(dlsym(library,"bb10_research_browser_probe_native_modifier_fixture"));
        physical_key_fixture=reinterpret_cast<int(*)(void*,int,unsigned,unsigned,unsigned,unsigned)>(dlsym(library,"bb10_research_browser_probe_physical_key_fixture"));
        native_key_callbacks=reinterpret_cast<unsigned(*)(void*)>(dlsym(library,"bb10_research_browser_probe_native_key_callbacks"));
        native_key_match=reinterpret_cast<unsigned(*)(void*)>(dlsym(library,"bb10_research_browser_probe_native_key_match"));
        async_ime_open=reinterpret_cast<void*(*)(void*,uint64_t*)>(dlsym(library,"bb10_research_browser_probe_async_ime_open"));
        async_ime_post=reinterpret_cast<int(*)(void*,uint64_t,int,const uint32_t*,size_t,unsigned)>(dlsym(library,"bb10_research_browser_probe_async_ime_post"));
        async_ime_close=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_async_ime_close"));
        ime_route_register=reinterpret_cast<int(*)(void*,uint64_t,uint32_t,uint32_t)>(dlsym(library,"bb10_research_browser_probe_ime_route_register"));
        ime_route_post=reinterpret_cast<int(*)(uint32_t,uint32_t,int,const uint32_t*,size_t,unsigned)>(dlsym(library,"bb10_research_browser_probe_ime_route_post"));
        ime_route_retire=reinterpret_cast<int(*)(uint32_t,uint32_t)>(dlsym(library,"bb10_research_browser_probe_ime_route_retire"));
        iterate=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_iterate"));
        finished=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_finished"));
        failed=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_failed"));
        loading=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_loading"));
        setTouchReplyWake=reinterpret_cast<void(*)(void (*)(void*),void*)>(dlsym(library,"bb10_research_set_touch_reply_wake"));
        setFrameWake=reinterpret_cast<void(*)(void (*)(void*),void*)>(dlsym(library,"bb10_research_set_frame_wake"));
        setOrderedInlineIPC=reinterpret_cast<void(*)(int)>(dlsym(library,"bb10_research_set_ordered_inline_ipc"));
        dispatchReady=reinterpret_cast<int(*)()>(dlsym(library,"bb10_research_dispatch_ready"));
        closeLab=reinterpret_cast<void(*)(void*)>(dlsym(library,"bb10_research_browser_probe_close_lab"));
        scrollLab=reinterpret_cast<void(*)(void*,int)>(dlsym(library,"bb10_research_browser_probe_scroll_lab"));
        uri=reinterpret_cast<const char*(*)(void*)>(dlsym(library,"bb10_research_browser_probe_uri"));
        tls_errors=reinterpret_cast<unsigned(*)(void*)>(dlsym(library,"bb10_research_browser_probe_tls_errors"));
        frames=reinterpret_cast<unsigned(*)(void*)>(dlsym(library,"bb10_research_browser_probe_frames"));
        title=reinterpret_cast<const char*(*)(void*)>(dlsym(library,"bb10_research_browser_probe_title"));
        sample=reinterpret_cast<int(*)(void*,unsigned char*,int*)>(dlsym(library,"bb10_research_browser_probe_native_sample"));
        destroy=reinterpret_cast<void(*)(void*)>(dlsym(library,"bb10_research_browser_probe_free"));
        dialog_peek=reinterpret_cast<unsigned(*)(void*,int*,const char**,const char**,int*)>(dlsym(library,"bb10_research_browser_probe_dialog_peek"));
        dialog_respond=reinterpret_cast<int(*)(void*,unsigned,int,const char*,int)>(dlsym(library,"bb10_research_browser_probe_dialog_respond"));
        if(!dialog_peek || !dialog_respond)dialog_peek=0,dialog_respond=0;
        option_peek=reinterpret_cast<unsigned(*)(void*,unsigned*)>(dlsym(library,"bb10_research_browser_probe_option_menu_peek"));
        option_item=reinterpret_cast<int(*)(void*,unsigned,unsigned,const char**,int*)>(dlsym(library,"bb10_research_browser_probe_option_menu_item"));
        option_respond=reinterpret_cast<int(*)(void*,unsigned,int)>(dlsym(library,"bb10_research_browser_probe_option_menu_respond"));
        if(!option_peek || !option_item || !option_respond)option_peek=0,option_item=0,option_respond=0;
        selection_geometry=reinterpret_cast<int(*)(void*,BB10SelectionGeometry*)>(dlsym(library,"bb10_research_browser_probe_selection_geometry"));
        edit=reinterpret_cast<int(*)(void*,int)>(dlsym(library,"bb10_research_browser_probe_edit"));
        progress=reinterpret_cast<double(*)(void*)>(dlsym(library,"bb10_research_browser_probe_progress"));
        stop=reinterpret_cast<void(*)(void*)>(dlsym(library,"bb10_research_browser_probe_stop"));
        commit_serial=reinterpret_cast<unsigned(*)(void*)>(dlsym(library,"bb10_research_browser_probe_commit_serial"));
        set_error_pages=reinterpret_cast<int(*)(void*,int)>(dlsym(library,"bb10_research_browser_probe_set_error_pages"));
        failure_peek=reinterpret_cast<unsigned(*)(void*,int*,const char**,const char**,unsigned*)>(dlsym(library,"bb10_research_browser_probe_failure_peek"));
        show_error_page=reinterpret_cast<int(*)(void*,const char*,const char*)>(dlsym(library,"bb10_research_browser_probe_show_error_page"));
        if(!set_error_pages || !failure_peek || !show_error_page)set_error_pages=0,failure_peek=0,show_error_page=0;
        session_save=reinterpret_cast<void*(*)(void*,size_t*)>(dlsym(library,"bb10_research_browser_probe_session_save"));
        session_free=reinterpret_cast<void(*)(void*)>(dlsym(library,"bb10_research_browser_probe_session_free"));
        session_restore=reinterpret_cast<int(*)(void*,const void*,size_t)>(dlsym(library,"bb10_research_browser_probe_session_restore"));
        session_reset=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_session_reset"));
        new_window_peek=reinterpret_cast<unsigned(*)(void*,const char**)>(dlsym(library,"bb10_research_browser_probe_new_window_peek"));
        keyboard_route=reinterpret_cast<int(*)(void*,int)>(dlsym(library,"bb10_research_browser_probe_set_keyboard_route"));
        blocked_serial=reinterpret_cast<unsigned(*)(void*)>(dlsym(library,"bb10_research_browser_probe_blocked_serial"));
        blocked_uri=reinterpret_cast<const char*(*)(void*)>(dlsym(library,"bb10_research_browser_probe_blocked_uri"));
        unwrap_serial=reinterpret_cast<unsigned(*)(void*)>(dlsym(library,"bb10_research_browser_probe_unwrap_serial"));
        unwrap_uri=reinterpret_cast<const char*(*)(void*)>(dlsym(library,"bb10_research_browser_probe_unwrap_uri"));
        fcc_snapshot=reinterpret_cast<void(*)(void*,int,int,unsigned)>(dlsym(library,"bb10_research_browser_probe_fcc_snapshot"));
        fcc_result=reinterpret_cast<int(*)(void*,unsigned,char*,unsigned)>(dlsym(library,"bb10_research_browser_probe_fcc_result"));
        fcc_range=reinterpret_cast<void(*)(void*,unsigned,int,int)>(dlsym(library,"bb10_research_browser_probe_fcc_range"));
        fcc_clear=reinterpret_cast<void(*)(void*,unsigned)>(dlsym(library,"bb10_research_browser_probe_fcc_clear"));
        fcc_exchange=reinterpret_cast<void(*)(void*,unsigned,unsigned,int,const char*,const char*,int,int)>(dlsym(library,"bb10_research_browser_probe_fcc_exchange"));
        fcc_exchange_scroll=reinterpret_cast<void(*)(void*,unsigned,unsigned,int,const char*,const char*,int,int,double)>(dlsym(library,"bb10_research_browser_probe_fcc_exchange_scroll"));
        fcc_exchange_result=reinterpret_cast<int(*)(void*,unsigned,char*,unsigned)>(dlsym(library,"bb10_research_browser_probe_fcc_exchange_result"));
        fcc_blur_outside=reinterpret_cast<void(*)(void*,unsigned,int,int)>(dlsym(library,"bb10_research_browser_probe_fcc_blur_outside"));
        reclaim_ime=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_reclaim_ime"));
        magnification=reinterpret_cast<double(*)(void*)>(dlsym(library,"bb10_research_browser_probe_magnification"));
        magnify_at=reinterpret_cast<int(*)(void*,double,int,int)>(dlsym(library,"bb10_research_browser_probe_magnify_at"));
        magnification_ready=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_magnification_ready"));
        frame_region=reinterpret_cast<int(*)(void*,int,int,int,int,unsigned char*,int,int*,int*)>(dlsym(library,"bb10_research_browser_probe_frame_region"));
        pinch_snapshot_request=reinterpret_cast<int(*)(void*,unsigned,int,int,int,int,int,int)>(dlsym(library,"bb10_research_browser_probe_pinch_snapshot_request"));
        pinch_snapshot_result=reinterpret_cast<int(*)(void*,unsigned,const unsigned char**,int*,int*,int*)>(dlsym(library,"bb10_research_browser_probe_pinch_snapshot_result"));
        set_layout_zoom=reinterpret_cast<int(*)(void*,int)>(dlsym(library,"bb10_research_browser_probe_set_layout_zoom"));
        home_snapshot_request=reinterpret_cast<int(*)(void*,unsigned)>(dlsym(library,"bb10_research_browser_probe_home_snapshot_request"));
        release_home_snapshot=reinterpret_cast<void(*)(void*,unsigned)>(dlsym(library,"bb10_research_browser_probe_release_home_snapshot"));
        home_snapshot_result=reinterpret_cast<int(*)(void*,unsigned,const unsigned char**,int*,int*,int*)>(dlsym(library,"bb10_research_browser_probe_home_snapshot_result"));
        prepare_page_word=reinterpret_cast<void(*)(void*,int,int,unsigned)>(dlsym(library,"bb10_research_browser_probe_prepare_page_word"));
        extend_page_word=reinterpret_cast<void(*)(void*,int,int,unsigned)>(dlsym(library,"bb10_research_browser_probe_extend_page_word"));
        expand_page_word=reinterpret_cast<void(*)(void*,unsigned,unsigned)>(dlsym(library,"bb10_research_browser_probe_expand_page_word"));
        page_word_status=reinterpret_cast<int(*)(void*,unsigned)>(dlsym(library,"bb10_research_browser_probe_page_word_status"));
        apply_page_word=reinterpret_cast<void(*)(void*,unsigned)>(dlsym(library,"bb10_research_browser_probe_apply_page_word"));
        page_word_native=reinterpret_cast<void(*)(void*,unsigned)>(dlsym(library,"bb10_research_browser_probe_page_word_native"));
        page_word_native_result=reinterpret_cast<int(*)(void*,unsigned,char*,unsigned)>(dlsym(library,"bb10_research_browser_probe_page_word_native_result"));
        move_grip=reinterpret_cast<void(*)(void*,unsigned,int,int,int)>(dlsym(library,"bb10_research_browser_probe_move_grip"));
        grip_result=reinterpret_cast<int(*)(void*,unsigned,char*,unsigned)>(dlsym(library,"bb10_research_browser_probe_grip_result"));
        copy_page_word=reinterpret_cast<void(*)(void*,unsigned)>(dlsym(library,"bb10_research_browser_probe_copy_page_word"));
        fetch_page_word_text=reinterpret_cast<void(*)(void*,unsigned)>(dlsym(library,"bb10_research_browser_probe_fetch_page_word_text"));
        page_word_text_result=reinterpret_cast<int(*)(void*,unsigned,const char**)>(dlsym(library,"bb10_research_browser_probe_page_word_text_result"));
        if(!session_save || !session_free || !session_restore || !session_reset)session_save=0,session_free=0,session_restore=0,session_reset=0;
        return create && load && load_html && back && forward && reload && resize && visible && touch && qnx_key && iterate && finished && tls_errors && frames && title && sample && destroy;
    }
};
/* Deterministic page for the touch-selection diagnostic: fixed padding and
 * line height so a coordinate I choose here is the coordinate the device
 * receives, plus a title feed that reports what WebKit actually selected.
 * Loading it never needs the address bar, so the test can run unattended. */
static const char dialogFixture[]=
    "<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>DIALOG READY</title>"
    "<style>body{margin:12px;font:18px sans-serif}button,select{display:block;width:100%;min-height:56px;margin:6px 0;font-size:18px}a{display:block;margin:12px 0;font-size:18px}pre{white-space:pre-wrap}</style></head><body>"
    "<p>JavaScript 对话框与下拉菜单诊断页。耗时明显大于 0 毫秒表示页面在等待你的回答。</p>"
    "<select id='s1'><option>请选择水果</option><optgroup label='常见'><option>苹果</option><option>香蕉</option></optgroup><optgroup label='其他'><option disabled>榴莲（不可选）</option><option>Kiwi 奇异果</option></optgroup></select>"
    "<select id='s2'></select>"
    "<p id='ct'>剪贴板测试：中文 English 123 \u2713</p><button id='cp'>复制上面这段文字到系统剪贴板</button><textarea id='ta' rows='3' style='box-sizing:border-box;width:100%;height:120px;font-size:18px' placeholder='稍后用于测试粘贴'>输入框 selection test 文字</textarea>"
    "<button id='sw'>选中上面段落中的 English</button><button id='st'>选中输入框中的 selection</button>"
    "<button id='a'>alert</button><button id='c'>confirm</button><button id='p'>prompt（默认文字：默认）</button>"
    "<button id='m'>连续 5 次 alert（本页第 4 个对话框起出现“阻止其他对话框？”，前面的测试也计入；重新打开本页可清零）</button>"
    "<button id='u'>开启离开确认</button><a href='https://example.com/'>离开到 example.com（先开启离开确认）</a><pre id='log'></pre><div style='height:900px'>（留白，便于滚动后再测试选区标记）</div>"
    "<script>function log(s){var e=document.getElementById('log');e.textContent=s+'\\n'+e.textContent;document.title='DIALOG '+s}"
    "a.onclick=function(){var t=Date.now();alert('alert 测试：中文 ABC \\ud83d\\ude00');log('alert done '+(Date.now()-t)+'ms')};"
    "c.onclick=function(){var t=Date.now(),r=confirm('confirm 测试：确定还是取消？');log('confirm='+r+' '+(Date.now()-t)+'ms')};"
    "p.onclick=function(){var t=Date.now(),r=prompt('prompt 测试：请输入文字','默认');log('prompt='+(r===null?'null':JSON.stringify(r))+' '+(Date.now()-t)+'ms')};"
    "m.onclick=function(){var w=[];for(var i=0;i<5;i++){var t=Date.now();alert('第 '+(i+1)+' 次');w.push(Date.now()-t)}log('burst ms='+w.join(','))};"
    "var s2=document.getElementById('s2');for(var i=1;i<=200;i++){var o=document.createElement('option');o.textContent='长列表第 '+i+' 项';s2.appendChild(o)}s2.selectedIndex=99;"
    "var t0=Date.now();['s1','s2'].forEach(function(id){var e=document.getElementById(id);['touchstart','touchend','mousedown','mouseup','click','focus','blur','change'].forEach(function(n){e.addEventListener(n,function(){log(id+' '+n+' @'+(Date.now()-t0)+'ms'+(n==='change'?' value='+e.value:''))})})});"
    "window.addEventListener('blur',function(){log('window blur @'+(Date.now()-t0)+'ms')});window.addEventListener('focus',function(){log('window focus @'+(Date.now()-t0)+'ms')});"
    "cp.onclick=function(){var r=document.createRange();r.selectNodeContents(document.getElementById('ct'));var s=getSelection();s.removeAllRanges();s.addRange(r);var ok=document.execCommand('copy');s.removeAllRanges();log('copy execCommand='+ok)};"
    "document.addEventListener('selectionchange',function(){var s=getSelection();log('selectionchange type='+s.type+' text='+JSON.stringify(String(s).slice(0,20)))});"
    "sw.onclick=function(){var t=document.getElementById('ct').firstChild,i=t.data.indexOf('English'),r=document.createRange();r.setStart(t,i);r.setEnd(t,i+7);var s=getSelection();s.removeAllRanges();s.addRange(r);log('selected English')};"
    "st.onclick=function(){ta.focus();var i=ta.value.indexOf('selection');ta.setSelectionRange(i,i+9);log('selected in textarea')};"
    "u.onclick=function(){window.onbeforeunload=function(e){e.preventDefault();e.returnValue='';return ''};log('beforeunload on')};"
    "</script></body></html>";
struct AsyncIMEWorker {Engine* engine;uint32_t pid,component;int ok;};
static void* sendAsyncIME(void* data){
    AsyncIMEWorker* w=(AsyncIMEWorker*)data;uint32_t preedit[]={'A',0x1f600},commit[]={0x4e2d};
    w->ok=w->engine->ime_route_post(w->pid,w->component,0,preedit,2,3) && w->engine->ime_route_post(w->pid,w->component,1,commit,1,0);
    preedit[0]='x';commit[0]='x';return NULL;
}

/* Input ownership: one authority decides who receives input, instead of every
 * callback restoring "web focus" on its own.
 *
 * Three focus domains stay separate on purpose:
 *   Cascades focus   - which control owns input (address bar, web view...)
 *   Screen keyboard  - which window the system delivers physical keys to
 *   DOM focus        - which element inside the page is focused
 * "The web control is focused" does not mean an element in the page is.
 * Owning the page means: forward keys to the page's own Screen window, deliver
 * page touches to WebKit, hold WPE focus. Owning anything else means: do not
 * deliver, and release anything still held. */
enum InputOwner { OwnerBackground=0,OwnerWeb=1,OwnerAddress=2,OwnerNativeDialog=3,OwnerPanel=4,OwnerNativeEditor=5 };
static const char* inputOwnerName(InputOwner owner){
    switch(owner){
    case OwnerWeb:return "web";
    case OwnerAddress:return "address";
    case OwnerNativeDialog:return "native-dialog";
    case OwnerPanel:return "panel";
    case OwnerNativeEditor:return "native-editor";
    default:return "background";
    }
}

class ResearchHost : public QObject {
    Q_OBJECT
public:
    ResearchHost(Engine* engine,ForeignWindowControl* control,TextField* address,Button* mode,bool selftest,bool httpsTest,bool tapTest,bool focusProbe,bool asyncTest,bool modeTest,int perfTest,bool idleTest,QObject* parent)
        :QObject(parent),m_engine(engine),m_control(control),m_address(address),m_mode(mode),m_shell(0),m_keyStatus(0),m_recordButton(0),m_nativeTest(0),m_recording(false),m_recordOverflow(false),m_recordLastTime(0),m_browser(0),m_asyncQueue(0),m_selftest(selftest),m_httpsTest(httpsTest),m_tapTest(tapTest),m_focusProbe(focusProbe),m_asyncTest(asyncTest),m_modeTest(modeTest),m_perfTest(perfTest),m_idleTest(idleTest),m_routeActive(false),m_desktop(false),m_attached(false),m_failed(false),m_contact(false),m_focusObserved(false),m_submitObserved(false),m_foregroundPerfStarted(false),m_nativeInputObserved(false),m_altExperimentDown(false),m_altCallbackCount(0),m_sequence(0),m_testPhase(0),m_testFrames(0),m_mobileWidth(0),m_tapStart(0),m_cpuStart(0),m_owner(OwnerBackground),m_ownerReason("startup"),m_contactStart(0),m_gestureAborts(0),m_touchLastX(0),m_touchLastY(0) {
        m_memoryInfo=new bb::MemoryInfo(this);
        connect(m_memoryInfo,SIGNAL(lowMemory(bb::LowMemoryWarningLevel::Type)),
                this,SLOT(systemMemoryWarning(bb::LowMemoryWarningLevel::Type)));
        if((m_closeLab=QFile::exists("data/bb10-browser/close-lab.enabled"))){
            if(QFile::exists("data/bb10-browser/close-lab-private.enabled"))
                qputenv("BB10_RESEARCH_EPHEMERAL","1");
            QTimer* timer=new QTimer(this);
            connect(timer,SIGNAL(timeout()),this,SLOT(closeLabTick()));
            timer->start(350);
        }
        if(QFile::exists("data/bb10-browser/scroll-lab.enabled")){
            m_scrollLabTimer = new QTimer(this);
            connect(m_scrollLabTimer,SIGNAL(timeout()),this,SLOT(scrollLabTick()));
            m_scrollLabTimer->start(400);
        }
        if(QFile::exists("data/bb10-browser/memory-fixture.enabled")){
            qputenv("BB10_RESEARCH_MEMORY_TRACE","1");
            QTimer* fixtureTimer=new QTimer(this);
            connect(fixtureTimer,SIGNAL(timeout()),this,SLOT(memoryFixtureTick()));
            fixtureTimer->start(1000);
        }
        if (qgetenv("BB10_RESEARCH_SCROLL_TRACE") == "1")
            m_screenTouchTrace.reset(new ScreenTouchTrace);
        m_dialogs=new BB10ScriptDialogPresenter(this);
        if(!connect(m_dialogs,SIGNAL(answered(unsigned,bool,QString,bool)),this,SLOT(scriptDialogAnswered(unsigned,bool,QString,bool))) || !connect(m_dialogs,SIGNAL(activeChanged(bool)),this,SLOT(scriptDialogActive(bool))))
            puts("FAIL script dialog signal connections");
        m_options=new BB10OptionMenuPresenter(this);
        if(!connect(m_options,SIGNAL(chosen(unsigned,int)),this,SLOT(optionMenuChosen(unsigned,int))) || !connect(m_options,SIGNAL(activeChanged(bool)),this,SLOT(optionMenuActive(bool))))
            puts("FAIL option menu signal connections");
        m_timer=new QTimer(this);connect(m_timer,SIGNAL(timeout()),this,SLOT(pump()));m_timer->start(qgetenv("BB10_RESEARCH_FAST_PUMP")=="1"?5:10);
        if(m_focusProbe && qgetenv("BB10_RESEARCH_IME_EXIT_RECOVERY")=="1" && qgetenv("BB10_RESEARCH_IME_PROCESS_EXIT_FAULT")=="1" && qgetenv("BB10_RESEARCH_KEY_SELFTEST")=="1" && m_engine->failed && m_engine->finished && m_engine->load_html){
            m_exitRecoveryPhase=0;
            if(qgetenv("BB10_RESEARCH_IME_EXIT_RECOVERY_AUTODRIVER")=="1" && qgetenv("BB10_RESEARCH_IME_IDENTITY_TRACE")=="1" && m_engine->physical_key_fixture)m_exitDriverPhase=0;
        }
        if(m_focusProbe && qgetenv("BB10_RESEARCH_SNAPSHOT_EDITOR_PROBE")=="1"){
            QObject* app=QCoreApplication::instance();
            bool connected=app && connect(app,SIGNAL(thumbnail()),this,SLOT(suspendWebFocus())) && connect(app,SIGNAL(invisible()),this,SLOT(suspendWebFocus())) && connect(app,SIGNAL(asleep()),this,SLOT(suspendWebFocus())) && connect(app,SIGNAL(fullscreen()),this,SLOT(resumeWebFocus())) && connect(app,SIGNAL(awake()),this,SLOT(resumeWebFocus()));
            printf("TRACE web lifecycle signals connected=%d focus_api=%d\n",connected,!!m_engine->focus);
        }
        if((m_perfTest || m_asyncTest) && qgetenv("BB10_RESEARCH_FOREGROUND_TEST")=="1"){
            QObject* app=QCoreApplication::instance();
            bool connected=app && connect(app,SIGNAL(thumbnail()),this,SLOT(foregroundLost())) && connect(app,SIGNAL(invisible()),this,SLOT(foregroundLost())) && connect(app,SIGNAL(asleep()),this,SLOT(foregroundLost()));
            if(!connected){m_failed=true;puts("FAIL foreground lifecycle signal connections");QCoreApplication::exit(13);}
        }
        if(m_selftest)QTimer::singleShot(qgetenv("BB10_RESEARCH_FOREGROUND_TEST")=="1"?240000:(m_httpsTest || m_asyncTest)?90000:45000,this,SLOT(timeout()));
    }
    /* "%s" is replaced by the encoded query; empty disables search. */
    void setSearchTemplate(const QByteArray& urlTemplate){m_searchTemplate=urlTemplate;}
    void setLibrary(BB10LibraryController* library){m_library=library;}
    void configureDownloads(BB10BrowserShell* shell){
        typedef BB10BrowserDownloads::SetObserver SetObserver;
        SetObserver observe=reinterpret_cast<SetObserver>(dlsym(m_engine->library,"bb10_browser_set_download_observer"));
        if(!observe)return;
        m_downloads=new BB10BrowserDownloads(observe,this);
        connect(shell,SIGNAL(downloadsRequested()),m_downloads,SLOT(showDownloads()));
        connect(shell,SIGNAL(incognitoChanged(bool)),m_downloads,SLOT(setIncognito(bool)));
        connect(m_downloads,SIGNAL(activeChanged(bool)),this,SLOT(scriptDialogActive(bool)));
    }
    void configureKeySelfTest(TextField* nativeField,Label* status,Button* recordButton){m_nativeTest=nativeField;m_keyStatus=status;m_recordButton=recordButton;}
    /* Capabilities that do not depend on a loaded page. */
    unsigned baseShellCapabilities() const {
        unsigned caps=BB10BrowserShell::Navigate|BB10BrowserShell::Home;
        if(m_downloads)caps|=BB10BrowserShell::Downloads;
        if(!m_searchTemplate.isEmpty())caps|=BB10BrowserShell::Search;
        if(m_library && m_library->isReady())caps|=BB10BrowserShell::Bookmarks|BB10BrowserShell::History|BB10BrowserShell::SelectItems;
        if(m_tabs && m_engine->session_save)caps|=BB10BrowserShell::NewTab;
        if(m_tabs && m_engine->session_save && m_engine->createSession && m_engine->prepareWindow)caps|=BB10BrowserShell::PrivateBrowse;
        return caps;
    }
    void applyInitialShellState(){if(m_shell){m_shell->setCapabilities(baseShellCapabilities());pushTabsToShell();}}
    void configureBrowserShell(BB10BrowserShell* shell){
        // Child web processes inherit this before the first view is created.
        // The comparison harness controls each path independently.
        if(qgetenv("BB10_RESEARCH_FRAME_TIMELINE").isEmpty() && qgetenv("BB10_RESEARCH_PIPELINED_TOUCH").isEmpty()
            && m_engine->setFrameWake && m_engine->dispatchReady && m_engine->setOrderedInlineIPC
            && qputenv("BB10_SCROLL_PACING","1")){
            m_frameWakeEnabled=true;
            m_engine->setOrderedInlineIPC(1);
        }
        m_shell=shell;m_dialogFixture=m_dialogFixturePending=qgetenv("BB10_RESEARCH_DIALOG_FIXTURE")=="1";if(qgetenv("BB10_RESEARCH_SHELL_HISTORY_TEST")=="1"){m_shellHistoryPhase=0;m_shellHistoryDeadline=monotonicMilliseconds()+120000;}
        /* Proves the input-method switches set by the bootstrap reached the
         * app. Their absence is the first thing to check when text input
         * behaves like the pre-IMF builds. */
        printf("INPUT_IME host system=%d keys=imf_physical=%d panel=%d\n",qgetenv("BB10_RESEARCH_SYSTEM_IME")=="1",qgetenv("BB10_RESEARCH_IMF_PHYSICAL_KEYS")=="1",qgetenv("BB10_RESEARCH_IME_PANEL_PROBE")=="1");
    }
    // The Q10 ROM's Cascades theme stores its selection knob as an encoded
    // PNG. ImageView cannot resolve the theme's internal tfs:// URLs. Read
    // the known resource once, without a fixed file offset or a second editor.
    Image stockPageGrip()
    {
        QFile theme(QLatin1String("/usr/lib/libbbcascades.so.1"));
        if(!theme.open(QIODevice::ReadOnly) || theme.size()<=0 || theme.size()>64*1024*1024)return Image();
        uchar* mapped=theme.map(0,theme.size());
        if(!mapped)return Image();
        const QByteArray bytes=QByteArray::fromRawData(reinterpret_cast<const char*>(mapped),int(theme.size()));
        const QByteArray header=QByteArray::fromHex("89504e470d0a1a0a0000000d494844520000002300000024");
        const QByteArray expected=QByteArray::fromHex("977383bc93aa15dcbf61276315a733dfe4908a27");
        // core_textselection_enabled.png, bucket 10, used by both the SDK and Q10.
        const int size=4570;
        for(int at=bytes.indexOf(header);at>=0;at=bytes.indexOf(header,at+1)){
            if(at>bytes.size()-size)continue;
            const QByteArray png(bytes.constData()+at,size);
            if(QCryptographicHash::hash(png,QCryptographicHash::Sha1)==expected)return Image(png);
        }
        return Image();
    }

    void configurePageWordNative()
    {
        if(!m_engine->prepare_page_word || !m_engine->extend_page_word || !m_engine->page_word_status ||
            !m_engine->apply_page_word || !m_engine->page_word_native || !m_engine->page_word_native_result ||
            !m_engine->move_grip || !m_engine->grip_result || !m_engine->commit_serial)return;
        Container* body=m_shell->pageBody();
        if(!body)return;

        connect(body,SIGNAL(touchCapture(bb::cascades::TouchEvent*)),this,SLOT(capturePageGrip(bb::cascades::TouchEvent*)));
        for(int i=0;i<2;++i){
            ImageView* marker=ImageView::create();
            marker->setHorizontalAlignment(HorizontalAlignment::Left);
            marker->setVerticalAlignment(VerticalAlignment::Top);
            marker->setTouchPropagationMode(TouchPropagationMode::None);
            marker->setPreferredSize(21,22);
            marker->setVisible(false);
            Container* stem=Container::create();
            stem->setHorizontalAlignment(HorizontalAlignment::Left);
            stem->setVerticalAlignment(VerticalAlignment::Top);
            stem->setTouchPropagationMode(TouchPropagationMode::None);
            stem->setBackground(Color::fromARGB(0xff0092cc));
            stem->setVisible(false);
            body->add(stem);
            m_pageGripStem[i]=stem;
            body->add(marker);
            m_pageGripMarker[i]=marker;
            Container* hit=Container::create();
            hit->setHorizontalAlignment(HorizontalAlignment::Left);
            hit->setVerticalAlignment(VerticalAlignment::Top);
            hit->setBackground(Color::fromARGB(0x01000000));
            hit->setVisible(false);
            hit->addTouchBehavior(TouchBehavior::create().addTouchReaction(TouchType::Down,PropagationPhase::AtTarget,TouchResponse::StartTracking));
            connect(hit,SIGNAL(touch(bb::cascades::TouchEvent*)),this,SLOT(capturePageGrip(bb::cascades::TouchEvent*)));
            body->add(hit);
            m_pageGripHit[i]=hit;
        }
    }
    ~ResearchHost(){endTouchGesture("destroy");bb10_tab_list_free(m_normalTabs);bb10_tab_list_free(m_tabs);m_tabs=0;if(m_routeActive)m_engine->ime_route_retire((uint32_t)getpid(),0xfffffffeu);if(m_asyncQueue && !m_engine->async_ime_close(m_asyncQueue))puts("FAIL closing experimental IME queue");if(m_browser){m_engine->visible(m_browser,0);m_engine->destroy(m_browser);}}
    /* ---- input ownership ------------------------------------------------
     * Live UI state, not the ownership enum: a stale owner must never leave
     * the page untappable, which is indistinguishable from "the page ignores
     * taps" and is exactly the failure this layer has to rule out. */
    bool webInteractionAllowed(){
        /* The unattended selection probe injects its own touches inside the
         * process, so it does not need a real foreground window: the Screen
         * focus rules that protect injected system input do not apply. Every
         * ordinary touch still goes through the foreground check below. */
        if(!m_browser || m_failed || !applicationIsForeground())return false;
        if(m_shell && (m_shell->homeVisible() || m_shell->menuOpen() || m_shell->libraryVisible()))return false;
        if(m_dialogs->active() || m_options->active() || (m_downloads && m_downloads->active()))return false;
        return true;
    }
    /* Route keys/touches/focus for the current owner. Forwarded input types
     * and the Screen keyboard route are always set together, so the system's
     * keyboard target and the engine's reader cannot drift apart. */
    static long long screenTouchTime(long long timestamp,long long now)
    {
        if(timestamp<=0)return -1;
        timespec wall;
        if(clock_gettime(CLOCK_REALTIME,&wall))return -1;
        const long long wallMilliseconds=wall.tv_sec*1000LL+wall.tv_nsec/1000000;
        const long long units[]={1,1000,1000000};
        for(unsigned i=0;i<sizeof(units)/sizeof(units[0]);++i){
            const long long milliseconds=timestamp/units[i];
            const long long age=wallMilliseconds-milliseconds;
            if(age>=-20 && age<=5000)return qMin(now,now-age);
            if(milliseconds>=now-5000 && milliseconds<=now+20)return qMin(milliseconds,now);
        }
        return -1;
    }
    static void consumeScreenTouch(void* data,unsigned phase,unsigned id,int x,int y,long long timestamp)
    {
        BB10LoopScope profile("host_screen_touch");
        ResearchHost* host=static_cast<ResearchHost*>(data);
        if(host->m_scrollLabStart>=0)host->stopScrollLab();
        if(host->m_closeLab && phase!=1 && x>500 && y<150)
            fprintf(stderr,"CLOSE_HOST phase=%u x=%d y=%d accept=%d\n",phase,x,y,host->webInteractionAllowed());
        if(!host->webInteractionAllowed())return;
        const long long now=monotonicMilliseconds();
        const long long sample=screenTouchTime(timestamp,now);
        if(sample>=0 && sample<host->m_nativeTouchSince)return;
        if(qgetenv("BB10_RESEARCH_SCROLL_TRACE")=="1"){
            char line[196];
            int n=snprintf(line,sizeof(line),"SCROLL_TRACE stage=screen_native us=%lld raw=%lld sample_ms=%lld phase=%u id=%u x=%d y=%d\n",
                now*1000,timestamp,sample,phase,id,x,y);
            if(n>0 && n<(int)sizeof(line))(void)write(STDOUT_FILENO,line,n);
        }
        host->dispatchScreenTouch(phase,id,QPointF(x,y),sample);
    }
    void dispatchScreenTouch(unsigned phase,unsigned id,const QPointF& position,long long sample)
    {
        const TouchType::Type types[]={TouchType::Down,TouchType::Move,TouchType::Up};
        if(phase>=sizeof(types)/sizeof(types[0]))return;
        QScopedValueRollback<bool> delivery(m_deliveringNativeTouch);
        m_deliveringNativeTouch=true;
        if(phase==0){
            if(m_nativeContacts.contains(id))return;
            if(m_nativeContacts.isEmpty()){
                if(m_contact)endTouchGesture("screen-route-down");
                m_nativePrimary=id;
            }
            m_nativeContacts.insert(id,position);
            if(m_nativeContacts.size()==2 && !m_nativeMultiTouch && m_nativeContacts.contains(m_nativePrimary)){
                const QPointF primary=m_nativeContacts.value(m_nativePrimary);
                m_nativePinchStart=std::hypot(position.x()-primary.x(),position.y()-primary.y());
                m_nativePinchCenter=(position+primary)/2;
            }else if(m_nativeContacts.size()>2){
                m_nativePinchBlocked=true;
                m_nativeMultiTouch=true;
                endTouchGesture("screen-extra-contact",true);
            }
        }else{
            if(!m_nativeContacts.contains(id))return;
            m_nativeContacts[id]=position;
        }
        m_contactLastActivity=monotonicMilliseconds();
        // A second down alone does not prove a pinch. Keep the original
        // contact until the span changes enough to claim the gesture.
        if(phase==1 && !m_nativeMultiTouch && m_nativeContacts.size()==2 && m_nativePinchStart>=0){
            auto it=m_nativeContacts.constBegin();
            const QPointF first=it.value(), second=(++it).value();
            const double distance=std::hypot(first.x()-second.x(),first.y()-second.y());
            if(distance>=24 && qAbs(distance-m_nativePinchStart)>=m_touchSlop &&
                (!m_engine->viewportTouchAllowed || m_engine->viewportTouchAllowed(m_browser))){
                endTouchGesture("screen-pinch",true);
                m_nativeMultiTouch=true;
                beginPinch(qMax(24.0,m_nativePinchStart),m_nativePinchCenter);
            }
        }
        if(m_nativeMultiTouch){
            if(phase==2){
                if(m_pinchActive)finishPinch();
                m_nativeContacts.remove(id);
                if(m_nativeContacts.isEmpty())resetScreenTouch();
                return;
            }
            if(m_nativeContacts.size()!=2 || m_nativePinchBlocked)return;
            auto contact=m_nativeContacts.constBegin();
            const QPointF first=contact.value();
            const QPointF second=(++contact).value();
            const double distance=std::hypot(first.x()-second.x(),first.y()-second.y());
            if(m_pinchActive)updatePinch(distance);
            else beginPinch(distance,(first+second)/2);
            return;
        }
        if(id==m_nativePrimary){
            QScopedValueRollback<long long> sampleTime(m_nativeTouchTime);
            m_nativeTouchTime=sample;
            TouchEvent event(types[phase],position.x(),position.y(),position.x(),position.y(),
                             position.x(),position.y(),m_control);
            touched(&event);
        }
        if(phase==2){
            m_nativeContacts.remove(id);
            m_nativePinchStart=-1;
            if(m_nativeContacts.isEmpty())resetScreenTouch();
        }
    }
    void resetScreenTouch()
    {
        m_nativeContacts.clear();
        m_nativePinchStart=-1;
        m_nativeMultiTouch=false;
        m_nativePinchBlocked=false;
    }
    int webInputTypes() const {
        return InputType::Keyboard | (m_nativeTouchEnabled ? InputType::Touch : InputType::None);
    }
    void applyInputRouting(){
        if(!m_browser)return;
        bool web=m_owner==OwnerWeb && !sessionWindowPending();
        if(m_engine->keyboard_route)m_engine->keyboard_route(m_browser,web?1:0);
        m_control->setForwardedInputTypes(web?webInputTypes():InputType::None);
        if(m_engine->focus){
            if(web)m_engine->focus(m_browser,applicationIsForeground()?1:0);
            /* Background stops editing entirely. The address bar and native
             * panels keep the page's DOM selection: blurring it would drop the
             * caret and selection the user is about to return to. */
            else if(m_owner==OwnerBackground)m_engine->focus(m_browser,0);
        }
    }
    void setInputOwner(InputOwner next,const char* reason){
        InputOwner previous=m_owner;
        if(!m_browser){m_owner=next;m_ownerReason=reason;return;}
        if(previous==next){
            /* Re-assert the routing after a page rebuild, but never re-request
             * focus here: a focus move during a touch is one of the suspected
             * causes of Cascades cancelling taps. */
            if(next==OwnerWeb && m_control->forwardedInputTypes()!=webInputTypes()){applyInputRouting();printf("INPUT_OWNER reassert to=web reason=%s forwarded=%d\n",reason,(int)m_control->forwardedInputTypes());}
            return;
        }
        if(previous==OwnerWeb){
            endTouchGesture("owner-change");
            releaseHeldKeys("owner-change");
            m_altExperimentDown=false;
        }
        m_owner=next;m_ownerReason=reason;
        if(next==OwnerWeb)m_nativeTouchSince=monotonicMilliseconds();
        applyInputRouting();
        printf("INPUT_OWNER from=%s to=%s reason=%s view_focused=%d address_focused=%d forwarded=%d\n",
               inputOwnerName(previous),inputOwnerName(next),reason,m_control->isFocused(),
               m_address?m_address->isFocused():-1,(int)m_control->forwardedInputTypes());
    }
    /* A gesture in flight belongs to whatever is losing input. It is ended
     * with a cancel, never with a synthesised up. */
    void endTouchGesture(const char* reason,bool preserveScreenContacts=false){
        registerIPCWakes(false);
        if(!preserveScreenContacts)resetScreenTouch();
        pinchCancelled();
        if(!m_contact)return;
        m_contact=false;
        m_pageFocusAfterTouch=false;
        if(m_pageWordTracking){
            m_pageWordTracking=false;
            m_pageWordPending=0;
            return;
        }
        ++m_gestureAborts;
        printf("TOUCH_HOST abort reason=%s seq=%u x=%.0f y=%.0f\n",reason,m_sequence,m_touchLastX,m_touchLastY);
        if(m_browser && m_engine->touch)m_engine->touch(m_browser,3,m_sequence,m_touchLastX,m_touchLastY);
    }
    /* Keys still held when the page stops owning input must not come back as
     * stuck modifiers (Alt held while a dialog opened, for example). */
    void releaseHeldKeys(const char* reason){
        if(m_downKeys.isEmpty())return;
        int delivered=0;
        for(QSet<unsigned>::const_iterator it=m_downKeys.constBegin();it!=m_downKeys.constEnd();++it)
            if(m_engine->qnx_key && m_engine->qnx_key(m_browser,0,*it,*it,0))++delivered;
        printf("KEY_HOST released_held count=%d delivered=%d reason=%s\n",m_downKeys.size(),delivered,reason);
        m_downKeys.clear();
    }
public slots:
    void systemMemoryWarning(bb::LowMemoryWarningLevel::Type level)
    {
        if(level<bb::LowMemoryWarningLevel::Clear || level>bb::LowMemoryWarningLevel::HighPriority)return;
        printf("BB10_MEMORY navigator level=%d\n",int(level));fflush(stdout);
        m_engine->memoryWarning(int(level));
    }
    static void postTouchReplyWake(void* context)
    {
        ResearchHost* host=static_cast<ResearchHost*>(context);
        if(host->m_touchReplyWakePosted.testAndSetOrdered(0,1))
            QCoreApplication::postEvent(host,new QEvent(host->m_touchReplyWakeType),Qt::HighEventPriority);
    }
    bool event(QEvent* event)
    {
        if(event->type()!=m_touchReplyWakeType)return QObject::event(event);
        m_touchReplyWakePosted.fetchAndStoreOrdered(0);
        if((!m_touchReplyWakeRegistered && !m_frameWakeRegistered) || m_inEnginePump || !webInteractionAllowed())return true;
        QScopedValueRollback<bool> restore(m_inEnginePump);
        m_inEnginePump=true;
        const long long deadline=monotonicMilliseconds()+2;
        for(int i=0;i<4 && monotonicMilliseconds()<deadline;++i){
            if(!m_engine->dispatchReady())break;
        }
        return true;
    }
    void registerIPCWakes(bool active)
    {
        const bool frame=active && m_touchMoved && m_frameWakeEnabled && m_engine->setFrameWake && m_engine->dispatchReady;
        if(frame!=m_frameWakeRegistered){
            m_engine->setFrameWake(frame?postTouchReplyWake:0,frame?this:0);
            m_frameWakeRegistered=frame;
        }
        active=active && m_touchReplyWakeEnabled && m_engine->setTouchReplyWake && m_engine->dispatchReady;
        if(active==m_touchReplyWakeRegistered)return;
        m_engine->setTouchReplyWake(active?postTouchReplyWake:0,active?this:0);
        m_touchReplyWakeRegistered=active;
        // A Down or its reply may already be pending when Qt crosses into
        // a web contact. Dispatch it through the same bounded wake path.
        if(active)postTouchReplyWake(this);
    }
    void stopScrollLab()
    {
        if(m_scrollLabStart<0)return;
        endTouchGesture("scroll-lab-interrupted",true);
        resetScreenTouch();
        m_scrollLabStart=-1;
        m_scrollLabTimer->start(400);
        puts("SCROLL_LAB interrupted");
    }
    void closeLabTick()
    {
        if(!applicationIsForeground() || !m_engine->closeLab)return;
        if(QFile::remove("data/bb10-browser/menu-lab-open.once")){
            navigateText(QString::fromLatin1("https://cn.bing.com/search?q=BlackBerry+Q10"));
            return;
        }
        if(QFile::remove("data/bb10-browser/close-lab-open.once")){
            navigateText(QString::fromLatin1("https://cn.bing.com/"));
            return;
        }
        if(!m_browser)return;
        // Exercise the same Cascades slots as the menu in an opt-in lab session.
        if(m_shell && !m_shell->homeVisible() && qgetenv("BB10_RESEARCH_EPHEMERAL")=="1"){
            if(QFile::remove("data/bb10-browser/zoom-in-test.once"))
                QMetaObject::invokeMethod(m_shell,"increasePageZoom",Qt::DirectConnection);
            if(QFile::remove("data/bb10-browser/zoom-reset-test.once"))
                QMetaObject::invokeMethod(m_shell,"resetPageZoom",Qt::DirectConnection);
        }
        if(QFile::remove("data/bb10-browser/close-lab-targets.once")){
            QFile html("data/bb10-browser/tap-targets-fixture.html");
            if(html.open(QIODevice::ReadOnly) && html.size()<16384)
                m_engine->load_html(m_browser,html.readAll().constData());
            m_targetFixtureIndex=0;
            return;
        }
        const QString fixtureTitle=QString::fromUtf8(m_engine->title(m_browser));
        if(m_targetFixtureIndex>=0 && fixtureTitle.startsWith("TAP_FIXTURE|") && webInteractionAllowed()
            && QByteArray(m_engine->uri(m_browser))=="about:blank"){
            static const QPointF points[]={QPointF(90,105),QPointF(155,105),QPointF(201,105),
                QPointF(217,105),QPointF(231,105),QPointF(292,105),QPointF(380,105),
                QPointF(455,105),QPointF(530,105),QPointF(607,105)};
            if(m_contact || !m_nativeContacts.isEmpty())return;
            fprintf(stderr,"TAP_FIXTURE step=%d result=%s\n",m_targetFixtureIndex,qPrintable(fixtureTitle.left(200)));
            if(m_targetFixtureIndex==int(sizeof(points)/sizeof(points[0]))){m_targetFixtureIndex=-1;return;}
            dispatchScreenTouch(0,47,points[m_targetFixtureIndex++],monotonicMilliseconds());
            QTimer::singleShot(60,this,SLOT(closeLabRelease()));
            return;
        }
        const QUrl url(QString::fromUtf8(m_engine->uri(m_browser)));
        const bool touchActionFixture=url.scheme()=="http" && url.host()=="169.254.0.2"
            && url.port()==18743 && url.path()=="/" && fixtureTitle=="BB10 touch-action fixture";
        const bool bingFixture=url.scheme()=="https" && url.host()=="cn.bing.com" && (url.path()=="/" || url.path()=="/search");
        if((!touchActionFixture && !bingFixture) || !webInteractionAllowed())return;
        if(bingFixture && QFile::remove("data/bb10-browser/close-lab-inspect.once"))m_engine->closeLab(m_browser);
        if(m_contact || !m_nativeContacts.isEmpty())return;
        if(QFile::remove("data/bb10-browser/menu-lab-pinch.once")){
            m_labPinchStep=0;
            closeLabPinchStep();
            return;
        }
        if(touchActionFixture)return;
        if(url.path()=="/search" && QFile::remove("data/bb10-browser/menu-lab-zoom.once"))
            m_engine->magnify_at(m_browser,4.0,719,0);
        QFile request("data/bb10-browser/menu-lab-point.once");
        if(request.open(QIODevice::ReadOnly)){
            const QList<QByteArray> axes=request.read(32).trimmed().split(' ');
            request.close();
            request.remove();
            if(axes.size()!=2)return;
            bool okX=false,okY=false;
            const QPointF pos(axes[0].toInt(&okX),axes[1].toInt(&okY));
            if(!okX || !okY || !QRectF(QPointF(0,0),m_frame.size()).contains(pos))return;
            dispatchScreenTouch(0,47,pos,monotonicMilliseconds());
            QTimer::singleShot(60,this,SLOT(closeLabRelease()));
            return;
        }
        if(url.path()=="/search")return;
        const bool near=QFile::remove("data/bb10-browser/close-lab-near.once");
        if(!near && !QFile::remove("data/bb10-browser/close-lab-tap.once"))return;
        const QPointF center=near?QPointF(683,34):QPointF(694,24);
        fprintf(stderr,"CLOSE_HOST replay=%.0f/%.0f frame=%.0f/%.0f\n",center.x(),center.y(),m_frame.width(),m_frame.height());
        if(!QRectF(QPointF(0,0),m_frame.size()).contains(center))return;
        dispatchScreenTouch(0,47,center,monotonicMilliseconds());
        QTimer::singleShot(60,this,SLOT(closeLabRelease()));
    }
    void closeLabPinchStep()
    {
        if(!m_closeLab || !applicationIsForeground() || m_labPinchStep<0)return;
        // Two contacts pass through the same host arbitration as Screen events.
        // The off-centre anchor also exercises scrolling after magnification.
        static const struct {unsigned phase,id; int x,y;} events[]={
            {0,47,688,7},{0,48,700,41},{1,47,682,5},{1,48,706,90},
            {1,47,673,4},{1,48,709,205},{2,48,709,205},{2,47,673,4}};
        const auto& e=events[m_labPinchStep++];
        dispatchScreenTouch(e.phase,e.id,QPointF(e.x,e.y),monotonicMilliseconds());
        if(m_labPinchStep<int(sizeof(events)/sizeof(events[0])))
            QTimer::singleShot(45,this,SLOT(closeLabPinchStep()));
        else m_labPinchStep=-1;
    }
    void closeLabRelease()
    {
        if(!m_closeLab || !m_nativeContacts.contains(47) || !applicationIsForeground())return;
        const QPointF pos=m_nativeContacts.value(47);
        dispatchScreenTouch(2,47,pos,monotonicMilliseconds());
    }
    void scrollLabTick()
    {
        const bool foreground=applicationIsForeground();
        if(m_scrollLabStart<0 && foreground && QFile::remove("data/bb10-browser/scroll-lab-open.once")){
            navigateText(QString::fromLatin1("https://www.baidu.com/"));
            return;
        }
        const char* uri=m_browser?m_engine->uri(m_browser):0;
        if(!foreground || !uri || !QByteArray(uri).startsWith("https://www.baidu.com/") || !webInteractionAllowed()){
            stopScrollLab();
            return;
        }
        const long long now=monotonicMilliseconds();
        const unsigned commit=m_engine->commit_serial?m_engine->commit_serial(m_browser):0;
        if(m_scrollLabStart<0){
            if(m_contact || !m_nativeContacts.isEmpty() || !m_engine->scrollLab)return;
            if(QFile::remove("data/bb10-browser/scroll-lab-frame-wake-on.once"))m_frameWakeEnabled=true;
            if(QFile::remove("data/bb10-browser/scroll-lab-frame-wake-off.once"))m_frameWakeEnabled=false;
            if(QFile::remove("data/bb10-browser/scroll-lab-touch-wake-on.once"))m_touchReplyWakeEnabled=true;
            if(QFile::remove("data/bb10-browser/scroll-lab-touch-wake-off.once"))m_touchReplyWakeEnabled=false;
            if(m_engine->setOrderedInlineIPC){
                const bool enable=QFile::remove("data/bb10-browser/scroll-lab-inline-on.once");
                const bool disable=QFile::remove("data/bb10-browser/scroll-lab-inline-off.once");
                if(enable || disable){
                    m_scrollLabInlineIPC=enable && !disable;
                    m_engine->setOrderedInlineIPC(m_scrollLabInlineIPC);
                }
            }
            bool align=QFile::remove("data/bb10-browser/scroll-lab-align.once");
            if(align || QFile::remove("data/bb10-browser/scroll-lab-inspect.once"))
                m_engine->scrollLab(m_browser,align);
            if(!commit)return;
            m_scrollLabDownFirst=QFile::remove("data/bb10-browser/scroll-lab-down-first.once");
            if(!m_scrollLabDownFirst && !QFile::remove("data/bb10-browser/scroll-lab-drag.once"))return;
            m_followFullDragBatch=QFile::exists("data/bb10-browser/scroll-lab-follow-batch.flag");
            m_fullDragBatches=0;
            m_scrollLabCommit=commit;
            m_scrollLabStart=now;
            m_scrollLabTimer->start(12);
        }else if(commit!=m_scrollLabCommit){
            stopScrollLab();
            return;
        }
        const int elapsed=qMin<long long>(4000,now-m_scrollLabStart);
        const unsigned phase=!elapsed?0:elapsed==4000?2:1;
        const int x=qRound(m_frame.width()*.55);
        const double travel=.45*qMin(elapsed,4000-elapsed)/2000.0;
        const int y=qRound(m_frame.height()*(m_scrollLabDownFirst?.29+travel:.74-travel));
        if(phase!=1){
            char marker[160];
            const int length=snprintf(marker,sizeof(marker),"SCROLL_LAB mark=%s us=%lld wake=%d inline=%d framewake=%d first=%s follow=%d saturated=%u\n",
                phase==0?"start":"end",now*1000,m_touchReplyWakeEnabled,m_scrollLabInlineIPC,m_frameWakeEnabled,
                m_scrollLabDownFirst?"down":"up",m_followFullDragBatch,m_fullDragBatches);
            if(length>0 && length<(int)sizeof(marker))(void)write(STDOUT_FILENO,marker,length);
        }
        dispatchScreenTouch(phase,47,QPointF(x,y),now);
        if(phase==2){
            m_scrollLabStart=-1;
            m_scrollLabTimer->start(400);
            puts("SCROLL_LAB finished");
        }
    }
    void memoryFixtureTick()
    {
        if(!m_shell || !applicationIsForeground())return;
        if(QFile::remove("data/bb10-browser/memory-open-local.once"))
            navigateText(QString::fromLatin1("http://127.0.0.1:18783/a"));
        if(!m_browser)return;
        if(QFile::remove("data/bb10-browser/memory-roles.once"))
            m_engine->reportProcessRoles();
        if(QFile::remove("data/bb10-browser/memory-warning.once")){
            puts("BB10_MEMORY fixture synthetic high");
            QMetaObject::invokeMethod(m_memoryInfo,"lowMemory",Qt::DirectConnection,
                Q_ARG(bb::LowMemoryWarningLevel::Type,bb::LowMemoryWarningLevel::HighPriority));
        }
        if(QFile::remove("data/bb10-browser/memory-clear.once")){
            QMetaObject::invokeMethod(m_memoryInfo,"lowMemory",Qt::DirectConnection,
                Q_ARG(bb::LowMemoryWarningLevel::Type,bb::LowMemoryWarningLevel::Clear));
        }
    }
    /* Drops the "opens another app" notice, but only while it is still the
     * message on screen: a real load failure that replaced it must survive. */
    void clearBlockedNotice(){
        if(!m_shell || m_blockedNotice.isEmpty())return;
        if(m_shell->errorMessage()==m_blockedNotice)m_shell->setErrorMessage(QString());
        m_blockedNotice.clear();
    }
    void focusNativeSelfTest(){if(m_nativeTest && applicationIsForeground())m_nativeTest->requestFocus();}
    void foregroundLost(){if(m_foregroundPerfStarted){puts("FAIL foreground lost during diagnostic");QCoreApplication::exit(12);}}
    void configureShellView()
    {
        if(m_engine->set_layout_zoom){
            const int percent=savedPageZoomPercent();
            if(m_engine->set_layout_zoom(m_browser,percent)){
                m_pageZoomPercent=percent;
                m_shell->setPageZoomPercent(percent);
                if(m_closeLab)printf("PAGE_ZOOM restored layout percent=%d\n",percent);
            }
        }
        if(m_engine->set_error_pages)m_engine->set_error_pages(m_browser,1);
        /* Q10 physical keys: Cascades does not deliver them to a
         * KeyListener on the embedded web view. Forwarding hands
         * keyboard focus to the page's Screen window while the view
         * is focused, and the engine reads keys from that window
         * (qnx-ime-integration.md). Keys typed in the address bar
         * still go to that Cascades field. */
        const bool routeToPage=m_owner==OwnerWeb && !sessionWindowPending();
        if(m_engine->keyboard_route && m_engine->keyboard_route(m_browser,routeToPage?1:0)){
            if(m_engine->screenTouch && qgetenv("BB10_RESEARCH_CASCADES_TOUCH")!="1"){
                m_nativeTouchEnabled=true;
                m_nativeTouchSince=monotonicMilliseconds();
                m_engine->screenTouch(m_browser,consumeScreenTouch,this);
            }
            m_control->setForwardedInputTypes(routeToPage?webInputTypes():InputType::None);
            printf("KEYBOARD route=screen forwarded=%d\n",(int)m_control->forwardedInputTypes());
        }else puts("KEYBOARD route unavailable; physical keys use the Cascades listener only");
        if(m_desktop && m_engine->set_desktop)m_engine->set_desktop(m_browser,1);
        syncShellCapabilities();
    }
    void layoutChanged(const QRectF& frame) {
        if(frame.size()!=m_frame.size())pinchCancelled();
        m_frame=frame;
        int width=(int)frame.width(),height=(int)frame.height();if(width<=0||height<=0)return;
        if(m_failed || m_switchingSession)return;
        if(!m_browser){
            // Home is a Cascades view. A new profile needs no web process until
            // a real page is requested or a previously visible tab is restored.
            if(m_sessionGeneration && m_shell && m_shell->homeVisible() && !m_restoreAfterAttach && m_pendingUri.isEmpty() && m_pendingHtml.isEmpty())return;
            QByteArray group=m_control->windowGroup().toUtf8(),id=m_control->windowId().toUtf8();
            if(group.isEmpty()||id.isEmpty())return;
            const long long createStart=m_navigationTiming?monotonicMilliseconds():0;
            // Some preview bootstraps set EPHEMERAL for their probes. In the
            // ordinary browser the selected UI mode owns this choice.
            m_browser=(m_shell && m_engine->createSession && (m_sessionGeneration || m_shell->incognito() || (!m_closeLab && !m_selftest)))
                ? m_engine->createSession(group.constData(),id.constData(),width,height,m_shell->incognito()?1:0)
                : m_engine->create(group.constData(),id.constData(),width,height);
            if(!m_browser){m_failed=true;puts("FAIL modern research host create");if(m_shell)m_shell->setErrorMessage(tr("The web engine failed to start"));if(m_selftest)QCoreApplication::exit(4);return;}
            if(m_navigationTiming)printf("FIRST_VIEW create_ms=%lld\n",monotonicMilliseconds()-createStart);
            puts("modern research host created; waiting for Screen attachment");
            if(m_engine->drag_threshold)m_touchSlop=m_engine->drag_threshold(m_browser);
            /* Initial owner: the page, unless the shell starts on Home. The
             * routing itself is applied by the block below. */
            m_owner=(m_shell && m_shell->homeVisible())?OwnerBackground:OwnerWeb;m_ownerReason="created";
            if(m_shell){
                if(m_sessionGeneration && !m_engine->prepareWindow(m_browser,width,height)){
                    m_engine->destroy(m_browser);m_browser=0;m_failed=true;
                    m_shell->setLoading(false);m_shell->setErrorMessage(tr("The browser session could not be opened"));return;
                }
                configureShellView();
                if(m_sessionGeneration){
                    applyInputRouting();
                    dispatchAttachedSession();
                }else if(qgetenv("BB10_RESEARCH_JS_BENCH")=="1")m_engine->load_html(m_browser,"<!doctype html><html><head><title>JSBENCH WAIT</title></head><body style='background:#1680d0'><script>(function(){var t0=Date.now(),h=2166136261>>>0,i,j,x;for(i=0;i<12000000;i++){h^=(i&255);h=Math.imul(h,16777619)>>>0;x=(h^(h>>>13))>>>0;h=(x+Math.imul(x,2246822519))>>>0;}var ms=Date.now()-t0;document.title='JSBENCH:ms='+ms+',hash='+h+',imul='+(typeof Math.imul)+',wasm='+(typeof WebAssembly);})()</script></body></html>");
                else if(qgetenv("BB10_RESEARCH_WASM_TEST")=="1")m_engine->load_html(m_browser,"<!doctype html><html><head><title>WASMTEST WAIT</title></head><body style='background:#1680d0'><script>(function(){var enc=typeof TextEncoder!=='undefined'?new TextEncoder():null,valid='no';try{if(typeof WebAssembly!=='undefined'&&WebAssembly.validate(new Uint8Array([0,97,115,109,1,0,0,0])))valid='yes';}catch(e){valid='err:'+e.message;}var base='worker='+typeof Worker+',wasm='+typeof WebAssembly+',wasmmodule='+valid+',textencoder='+typeof TextEncoder+',encodeinto='+(enc?typeof enc.encodeInto:'none')+',text='+typeof TextDecoder+',moduleworker=wait';document.title='WASMTEST:'+base;try{var worker=new Worker(URL.createObjectURL(new Blob(['postMessage(\\\"ok\\\")'],{type:'text/javascript'})),{type:'module'});worker.onmessage=function(){document.title='WASMTEST:'+base.replace('moduleworker=wait','moduleworker=ok');};worker.onerror=function(e){document.title='WASMTEST:'+base.replace('moduleworker=wait','moduleworker=error:'+e.message);};}catch(e){document.title='WASMTEST:'+base.replace('moduleworker=wait','moduleworker=throw:'+e.message);}setTimeout(function(){if(document.title.indexOf('moduleworker=wait')>=0)document.title='WASMTEST:'+base.replace('moduleworker=wait','moduleworker=timeout');},3000);})()</script></body></html>");
                else if(!m_pendingUri.isEmpty()){QByteArray uri=m_pendingUri;m_pendingUri.clear();m_engine->load(m_browser,uri.constData());}
                else if(!m_pendingHtml.isEmpty()){QByteArray html=m_pendingHtml;m_pendingHtml.clear();m_engine->load_html(m_browser,html.constData());}
            }else if(m_idleTest)m_engine->load_html(m_browser,"<!doctype html><html><head><title>IDLE READY</title></head><body style='background:#1680d0'>Idle CPU timing</body></html>");
            else if(m_perfTest)m_engine->load_html(m_browser,qgetenv("BB10_RESEARCH_FOREGROUND_TEST")=="1"?"<!doctype html><title>PERF WAIT</title><p>Waiting for foreground performance test</p>":scrollFixture);
            else if(m_modeTest)m_engine->load(m_browser,"data:text/html,%3C!doctype%20html%3E%3Chtml%3E%3Chead%3E%3Cmeta%20name%3D'viewport'%20content%3D'width%3Ddevice-width%2Cinitial-scale%3D1'%3E%3Ctitle%3EMODE%20WAIT%3C%2Ftitle%3E%3C%2Fhead%3E%3Cbody%20style%3D'background%3Argb(1%2C120%2C240)'%3E%3Cscript%3Efunction%20report()%7Bdocument.title%3D(navigator.userAgent.indexOf('iPhone')%3E%3D0%3F'MOBILE%3A'%3Anavigator.userAgent.indexOf('Macintosh')%3E%3D0%3F'DESKTOP%3A'%3A'OTHER%3A')%2BinnerWidth%7Dwindow.addEventListener('resize'%2Creport)%3Breport()%3C%2Fscript%3E%3C%2Fbody%3E%3C%2Fhtml%3E");
            else if(m_asyncTest && qgetenv("BB10_RESEARCH_IME_STYLE_FIXTURE")=="1")m_engine->load_html(m_browser,"<!doctype html><html><head><title>ASYNC READY</title><meta name='viewport' content='width=device-width,initial-scale=1'></head><body><input id='target' style='width:200px;height:100px'><script>var t=document.getElementById('target'),n=0;t.addEventListener('focus',function(){document.title='ASYNC FOCUS'});t.addEventListener('compositionupdate',function(){++n;setTimeout(function(){document.title='STYLE '+n},50)});</script></body></html>");
            else if(m_asyncTest && qgetenv("BB10_RESEARCH_CURSOR_FIXTURE")=="1")m_engine->load_html(m_browser,"<!doctype html><html><head><title>ASYNC READY</title><meta name='viewport' content='width=device-width,initial-scale=1'></head><body><input id='target' style='width:200px;height:100px'><script>var t=document.getElementById('target');t.addEventListener('focus',function(){document.title='ASYNC FOCUS'});t.addEventListener('compositionupdate',function(){setTimeout(function(){document.title='CURSOR '+t.selectionStart},50)});</script></body></html>");
            else if(m_asyncTest)m_engine->load_html(m_browser,"<!doctype html><html><head><title>ASYNC READY</title><meta name='viewport' content='width=device-width,initial-scale=1'></head><body style='margin:0;background:rgb(1,120,240)'><input id='target' style='width:200px;height:100px'><script>var t=document.getElementById('target'),saw=false,ready=false;t.addEventListener('focus',function(){document.title='ASYNC FOCUS'});t.addEventListener('compositionupdate',function(e){if(e.data==='A\\ud83d\\ude00')saw=true;if(e.data==='warmup')document.title='ASYNC WARM'});t.addEventListener('input',function(){if(t.value==='\\u4e2d'&&saw){ready=true;document.title='ASYNC PASS'}else if(ready)document.title='NATIVE INPUT OBSERVED'});</script></body></html>");
            else if(m_focusProbe && qgetenv("BB10_RESEARCH_KEY_SELFTEST")=="1"){
                QByteArray fixture(qgetenv("BB10_RESEARCH_IME_IDENTITY_TRACE")=="1"?identityTraceFixture:keySelfTestFixture);
                // Controlled comparison with an empty native TextField. The
                // fixed-text mutation IPC will reject this field by design.
                if(qgetenv("BB10_RESEARCH_IME_EMPTY_COMPARISON")=="1" && qgetenv("BB10_RESEARCH_IME_IDENTITY_TRACE")=="1")
                    fixture.replace("<input id='b' value='test'>","<input id='b' value=''>");
                if(qgetenv("BB10_RESEARCH_IME_REGION_NATIVE")=="1")
                    fixture.replace("</body>","<script>b.addEventListener('input',function(){if(b.value==='Testha ')document.title='REGION NATIVE PASS'})</script></body>");
                if(qgetenv("BB10_RESEARCH_IME_COMPOSITION_FIXTURE")=="1")
                    fixture.replace("</body>","<script>b.addEventListener('input',function(){if(document.title==='REGION NATIVE PASS'&&b.value==='Testha')document.title='REGION DELETE PASS';else if(document.title==='REGION DELETE PASS'&&b.value==='Testhab')document.title='REGION FOLLOWUP PASS'})</script></body>");
                if(qgetenv("BB10_RESEARCH_IME_ASCII_REGION_FIXTURE")=="1"){
                    fixture.replace("<title>IDENTITY TRACE</title>","<title>ASCII REGION TRACE</title>");
                    fixture.replace("<input id='b' value='test'>","<input id='b' value='pre test post'>");
                    fixture.replace("if(e===b)e.setSelectionRange(4,4)","if(e===b)e.setSelectionRange(8,8)");
                    fixture.replace("</body>","<script>b.addEventListener('input',function(){if(document.title==='ASCII REGION TRACE'&&b.value.toLowerCase()==='pre testha post')document.title='ASCII REGION PASS'})</script></body>");
                }
                if(qgetenv("BB10_RESEARCH_IME_SCALAR_REGION_FIXTURE")=="1"){
                    if(qgetenv("BB10_RESEARCH_IME_GENERIC_SCALAR_REGION_FIXTURE")=="1"){
                        fixture.replace("<title>IDENTITY TRACE</title>","<title>SCALAR REGION GENERIC TRACE</title>");
                        fixture.replace("<input id='b' value='test'>","<input id='b' value='A&#x1F600;test&#x54C8;B'>");
                        fixture.replace("if(e===b)e.setSelectionRange(4,4)","if(e===b)e.setSelectionRange(7,7)");
                        /* The generic-region fixture studies input continuity,
                           not the separate delayed A/B focus exercise. */
                        fixture.replace("started=false;function inspect()","started=true;function inspect()");
                        fixture.replace("b.addEventListener('focus',start)","var seeded=false;b.addEventListener('focus',function(){if(!seeded){seeded=true;setTimeout(function(){if(document.activeElement===b)b.setSelectionRange(7,7)},100)}})");
                        fixture.replace("</body>","<script>b.addEventListener('input',function(){if(document.title==='SCALAR REGION GENERIC TRACE'&&b.value.toLowerCase()==='a\\ud83d\\ude00testha\\u54c8b')document.title='SCALAR REGION GENERIC PASS'})</script></body>");
                    }else if(qgetenv("BB10_RESEARCH_IME_GENERIC_SCALAR_DELETE_FIXTURE")=="1"){
                        fixture.replace("<title>IDENTITY TRACE</title>","<title>SCALAR DELETE TRACE</title>");
                        fixture.replace("<input id='b' value='test'>","<input id='b' value='A&#x1F600;&#x54C8;B'>");
                        fixture.replace("if(e===b)e.setSelectionRange(4,4)","if(e===b)e.setSelectionRange(3,3)");
                        fixture.replace("</body>","<script>b.addEventListener('input',function(){if(document.title==='SCALAR DELETE TRACE'&&b.value==='A\\u54c8B'&&b.selectionStart===1&&b.selectionEnd===1)document.title='SCALAR DELETE PASS';else if(document.title==='SCALAR DELETE PASS'&&b.value==='\\u54c8B'&&b.selectionStart===0&&b.selectionEnd===0)document.title='SCALAR DELETE SECOND PASS'})</script></body>");
                    }else if(qgetenv("BB10_RESEARCH_IME_PINYIN_FIXTURE")=="1"){
                        fixture.replace("<title>IDENTITY TRACE</title>","<title>PINYIN TRACE</title>");
                        fixture.replace("<input id='b' value='test'>","<input id='b' value='&#x1F600;'>");
                        fixture.replace("if(e===b)e.setSelectionRange(4,4)","if(e===b)e.setSelectionRange(2,2)");
                        fixture.replace("</body>","<script>b.addEventListener('input',function(){if(document.title==='PINYIN TRACE'&&b.value==='\\ud83d\\ude00\\u54c8')document.title='PINYIN PASS';else if(document.title==='PINYIN PASS'&&b.value==='\\ud83d\\ude00')document.title='PINYIN DELETE PASS';else if(document.title==='PINYIN PASS'&&b.value==='\\ud83d\\ude00\\u54c8\\u54c8')document.title='PINYIN DOUBLE PASS';else if(document.title==='PINYIN DELETE PASS'&&b.value==='\\ud83d\\ude00\\u54c8')document.title='PINYIN REPEAT PASS';else if(document.title==='PINYIN DELETE PASS'&&b.value==='')document.title='PINYIN EMPTY PASS'})</script></body>");
                    }else{
                        fixture.replace("<title>IDENTITY TRACE</title>","<title>SCALAR REGION TRACE</title>");
                        fixture.replace("<input id='b' value='test'>","<input id='b' value='&#x1F600;test'>");
                        fixture.replace("if(e===b)e.setSelectionRange(4,4)","if(e===b)e.setSelectionRange(6,6)");
                        fixture.replace("</body>","<script>b.addEventListener('input',function(){if(document.title==='SCALAR REGION TRACE'&&b.value.toLowerCase()==='\\ud83d\\ude00testha')document.title='SCALAR REGION PASS'})</script></body>");
                    }
                }
                if(qgetenv("BB10_RESEARCH_IME_ATOMIC_REENTRANT")=="1")
                    fixture.replace("</body>","<script>document.getElementById('b').addEventListener('input',function(){document.getElementById('a').focus()})</script></body>");
                if(qgetenv("BB10_RESEARCH_IME_POST_KEYDOWN_FOCUS_FAULT")=="1")
                    fixture.replace("</body>","<script>b.addEventListener('keydown',function(){a.focus()})</script></body>");
                if(qgetenv("BB10_RESEARCH_IME_PREEDIT_DELAY")=="1")
                    fixture.replace("</body>","<script>b.addEventListener('keydown',function(){var end=Date.now()+1500;while(Date.now()<end){}})</script></body>");
                if(qgetenv("BB10_RESEARCH_IME_CAUSAL_DELETE")=="1"){
                    fixture.replace("step(a,'A2')},2800)","step(a,'A2')},11000)");
                    fixture.replace("a.setSelectionRange(2,2);inspect()},3400)","a.setSelectionRange(2,2);inspect()},11600)");
                }
                if(qgetenv("BB10_RESEARCH_IME_COMPOSITION_FIXTURE")=="1"){
                    fixture.replace("step(a,'A2')},11000)","step(a,'A2')},22000)");
                    fixture.replace("a.setSelectionRange(2,2);inspect()},11600)","a.setSelectionRange(2,2);inspect()},22600)");
                }
                if(m_exitRecoveryPhase==0)m_exitRecoveryHtml=fixture;
                m_engine->load_html(m_browser,fixture.constData());
            }
            else if(m_focusProbe)m_engine->load_html(m_browser,"<!doctype html><html><head><title>FOCUS READY</title><meta name='viewport' content='width=device-width,initial-scale=1'></head><body><p>点输入框，输入测试字母并按回车</p><form onsubmit=\"document.title='FORM SUBMITTED';document.getElementById('status').textContent='表单已提交';return false\"><input style='width:90%;height:70px' onfocus=\"document.title='INPUT FOCUS'\"><button type='submit'>提交</button></form><p id='status'></p></body></html>");
            else if(m_tapTest && qgetenv("BB10_RESEARCH_REPEAT_TAP")=="1")m_engine->load_html(m_browser,"<!doctype html><html><head><title>TAP READY</title><meta name='viewport' content='width=device-width,initial-scale=1'></head><body style='margin:0;background:rgb(1,120,240)'><script>var n=0</script><a href='#clicked' style='display:block;width:200px;height:100px' onclick=\"document.title='LINK CLICK '+(++n);this.href='#clicked'+n\">link</a><form onsubmit=\"document.title='FORM SUBMITTED';return false\"><input style='position:absolute;top:130px;width:200px;height:100px' onfocus=\"document.title='INPUT FOCUS'\" oninput=\"document.title=this.value?'INPUT '+this.value:'INPUT EMPTY'\"><button type='submit' style='position:absolute;left:-9999px'>submit</button></form></body></html>");
            else if(m_tapTest)m_engine->load_html(m_browser,"<!doctype html><html><head><title>TAP READY</title><meta name='viewport' content='width=device-width,initial-scale=1'></head><body style='margin:0;background:rgb(1,120,240)'><a href='#clicked' style='display:block;width:200px;height:100px' onclick=\"document.title='LINK CLICK'\">link</a><form onsubmit=\"document.title='FORM SUBMITTED';return false\"><input style='position:absolute;top:130px;width:200px;height:100px' onfocus=\"document.title='INPUT FOCUS'\" oninput=\"document.title=this.value?'INPUT '+this.value:'INPUT EMPTY'\"><button type='submit' style='position:absolute;left:-9999px'>submit</button></form></body></html>");
            else if(m_selftest)m_engine->load_html(m_browser,"<!doctype html><html><head><title>CASCADE HOST OK</title><meta name='viewport' content='width=device-width, initial-scale=1'></head><body style='margin:0;background:rgb(1,120,240)'><input style='width:200px;height:100px' ontouchend=\"this.focus();document.title='HOST FOCUS'\" oninput=\"document.title='HOST KEY '+this.value\"></body></html>");
            else m_engine->load_html(m_browser,"<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>WebKit 预览</title><style>body{margin:16px;background:#101b27;color:#eef6fc;font:16px sans-serif}p{line-height:1.5;color:#becbd4}.tiles{display:flex;flex-wrap:wrap;gap:8px}a{box-sizing:border-box;width:31%;min-height:100px;padding:14px 8px;background:#263b4d;color:white;text-decoration:none;overflow-wrap:anywhere}small{color:#f6cd82}</style></head><body><h3>WebKit 预览</h3><p><small>实验版本，请勿登录账户或输入敏感信息。</small></p><div class='tiles'><a href='https://example.com/'>Example<br>example.com</a><a href='https://www.baidu.com/'>百度<br>baidu.com</a></div><p>在下方输入网址并点击“打开”。</p></body></html>");
        } else m_engine->resize(m_browser,width,height);
    }
    bool sessionWindowPending() const {
        return m_sessionGeneration && (!m_browser || !m_attached || !m_control->isBoundToWindow() || m_control->windowHandle()!=m_sessionWindow);
    }
    void dispatchAttachedSession(){
        if(!m_sessionGeneration || m_switchingSession || sessionWindowPending())return;
        if(m_restoreAfterAttach){m_restoreAfterAttach=false;enterActiveTab();}
        else if(!m_pendingUri.isEmpty()){
            QByteArray uri=m_pendingUri;m_pendingUri.clear();
            m_engine->load(m_browser,uri.constData());
        }else if(!m_pendingHtml.isEmpty()){
            QByteArray html=m_pendingHtml;m_pendingHtml.clear();
            m_engine->load_html(m_browser,html.constData());
        }
    }
    void attached(screen_window_t window,const QString& group,const QString& id){
        if(!window || group!=m_control->windowGroup() || id!=m_control->windowId())return;
        m_sessionWindow=window;
        m_attached=true;if(m_shell)printf("SHELL_TRACE attachment browser=%d home=%d bound=%d\n",!!m_browser,m_shell->homeVisible(),m_control->isBoundToWindow());if(m_browser && (!m_shell || !m_shell->homeVisible()) && !m_engine->visible(m_browser,1))puts("FAIL showing research child window");
        if(m_sessionGeneration)QTimer::singleShot(0,this,SLOT(sessionWindowBound()));
    }
    void sessionWindowBound(){
        if(!m_sessionGeneration || m_switchingSession || sessionWindowPending())return;
        shellVisibility(!m_shell->homeVisible());
        applyInputRouting();
        dispatchAttachedSession();
    }
    void scheduleEnginePump()
    {
        if(m_enginePumpQueued)return;
        m_enginePumpQueued=true;
        QTimer::singleShot(0,this,SLOT(continueEnginePump()));
    }
    bool needsResponsiveDispatch() const
    {
        return m_shell && (m_pageGripSide>=0 || (m_contact && m_touchMoved)
            || (m_browser && m_engine->loading && m_engine->loading(m_browser)));
    }
    void engineReadable(int fd)
    {
        QSocketNotifier* notifier=m_engineReaders.value(fd);
        if(!notifier || notifier!=sender())return;
        notifier->setEnabled(false);
        // Coalesce readable descriptors into one bounded GUI-thread dispatch.
        // While dragging, that dispatch rearms the current GLib poll set.
        if(needsResponsiveDispatch())scheduleEnginePump();
    }
    void refreshEngineReaders()
    {
        BB10LoopScope profile("host_refresh_fds");
        int fds[64];
        const int count=m_browser && needsResponsiveDispatch() && m_engine->pollFds
            ? m_engine->pollFds(m_browser,fds,64) : 0;
        QSet<int> active;
        for(int i=0;i<count;++i){
            const int fd=fds[i];
            active.insert(fd);
            QSocketNotifier* notifier=m_engineReaders.value(fd);
            if(!notifier){
                notifier=new QSocketNotifier(fd,QSocketNotifier::Read,this);
                connect(notifier,SIGNAL(activated(int)),this,SLOT(engineReadable(int)));
                m_engineReaders.insert(fd,notifier);
            }else notifier->setEnabled(true);
        }
        QMutableHashIterator<int,QSocketNotifier*> it(m_engineReaders);
        while(it.hasNext()){
            it.next();
            if(!active.contains(it.key())){
                it.value()->setEnabled(false);
                it.value()->deleteLater();
                it.remove();
            }
        }
    }
    void continueEnginePump()
    {
        m_enginePumpQueued=false;
        if(!m_browser || !webInteractionAllowed())return;
        pumpEngine();
        if(m_contact && m_touchMoved)
            refreshEngineReaders();
        pumpPageGrip();
    }
    void pumpEngine()
    {
        BB10LoopScope profile("host_pump_engine");
        if(m_inEnginePump)return;
        if(!m_browser){
            // Finish GLib disposal while the new profile is still on Home.
            if(m_sessionGeneration)m_engine->iterate(0);
            return;
        }
        QScopedValueRollback<bool> restore(m_inEnginePump);
        m_inEnginePump=true;
        const bool responsive=m_contact || needsResponsiveDispatch();
        const long long deadline=monotonicMilliseconds()+4;
        for(int i=0;i<8;++i){
            if(!m_engine->iterate(m_browser))return;
            if(monotonicMilliseconds()>=deadline){
                // Return from the Qt callback so pending touch input can
                // run before another batch of synchronous Screen operations.
                if(responsive)scheduleEnginePump();
                return;
            }
        }
        // A full batch can exhaust the iteration limit before the time budget.
        // Yield to Qt, then resume ready work without waiting for the poll tick.
        const bool labDrag=m_scrollLabStart>=0 && m_contact && m_touchMoved;
        if(labDrag)++m_fullDragBatches;
        if(m_pageGripSide>=0 || (labDrag && m_followFullDragBatch))scheduleEnginePump();
    }
    void pump(){
        BB10LoopScope profile("host_tick");
        if(m_focusProbe && access("/var/tmp/bb10-focus-trace-20261103/stop",F_OK)==0){QCoreApplication::quit();return;}
        if((m_contact || !m_nativeContacts.isEmpty()) && monotonicMilliseconds()-m_contactLastActivity>8000){
            endTouchGesture("timeout");
            if(m_fccExitOnRelease){
                finishFccPageTouch();
                if(webInteractionAllowed() && !m_control->isFocused())m_control->requestFocus();
            }
        }
        QByteArray forwardOn=touchIsolationPath("keyboard-forward-on"),forwardOff=touchIsolationPath("keyboard-forward-off");
        if(!forwardOn.isEmpty() && m_browser && applicationIsForeground() && access(forwardOn.constData(),F_OK)==0 && unlink(forwardOn.constData())==0){
            bool routeRequested=qgetenv("BB10_RESEARCH_SCREEN_KEY_ROUTE")=="1";
            if(routeRequested && (!m_engine->screen_route || !m_engine->screen_route(m_browser,1)))puts("TOUCH_ISOLATION keyboard-route-failed");
            else {m_altExperimentDown=false;m_control->setForwardedInputTypes(InputType::Keyboard);printf("TOUCH_ISOLATION keyboard-forward=%d\n",m_control->forwardedInputTypes());}
        }
        if(!forwardOff.isEmpty() && m_browser && applicationIsForeground() && access(forwardOff.constData(),F_OK)==0 && unlink(forwardOff.constData())==0){
            m_control->setForwardedInputTypes(InputType::None);if(m_engine->screen_route)m_engine->screen_route(m_browser,0);m_altExperimentDown=false;printf("TOUCH_ISOLATION keyboard-forward=%d\n",m_control->forwardedInputTypes());
        }
        QByteArray isolated=touchIsolationPath("touch-isolation-engine");
        if(!isolated.isEmpty() && m_browser && m_control->isFocused() && !m_contact && applicationIsForeground() && access(isolated.constData(),F_OK)==0 && unlink(isolated.constData())==0){
            unsigned sequence=++m_sequence;puts("TOUCH_ISOLATION engine-only");
            m_engine->touch(m_browser,0,sequence,360,100);m_engine->touch(m_browser,2,sequence,360,100);
        }
        if(m_foregroundPerfStarted && qgetenv("BB10_RESEARCH_FOREGROUND_TEST")=="1" && !applicationIsForeground()){puts("FAIL foreground lost during diagnostic");QCoreApplication::exit(12);return;}
        if(!m_browser && !m_failed)layoutChanged(m_frame);
        { BB10LoopScope step("host_restore_ime"); restoreFccIme(); }
        pumpEngine();
        refreshEngineReaders();
        {
            BB10LoopScope step("host_selection_and_dialogs");
            updatePinchHandoff();
            syncScriptDialog();syncOptionMenu();traceSelectionGeometry();syncNewWindowRequest();
            pageWordPump();
            fccPump();
            confirmEditorPaste();
        }
        if(m_scrollFixturePending && m_browser && m_shell && applicationIsForeground()){
            m_scrollFixturePending=false;
            navigateText(QString::fromLatin1("http://127.0.0.1:18770/"));
        }
        if(m_dialogFixturePending && m_shell && (applicationIsForeground()||m_fccBridgeSelftest)){
            m_dialogFixturePending=false;openDialogFixture();
        }
        fccRunBridgeSelftest();
        if(m_browser && m_exitRecoveryPhase==0 && m_engine->failed(m_browser)){
            /* Only the explicit isolated fault fixture does this. A newly
             * launched child must not repeat the deliberate process exit. */
            unsetenv("BB10_RESEARCH_IME_PROCESS_EXIT_FAULT");
            m_exitRecoveryPhase=1;m_exitRecoveryDeadline=monotonicMilliseconds()+30000;
            if(m_exitRecoveryHtml.isEmpty()){
                puts("IME_EXIT_RECOVERY fixed fixture missing");m_exitRecoveryPhase=-1;
            }else{
                /* load_html deliberately has hidden history in WebKit, so
                 * reload() cannot restore this particular diagnostic page. */
                puts("IME_EXIT_RECOVERY fixed HTML reissued after termination");
                m_engine->load_html(m_browser,m_exitRecoveryHtml.constData());
            }
        }else if(m_browser && m_exitRecoveryPhase==1){
            if(monotonicMilliseconds()>m_exitRecoveryDeadline){puts("IME_EXIT_RECOVERY fixed HTML timeout");m_exitRecoveryPhase=-1;}
            else if(m_engine->finished(m_browser) && !m_engine->failed(m_browser)){
                puts("IME_EXIT_RECOVERY fixed HTML finished; input remains unverified");m_exitRecoveryPhase=2;
            }
        }
        if(m_browser && m_exitDriverPhase>=0){
            long long now=monotonicMilliseconds();
            if((m_exitDriverPhase==0 || m_exitDriverPhase==2) && (m_exitDriverPhase==0 || m_exitRecoveryPhase==2) && applicationIsForeground() && m_attached && m_engine->finished(m_browser) && !m_engine->failed(m_browser) && m_frame.width()>360 && m_frame.height()>130){
                /* Fixed local identity fixture only: this exercises the host
                 * adapter, not Screen's physical-key delivery. */
                TouchEvent down(TouchType::Down,360,130,360,130,360,130,m_control),up(TouchType::Up,360,130,360,130,360,130,m_control);
                touched(&down);touched(&up);m_exitDriverDeadline=now+2000;++m_exitDriverPhase;
                puts("IME_EXIT_AUTODRIVE fixed-field tap sent; focus not yet proven");
            }else if((m_exitDriverPhase==1 || m_exitDriverPhase==3) && now>=m_exitDriverDeadline){
                if(!applicationIsForeground() || !m_control->isFocused()){
                    puts("IME_EXIT_AUTODRIVE stopped: foreground or focus missing");m_exitDriverPhase=-1;
                }else{
                    int down=m_engine->physical_key_fixture(m_browser,1,'h','h',0,0);
                    int up=down?m_engine->physical_key_fixture(m_browser,0,'h','h',0,0):0;
                    printf("IME_EXIT_AUTODRIVE key stage=%d down=%d up=%d; editor result unverified\n",m_exitDriverPhase,down,up);
                    if(!down || !up)m_exitDriverPhase=-1;
                    else if(m_exitDriverPhase==1){m_exitDriverPhase=2;m_exitDriverDeadline=now+20000;}
                    else {m_exitDriverPhase=4;m_exitDriverDeadline=now+1500;}
                }
            }else if(m_exitDriverPhase>=4 && m_exitDriverPhase<=6 && now>=m_exitDriverDeadline){
                if(!applicationIsForeground() || !m_control->isFocused()){
                    puts("IME_EXIT_AUTODRIVE stopped: followup foreground or focus missing");m_exitDriverPhase=-1;
                }else{
                    unsigned cap=m_exitDriverPhase==4?'a':m_exitDriverPhase==5?' ':0xf008;
                    unsigned sym=m_exitDriverPhase==6?8:cap;
                    int down=m_engine->physical_key_fixture(m_browser,1,cap,sym,0,0);
                    int up=down?m_engine->physical_key_fixture(m_browser,0,cap,sym,0,0):0;
                    printf("IME_EXIT_AUTODRIVE followup stage=%d down=%d up=%d; editor result unverified\n",m_exitDriverPhase,down,up);
                    if(!down || !up || m_exitDriverPhase==6)m_exitDriverPhase=-1;
                    else {++m_exitDriverPhase;m_exitDriverDeadline=now+1500;}
                }
            }else if(m_exitDriverPhase==2 && now>m_exitDriverDeadline && m_exitRecoveryPhase!=2){
                puts("IME_EXIT_AUTODRIVE stopped: recovery not observed");m_exitDriverPhase=-1;
            }
        }
        if(m_shell && m_shell->initialLoadVisible()){
            if(m_failed || m_shell->homeVisible()){
                m_shell->hideInitialLoad();
            }else if(m_browser){
                const unsigned frames=m_engine->frames(m_browser);
                const unsigned commit=m_engine->commit_serial?m_engine->commit_serial(m_browser):0;
                // WPE posts a blank startup buffer before committing the document.
                // The first frame after commit can paint the page while subresources still load.
                if(!commit)m_framesBeforeInitialCommit=frames;
                if((commit && frames>m_framesBeforeInitialCommit) || m_engine->finished(m_browser) || m_engine->failed(m_browser)){
                    m_shell->hideInitialLoad();

                    if(m_navigationTiming)printf("FIRST_PAGE_REVEAL time_ms=%lld frames=%u commit=%u\n",monotonicMilliseconds(),frames,commit);
                }
            }
        }
        if(m_shell && m_browser)syncShellCapabilities();
        if(m_shellHistoryPhase>=0)pumpShellHistoryTest();
        publishHomeThumbnail();
        if(m_shell && m_browser && !m_shell->homeVisible() && m_engine->loading && m_engine->failed && m_engine->uri){
            bool loading=m_engine->loading(m_browser) || (!m_engine->finished(m_browser) && !m_engine->failed(m_browser));
            m_shell->setLoading(loading);
            /* Load timing for real-site measurements; the address itself is
             * not logged, only its host name. */
            if(loading && !m_wasLoading)m_loadStart=monotonicMilliseconds();
            else if(!loading && m_wasLoading){
                const char* finishedUri=m_engine->uri(m_browser);
                if(!m_shell->incognito())printf("LOAD_DONE ms=%lld failed=%d host=%s\n",monotonicMilliseconds()-m_loadStart,m_engine->failed(m_browser),QUrl(QString::fromUtf8(finishedUri?finishedUri:"")).host().toUtf8().constData());
            }
            // A cached load can start and finish between two host polls. Use the
            // committed document serial to record it exactly once.
            if(!loading && m_engine->finished(m_browser) && !m_engine->failed(m_browser) && m_engine->commit_serial){
                const unsigned commit=m_engine->commit_serial(m_browser);
                if(commit && commit!=m_recordedCommit){
                    if(m_restoreLoad || m_errorPageShown || m_shell->incognito()){
                        if(m_errorPageShown)m_thumbnailCommit=commit;
                        m_restoreLoad=false;m_errorPageShown=false;m_recordedCommit=commit;
                    }else if(m_library && m_library->isReady()){
                        const char* uri=m_engine->uri(m_browser);
                        const char* title=m_engine->title(m_browser);
                        if(uri)m_library->recordVisit(QString::fromUtf8(uri),QString::fromUtf8(title?title:""));
                        m_recordedCommit=commit;
                    }
                }
            }
            m_wasLoading=loading;
            if(loading && m_engine->progress)m_shell->setLoadProgress(m_engine->progress(m_browser));
            /* With host error pages the failure is shown in the page itself. */
            if(m_engine->failed(m_browser) && !m_engine->show_error_page)m_shell->setErrorMessage(tr("The page failed to load"));
            else if(loading)m_shell->setErrorMessage(QString());
            checkBlockedNavigation();
            showLoadFailure();
            syncActiveTabPage();
            const char* actual=m_engine->uri(m_browser);
            if(actual && *actual && strcmp(actual,"about:blank")){
                const QString address=QString::fromUtf8(actual);
                m_shell->setAddressText(address);
                if(!loading && !m_engine->failed(m_browser) && m_engine->commit_serial &&
                   m_engine->commit_serial(m_browser)!=m_thumbnailCommit)captureHomeThumbnail(QUrl(address));
            }
        }
        if(m_shell && m_browser && !m_shell->homeVisible() && m_engine->frames(m_browser) && !m_shellFrameReported){m_shellFrameReported=true;printf("SHELL_TRACE frame attached=%d bound=%d finished=%d frames=%u\n",m_attached,m_control->isBoundToWindow(),m_engine->finished(m_browser),m_engine->frames(m_browser));}
        if(m_focusProbe && m_browser){const char* t=m_engine->title(m_browser);
            static bool reportedRegionNative=false;
            static bool reportedSequencedDelete=false;
            static bool reportedFollowupRegion=false;
            static bool reportedASCIIRegion=false;
            static bool reportedScalarRegion=false;
            static bool reportedPinyin=false;
            static bool reportedPinyinDelete=false;
            static bool reportedPinyinDouble=false;
            static bool reportedPinyinRepeat=false;
            static bool reportedPinyinEmpty=false;
            static bool reportedScalarDelete=false;
            static bool reportedScalarDeleteSecond=false;
            static bool reportedScalarRegionGeneric=false;
            if(qgetenv("BB10_RESEARCH_IME_REGION_NATIVE")=="1" && !reportedRegionNative && t && !strcmp(t,"REGION NATIVE PASS")){reportedRegionNative=true;reportFixtureMarker("IMF_REGION_NATIVE_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_COMPOSITION_FIXTURE")=="1" && !reportedSequencedDelete && t && !strcmp(t,"REGION DELETE PASS")){reportedSequencedDelete=true;reportFixtureMarker("IMF_SEQUENCED_DELETE_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_COMPOSITION_FIXTURE")=="1" && !reportedFollowupRegion && t && !strcmp(t,"REGION FOLLOWUP PASS")){reportedFollowupRegion=true;reportFixtureMarker("IMF_FOLLOWUP_REGION_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_ASCII_REGION_FIXTURE")=="1" && !reportedASCIIRegion && t && !strcmp(t,"ASCII REGION PASS")){reportedASCIIRegion=true;reportFixtureMarker("IMF_ASCII_REGION_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_SCALAR_REGION_FIXTURE")=="1" && !reportedScalarRegion && t && !strcmp(t,"SCALAR REGION PASS")){reportedScalarRegion=true;reportFixtureMarker("IMF_SCALAR_REGION_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_PINYIN_FIXTURE")=="1" && !reportedPinyin && t && !strcmp(t,"PINYIN PASS")){reportedPinyin=true;reportFixtureMarker("IMF_PINYIN_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_PINYIN_FIXTURE")=="1" && !reportedPinyinDelete && t && !strcmp(t,"PINYIN DELETE PASS")){reportedPinyinDelete=true;reportFixtureMarker("IMF_PINYIN_DELETE_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_PINYIN_FIXTURE")=="1" && !reportedPinyinDouble && t && !strcmp(t,"PINYIN DOUBLE PASS")){reportedPinyinDouble=true;reportFixtureMarker("IMF_PINYIN_DOUBLE_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_PINYIN_FIXTURE")=="1" && !reportedPinyinRepeat && t && !strcmp(t,"PINYIN REPEAT PASS")){reportedPinyinRepeat=true;reportFixtureMarker("IMF_PINYIN_REPEAT_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_PINYIN_FIXTURE")=="1" && !reportedPinyinEmpty && t && !strcmp(t,"PINYIN EMPTY PASS")){reportedPinyinEmpty=true;reportFixtureMarker("IMF_PINYIN_EMPTY_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_GENERIC_SCALAR_DELETE_FIXTURE")=="1" && !reportedScalarDelete && t && !strcmp(t,"SCALAR DELETE PASS")){reportedScalarDelete=true;reportFixtureMarker("IMF_SCALAR_DELETE_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_GENERIC_SCALAR_DELETE_FIXTURE")=="1" && !reportedScalarDeleteSecond && t && !strcmp(t,"SCALAR DELETE SECOND PASS")){reportedScalarDeleteSecond=true;reportFixtureMarker("IMF_SCALAR_DELETE_SECOND_DOM_PASS\n");}
            if(qgetenv("BB10_RESEARCH_IME_GENERIC_SCALAR_REGION_FIXTURE")=="1" && !reportedScalarRegionGeneric && t && !strcmp(t,"SCALAR REGION GENERIC PASS")){reportedScalarRegionGeneric=true;reportFixtureMarker("IMF_SCALAR_REGION_GENERIC_DOM_PASS\n");}
            if(!m_focusObserved && t && !strcmp(t,"INPUT FOCUS")){m_focusObserved=true;puts("TRACE web form focused");}
            if(!m_submitObserved && t && !strcmp(t,"FORM SUBMITTED")){m_submitObserved=true;printf("TRACE web form submitted view_focused=%d address_focused=%d\n",m_control->isFocused(),m_address->isFocused());}
            if(qgetenv("BB10_RESEARCH_IMF_ALT_EXPERIMENT")=="1" && m_engine->native_key_callbacks && m_engine->native_key_match){
                unsigned count=m_engine->native_key_callbacks(m_browser);if(count!=m_altCallbackCount){m_altCallbackCount=count;printf("TRACE IMF ALT callbacks=%u match_mask=%u\n",count,m_engine->native_key_match(m_browser));}
            }
        }
        if(m_selftest && m_browser && m_testPhase==3 && qgetenv("BB10_RESEARCH_EXPECT_TLS_REJECT")=="1" && (m_engine->tls_errors(m_browser)&1u)){
            puts("PASS sandbox rejected public HTTPS with unrelated CA");finishTest();return;
        }
        if(qgetenv("BB10_RESEARCH_JS_BENCH")=="1" && m_browser && m_attached && m_control->isBoundToWindow() && m_engine->finished(m_browser) && m_engine->frames(m_browser)){
            const char* title=m_engine->title(m_browser);
            if(title && !strncmp(title,"JSBENCH:",8)){
                printf("JSBENCH %s\n",title+8);finishTest();return;
            }
        }
        if(qgetenv("BB10_RESEARCH_WASM_TEST")=="1" && m_browser && m_attached && m_control->isBoundToWindow() && m_engine->finished(m_browser) && m_engine->frames(m_browser)){
            const char* title=m_engine->title(m_browser);
            if(title && !strncmp(title,"WASMTEST:",9) && strstr(title,"moduleworker=") && !strstr(title,"moduleworker=wait")){
                printf("WASMTEST %s\n",title+9);finishTest();return;
            }
        }
        if(m_selftest && m_browser && m_attached && m_control->isBoundToWindow() && m_engine->finished(m_browser) && m_engine->frames(m_browser)){
            const char* title=m_engine->title(m_browser);
            if(m_idleTest && title && !strcmp(title,"IDLE READY")){
                long long wall=monotonicMilliseconds(),cpu=processCpuMicroseconds();
                if(cpu<0){puts("FAIL process CPU timer");QCoreApplication::exit(11);return;}
                if(m_testPhase==0){m_tapStart=wall;m_cpuStart=cpu;m_testPhase=1;}
                else if(wall-m_tapStart>=5000){printf("IDLE_PROFILE interval_ms=%d wall_ms=%lld cpu_us=%lld\n",m_testPhase==1?10:5,wall-m_tapStart,cpu-m_cpuStart);if(m_testPhase==1){m_timer->start(5);m_tapStart=wall;m_cpuStart=cpu;m_testPhase=2;}else{puts("PASS idle pump CPU comparison completed");finishTest();}}
                return;
            }
            if(m_perfTest){
                if(qgetenv("BB10_RESEARCH_FOREGROUND_TEST")=="1"){
                    if(!applicationIsForeground())return;
                    if(!m_foregroundPerfStarted){m_foregroundPerfStarted=true;m_testFrames=m_engine->frames(m_browser);traceApplicationState("perf_begin");m_engine->load_html(m_browser,scrollFixture);return;}
                }
                unsigned callbacks=0,offset=0;if(title && sscanf(title,"SCROLL:%u:%u",&callbacks,&offset)==2 && callbacks && offset){
                    unsigned current=m_engine->frames(m_browser);
                    if(m_perfTest==2){
                        printf("PUMP_COMPARISON interval_ms=%d duration_ms=3000 animation_callbacks=%u rendered_frames=%u offset=%u\n",m_testPhase%2?5:10,callbacks,current-m_testFrames,offset);
                        if(++m_testPhase<4){m_timer->start(m_testPhase%2?5:10);m_testFrames=current;m_engine->load_html(m_browser,scrollFixture);}
                        else{traceApplicationState("perf_end");m_foregroundPerfStarted=false;puts("PASS alternating pump scroll comparison completed");finishTest();}
                    }else{printf("SCROLL_PROFILE duration_ms=3000 animation_callbacks=%u rendered_frames=%u offset=%u\n",callbacks,current,offset);traceApplicationState("perf_end");m_foregroundPerfStarted=false;puts("PASS synthetic scroll performance fixture completed");finishTest();}
                }return;
            }
            if(m_modeTest){
                unsigned width=0;
                if(m_testPhase==0 && title && sscanf(title,"MOBILE:%u",&width)==1 && width){m_mobileWidth=width;toggleDesktop();m_testPhase=1;}
                else if(m_testPhase==1 && title && sscanf(title,"DESKTOP:%u",&width)==1 && width>m_mobileWidth){printf("MODE mobile_width=%u desktop_width=%u\n",m_mobileWidth,width);toggleDesktop();m_testPhase=2;}
                else if(m_testPhase==2 && title && sscanf(title,"MOBILE:%u",&width)==1 && width==m_mobileWidth){puts("PASS mobile default and desktop mode UA and viewport switched and restored");finishTest();}
                return;
            }
            if(m_asyncTest){
                if(qgetenv("BB10_RESEARCH_IME_STYLE_FIXTURE")=="1"){
                    if(!applicationIsForeground()){if(!m_cursorWaitReported){m_cursorWaitReported=true;traceApplicationState("style_wait");}return;}
                    if(!m_cursorBeginReported){m_cursorBeginReported=true;traceApplicationState("style_begin");}
                    if(m_testPhase==0 && title && !strcmp(title,"ASYNC READY")){
                        TouchEvent down(TouchType::Down,40,40,40,40,40,40,m_control),up(TouchType::Up,40,40,40,40,40,40,m_control);
                        touched(&down);touched(&up);m_testPhase=1;
                    }else if(m_testPhase==1 && title && !strcmp(title,"ASYNC FOCUS") && m_control->isFocused()){
                        if(m_engine->ime_update(m_browser,"a\xf0\x9f\x98\x80" "b",4)){puts("STYLE_FIXTURE initial preedit queued");m_testPhase=2;}
                    }else if(m_testPhase==2 && title && !strcmp(title,"STYLE 1")){
                        if(m_engine->ime_style_fixture(m_browser,1)){puts("STYLE_FIXTURE red queued");m_testPhase=3;}
                    }else if(m_testPhase==3 && title && !strcmp(title,"STYLE 2")){
                        if(m_engine->ime_style_fixture(m_browser,1)){puts("STYLE_FIXTURE identical red queued");m_tapStart=monotonicMilliseconds();m_testPhase=4;}
                    }else if(m_testPhase==4 && title && !strcmp(title,"STYLE 2") && monotonicMilliseconds()-m_tapStart>=1000){
                        if(m_engine->ime_style_fixture(m_browser,2)){puts("STYLE_FIXTURE blue queued after unchanged fast path");m_testPhase=5;}
                    }else if(m_testPhase==5 && title && !strcmp(title,"STYLE 3")){
                        traceApplicationState("style_end");puts("PASS synthetic preedit style changes reached DOM; identical style suppressed; no native IMF or pixel rendering");finishTest();
                    }
                    return;
                }
                if(qgetenv("BB10_RESEARCH_CURSOR_FIXTURE")=="1"){
                    if(!applicationIsForeground()){if(!m_cursorWaitReported){m_cursorWaitReported=true;traceApplicationState("cursor_wait");}return;}
                    if(!m_cursorBeginReported){m_cursorBeginReported=true;traceApplicationState("cursor_begin");}
                    if(m_testPhase==0 && title && !strcmp(title,"ASYNC READY")){
                        TouchEvent down(TouchType::Down,40,40,40,40,40,40,m_control),up(TouchType::Up,40,40,40,40,40,40,m_control);
                        touched(&down);touched(&up);m_testPhase=1;
                    }else if(m_testPhase==1 && title && !strcmp(title,"ASYNC FOCUS") && m_control->isFocused()){
                        uint64_t epoch=0;uint32_t pid=(uint32_t)getpid(),component=0xfffffffeu;
                        m_asyncQueue=m_engine->async_ime_open(m_browser,&epoch);
                        if(!m_asyncQueue || !epoch || !m_engine->ime_route_register(m_asyncQueue,epoch,pid,component)){puts("FAIL cursor fixture route open");QCoreApplication::exit(22);return;}
                        m_routeActive=true;
                        if(!m_engine->imf_cursor_fixture(pid,component,1)){puts("FAIL cursor fixture end enqueue");QCoreApplication::exit(23);return;}
                        puts("CURSOR_FIXTURE first native-shaped callback queued");m_testPhase=2;
                    }else if(m_testPhase==2 && title && !strcmp(title,"CURSOR 4")){
                        puts("CURSOR_FIXTURE first DOM cursor observed");
                        if(!m_engine->imf_cursor_fixture((uint32_t)getpid(),0xfffffffeu,0)){puts("FAIL cursor fixture start enqueue");QCoreApplication::exit(24);return;}
                        puts("CURSOR_FIXTURE same text, native-shaped start queued");m_testPhase=3;
                    }else if(m_testPhase==3 && title && !strcmp(title,"CURSOR 0")){
                        if(m_engine->imf_cursor_fixture((uint32_t)getpid(),0xfffffffeu,2) || !m_engine->ime_route_retire((uint32_t)getpid(),0xfffffffeu) || !m_engine->async_ime_close(m_asyncQueue)){puts("FAIL cursor fixture route close");QCoreApplication::exit(25);return;}
                        m_routeActive=false;m_asyncQueue=0;
                        traceApplicationState("cursor_end");puts("PASS synthetic native-shaped preedit callback moved DOM cursor 4 to 0; no system IMF input");finishTest();
                    }
                    return;
                }
                if(qgetenv("BB10_RESEARCH_FOREGROUND_TEST")=="1" && !m_foregroundPerfStarted){
                    if(!applicationIsForeground())return;
                    m_foregroundPerfStarted=true;traceApplicationState("ime_begin");
                }
                if(m_testPhase==0 && title && !strcmp(title,"ASYNC READY")){
                    TouchEvent down(TouchType::Down,40,40,40,40,40,40,m_control),up(TouchType::Up,40,40,40,40,40,40,m_control);
                    touched(&down);touched(&up);m_testPhase=1;
                }else if(m_testPhase==1 && title && !strcmp(title,"ASYNC FOCUS") && m_control->isFocused()){
                    if(m_engine->ime_update(m_browser,"warmup",6))m_testPhase=2;
                }else if(m_testPhase==2 && title && !strcmp(title,"ASYNC WARM")){
                    uint64_t epoch=0;if(!m_engine->ime_commit(m_browser,"")){puts("FAIL async warmup commit");QCoreApplication::exit(6);return;}
                    m_asyncQueue=m_engine->async_ime_open(m_browser,&epoch);if(!m_asyncQueue || !epoch){puts("FAIL async IME open");QCoreApplication::exit(7);return;}
                    uint32_t pid=(uint32_t)getpid(),component=0xfffffffeu;if(!m_engine->ime_route_register(m_asyncQueue,epoch,pid,component)){puts("FAIL synthetic session register");QCoreApplication::exit(8);return;}m_routeActive=true;
                    AsyncIMEWorker worker={m_engine,pid,component,0};pthread_t thread;
                    if(pthread_create(&thread,NULL,sendAsyncIME,&worker)){puts("FAIL async IME worker create");QCoreApplication::exit(8);return;}
                    pthread_join(thread,NULL);if(!worker.ok){puts("FAIL async IME worker post");QCoreApplication::exit(9);return;}
                    if(!m_engine->ime_route_retire(pid,component)){puts("FAIL synthetic session retire");QCoreApplication::exit(9);return;}m_routeActive=false;
                    const uint32_t stale[]={'x'};if(m_engine->ime_route_post(pid,component,1,stale,1,0)){puts("FAIL stale synthetic session accepted");QCoreApplication::exit(9);return;}m_testPhase=3;
                }else if(m_testPhase==3 && title && !strcmp(title,"ASYNC PASS")){
                    if(!m_engine->async_ime_close(m_asyncQueue)){puts("FAIL async IME close");QCoreApplication::exit(10);return;}
                    m_asyncQueue=0;puts("PASS sandbox worker-thread IME preedit and Chinese commit reached WebKit in order");puts("PASS synthetic session route rejected callback after retirement");
                    if(qgetenv("BB10_RESEARCH_IMF_KEY_FIXTURE")=="1"){
                        if(!m_engine->native_key_fixture || !m_engine->native_key_callbacks || !m_engine->native_key_match || !m_engine->native_key_fixture(m_browser)){puts("FAIL foreground IMF key fixture transfer");QCoreApplication::exit(14);return;}
                        m_tapStart=monotonicMilliseconds();m_testPhase=4;
                    }else finishTest();
                }else if(m_testPhase==4){
                    if(title && !strcmp(title,"NATIVE INPUT OBSERVED"))m_nativeInputObserved=true;
                    if(monotonicMilliseconds()-m_tapStart>=1500){
                        printf("IMF_KEY_FOREGROUND callbacks=%u match_mask=%u native_input=%d\n",m_engine->native_key_callbacks(m_browser),m_engine->native_key_match(m_browser),m_nativeInputObserved);traceApplicationState("ime_end");m_foregroundPerfStarted=false;
                        puts("PASS foreground IMF key fixture transfer; callback not required");finishTest();
                    }
                }
                return;
            }
            if(m_tapTest){
                if(qgetenv("BB10_RESEARCH_FOREGROUND_TEST")=="1" && !applicationIsForeground())return;
                if(m_testPhase==0 && title && !strcmp(title,"TAP READY")){
                    traceApplicationState("first_begin");
                    m_tapStart=monotonicMilliseconds();
                    TouchEvent down(TouchType::Down,40,40,40,40,40,40,m_control),up(TouchType::Up,40,40,40,40,40,40,m_control);
                    touched(&down);touched(&up);m_testPhase=1;
                } else if(m_testPhase==1 && title && qgetenv("BB10_RESEARCH_REPEAT_TAP")=="1" && !strcmp(title,"LINK CLICK 1")){
                    traceApplicationState("second_begin");
                    printf("REPEAT_TAP first_delay_ms=%lld\n",monotonicMilliseconds()-m_tapStart);m_tapStart=monotonicMilliseconds();
                    TouchEvent down(TouchType::Down,40,40,40,40,40,40,m_control),up(TouchType::Up,40,40,40,40,40,40,m_control);
                    touched(&down);touched(&up);m_testPhase=6;
                } else if((m_testPhase==1 || m_testPhase==6) && title && (!strcmp(title,"LINK CLICK") || !strcmp(title,"LINK CLICK 2"))){
                    traceApplicationState("link_end");
                    if(m_testPhase==6)printf("REPEAT_TAP second_delay_ms=%lld\n",monotonicMilliseconds()-m_tapStart);
                    if(qgetenv("BB10_RESEARCH_TOUCH_TRACE")=="1")printf("TOUCH_TITLE time_ms=%lld kind=link\n",monotonicMilliseconds());
                    printf("PASS unmodified link click from Cascades touch delay_ms=%lld\n",monotonicMilliseconds()-m_tapStart);m_tapStart=monotonicMilliseconds();
                    TouchEvent down(TouchType::Down,40,160,40,160,40,160,m_control),up(TouchType::Up,40,160,40,160,40,160,m_control);
                    touched(&down);touched(&up);m_testPhase=2;
                } else if(m_testPhase==2 && title && !strcmp(title,"INPUT FOCUS") && m_control->isFocused()){
                    if(qgetenv("BB10_RESEARCH_TOUCH_TRACE")=="1")printf("TOUCH_TITLE time_ms=%lld kind=input\n",monotonicMilliseconds());
                    printf("PASS unmodified input focused by touch delay_ms=%lld\n",monotonicMilliseconds()-m_tapStart);
                    KeyEvent down('a','a',true,false,false,false,0),up('a','a',false,false,false,false,0);
                    keyed(&down);keyed(&up);m_testPhase=3;
                } else if(m_testPhase==3 && title && !strcmp(title,"INPUT a")){
                    puts("PASS unmodified input focused by touch and received key");
                    KeyEvent down(KEYCODE_BACKSPACE,8,true,false,false,false,0),up(KEYCODE_BACKSPACE,8,false,false,false,false,0);
                    keyed(&down);keyed(&up);m_testPhase=4;
                } else if(m_testPhase==4 && title && !strcmp(title,"INPUT EMPTY")){
                    puts("PASS Q10 physical backspace codes deleted web input");
                    KeyEvent down(KEYCODE_RETURN,13,true,false,false,false,0),up(KEYCODE_RETURN,13,false,false,false,false,0);
                    keyed(&down);keyed(&up);m_testPhase=5;
                } else if(m_testPhase==5 && title && !strcmp(title,"FORM SUBMITTED") && m_control->isFocused()){
                    puts("PASS Q10 Enter codes submitted form and kept web focus");finishTest();
                }
                return;
            }
            unsigned char pixel[4]={0,0,0,0};int visible=0;
            bool sampled=m_engine->sample(m_browser,pixel,&visible);
            bool color=sampled && pixel[1]==120 && pixel[3]==255 && ((pixel[0]==240 && pixel[2]==1)||(pixel[0]==1 && pixel[2]==240));
            if(m_testPhase==0 && title && !strcmp(title,"CASCADE HOST OK") && visible && color){
                puts("PASS Cascades control bound, visible and rendered known WebKit page pixels");
                TouchEvent down(TouchType::Down,40,40,40,40,40,40,m_control),up(TouchType::Up,40,40,40,40,40,40,m_control);
                touched(&down);touched(&up);m_testPhase=1;
            } else if(m_testPhase==1 && title && !strcmp(title,"HOST FOCUS") && m_control->isFocused()){
                KeyEvent down('a','a',true,false,false,false,0),up('a','a',false,false,false,false,0);
                keyed(&down);keyed(&up);m_testPhase=2;
            } else if(m_testPhase==2 && title && !strcmp(title,"HOST KEY a")){
                puts("PASS synthetic Cascades touch and QNX key events reached WebKit form");
                if(m_httpsTest){char uri[160];snprintf(uri,sizeof(uri),"https://example.com/?bb10-host=%ld-%ld",(long)time(NULL),(long)getpid());m_testFrames=m_engine->frames(m_browser);m_testPhase=3;m_address->setText(QString::fromLatin1(uri));navigate();}
                else finishTest();
            } else if(m_testPhase==3 && qgetenv("BB10_RESEARCH_EXPECT_TLS_REJECT")!="1" && title && !strcmp(title,"Example Domain") && m_engine->frames(m_browser)>m_testFrames && visible){
                puts("PASS Cascades host loaded public HTTPS and received a new visible child frame");finishTest();
            }
        }
    }
    void finishTest(){
        m_selftest=false;
        if(qgetenv("BB10_RESEARCH_HOLD_DISPLAY")=="1"){
            puts("sandbox diagnostic holding display for capture");
            QTimer::singleShot(30000,QCoreApplication::instance(),SLOT(quit()));
        }else QCoreApplication::exit(0);
    }
    void timeout(){if(m_selftest){unsigned char p[4]={0,0,0,0};int visible=0;int sampled=m_browser && m_engine->sample(m_browser,p,&visible);const char* title=m_browser?m_engine->title(m_browser):0;printf("FAIL Cascades host timeout phase=%d created=%d attached=%d bound=%d focused=%d sampled=%d visible=%d pixel=%u,%u,%u,%u title=%s\n",m_testPhase,!!m_browser,m_attached,m_control->isBoundToWindow(),m_control->isFocused(),sampled,visible,p[0],p[1],p[2],p[3],title?title:"(none)");m_selftest=false;QCoreApplication::exit(5);}}
    void navigate(){if(m_address)navigateText(m_address->text());}
    void navigateText(const QString& input){
        /* Address or search: see bb10-address-input.h. The result is still
         * validated by QUrl before loading. */
        QByteArray typed=input.toUtf8();char resolved[4096];
        BB10AddressKind kind=bb10_address_resolve(typed.constData(),m_searchTemplate.isEmpty()?0:m_searchTemplate.constData(),resolved,sizeof(resolved));
        if(kind==BB10_ADDRESS_NONE && input.trimmed().isEmpty())return;
        QUrl url=kind==BB10_ADDRESS_NONE?QUrl():QUrl::fromEncoded(QUrl(QString::fromUtf8(resolved)).toEncoded(),QUrl::StrictMode);
        if(!url.isValid() || url.host().isEmpty() || (url.scheme()!="http" && url.scheme()!="https")){
            if(m_shell)m_shell->setErrorMessage(tr("Please enter a valid address"));return;
        }
        QByteArray uri=url.toEncoded();
        if(m_navigationTiming && m_shell && !m_shell->incognito())
            printf("ADDRESS_SUBMIT time_ms=%lld ready=%d\n",monotonicMilliseconds(),!!m_browser);
        if(m_library && m_library->isVisible())m_library->hide();
        /* A navigation abandons the gesture that started it. */
        endTouchGesture("navigate");
        m_restoreAfterAttach=false;
        if(m_shell && !m_browser && !m_sessionGeneration && !m_failed && m_shell->homeVisible()){
            m_framesBeforeInitialCommit=0;
            m_shell->showInitialLoad(url.host());
        }
        if(m_shell){printf("SHELL_TRACE navigate browser=%d attached=%d bound=%d\n",!!m_browser,m_attached,m_control->isBoundToWindow());m_shellFrameReported=false;m_shell->setErrorMessage(QString());m_shell->setLoading(true);m_shell->setAddressText(url.toString());m_pendingUri=uri;m_shell->setHomeVisible(false);}
        /* Showing the view can synchronously trigger layoutChanged, which may
         * have already consumed this pending request. Avoid navigating twice. */
        m_activeTabHasPage=true;m_restoreLoad=false;
        if(m_browser && !sessionWindowPending() && (!m_shell || !m_pendingUri.isEmpty())){m_engine->load(m_browser,uri.constData());m_pendingUri.clear();}
        else if(m_shell)QTimer::singleShot(10000,this,SLOT(checkPendingNavigation()));
        /* A submitted address leaves the text field focused. The page would
         * then own nothing (forwarded=0), so its first tap would only move
         * focus back, and with the input system on the keyboard would stay up
         * over a page the user already left. Hand input back to the page on
         * the next event-loop turn rather than inside the submit signal. */
        if(m_shell && !m_shell->homeVisible() && m_owner!=OwnerWeb)QTimer::singleShot(0,this,SLOT(shellRestoreWebFocus()));
    }
    void checkPendingNavigation(){if(m_shell && !m_pendingUri.isEmpty() && !m_browser)m_shell->setErrorMessage(tr("The page cannot be opened right now"));}
    /* A link with a scheme no engine can render (baiduboxapp:// from Baidu's
     * results, intent://, mailto:) is refused inside the engine. Say so once
     * instead of leaving the tap looking broken, and let the message fade so it
     * does not outlive the moment. */
    void checkBlockedNavigation(){
        if(!m_browser || !m_shell)return;
        /* An "open in app" link whose real destination is a web page: show the
         * page instead of telling the user an app is missing. */
        if(m_engine->unwrap_serial && m_engine->unwrap_uri){
            unsigned unwrapped=m_engine->unwrap_serial(m_browser);
            if(unwrapped && unwrapped!=m_unwrapSeen){
                m_unwrapSeen=unwrapped;
                QString target=QString::fromUtf8(m_engine->unwrap_uri(m_browser));
                if(!m_shell->incognito())printf("SHELL_UNWRAP target=%s\n",qPrintable(target));
                if(!target.isEmpty()){
                    QByteArray uri=target.toUtf8();
                    m_shell->setAddressText(target);
                    m_shell->setHomeVisible(false);
                    m_shell->setLoading(true);
                    m_loadStart=monotonicMilliseconds();
                    /* An "open in app" link whose real destination is a web
                     * page: open the page and say so, instead of silently
                     * switching (the user should know the app scheme was
                     * refused and the web version substituted). */
                    m_blockedNotice=tr("This link needs another app; opening the web page instead");
                    m_shell->setErrorMessage(m_blockedNotice);
                    QTimer::singleShot(5000,this,SLOT(clearBlockedNotice()));
                    m_engine->load(m_browser,uri.constData());
                    syncShellCapabilities();
                }
            }
        }
        if(!m_engine->blocked_serial || !m_engine->blocked_uri)return;
        unsigned serial=m_engine->blocked_serial(m_browser);
        if(!serial || serial==m_blockedSeen)return;
        m_blockedSeen=serial;
        QString uri=QString::fromUtf8(m_engine->blocked_uri(m_browser));
        int colon=uri.indexOf(':');
        QString scheme=(colon>0?uri.left(colon):uri).toLower();
        if(!m_shell->incognito())printf("SHELL_BLOCKED scheme=%s serial=%u uri=%s\n",qPrintable(scheme),serial,qPrintable(uri));
        m_blockedNotice=tr("This link opens another app: %1").arg(scheme);
        m_shell->setErrorMessage(m_blockedNotice);
        QTimer::singleShot(5000,this,SLOT(clearBlockedNotice()));
    }
    void shellVisibility(bool visible){if(m_shell)printf("SHELL_TRACE visibility desired=%d browser=%d attached=%d bound=%d\n",visible,!!m_browser,m_attached,m_control->isBoundToWindow());if(m_browser){setInputOwner(visible && !sessionWindowPending()?OwnerWeb:OwnerBackground,"page-visibility");if((!visible || (m_attached && !sessionWindowPending())) && !m_engine->visible(m_browser,visible?1:0))puts("FAIL updating research child visibility");}}
    /* Copy the engine's pending dialog right after iterating; its strings are
     * only valid until the next iterate or answer. */
    void syncScriptDialog(){
        BB10ScriptDialogRequest request;
        if(m_browser && m_engine->dialog_peek){
            int type=0,offer=0;const char* message=0;const char* defaultText=0;
            unsigned serial=m_engine->dialog_peek(m_browser,&type,&message,&defaultText,&offer);
            if(serial==m_dialogs->serial())return;
            if(serial){printf("SCRIPT_DIALOG show serial=%u type=%d offer_suppress=%d\n",serial,type,offer);request.serial=serial;request.type=type;request.message=QString::fromUtf8(message?message:"");request.defaultText=QString::fromUtf8(defaultText?defaultText:"");request.offerSuppress=offer!=0;}
        }
        m_dialogs->sync(request);
    }
    /* Diagnostic only: the built-in page loads through the same deferred
     * shell path as a typed address; its URI stays about:blank. */
    void openDialogFixture(){
        puts("SCRIPT_DIALOG fixture opening");
        m_shell->setErrorMessage(QString());m_shell->setAddressText(QString::fromUtf8("对话框诊断（内置页面）"));
        m_pendingHtml=m_fccTest?
            "<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'>"
            "<style>body{margin:0;background:#e1f3ef;font:24px sans-serif}p{margin:36px}"
            "input{position:absolute;left:60px;top:276px;width:600px;height:58px;"
            "box-sizing:border-box;padding:0 8px;border:1px solid #aaa;font:28px sans-serif;background:#eee}"
            "#b{top:470px}#c{top:587px}</style>"
            "<p>WPE source page</p><p id=status>Waiting for focus</p>"
            "<p id=article>English brown words &#20013;&#25991;. The next sentence.</p>"
            "<input id=a value='The quick brown fox jumps over the lazy dog'>"
            "<input id=b value='Another text field'>"
            "<input id=c value='Less room below this field'>"
            "<script>if(location.hash==='#fcc-auto')document.getElementById('a').focus();"
            "setInterval(()=>{const e=document.activeElement;"
            "const s=document.getElementById('status');"
            "const selected=getSelection(),n=document.getElementById('article').firstChild;"
            "const caption=!selected.isCollapsed?(selected.anchorNode===n&&selected.focusNode===n?"
            "'WPE range '+selected.getRangeAt(0).startOffset+'-'+selected.getRangeAt(0).endOffset:'WPE document range'):"
            "'WPE focus '+e.id+' caret '+e.selectionStart+'-'+e.selectionEnd;"
            "if(s.textContent!==caption)s.textContent=caption;"
            "if(document.title!==caption)document.title=caption},100)</script>":dialogFixture;
        if(m_fccBridgeSelftest)
            m_pendingHtml.replace("if(location.hash==='#fcc-auto')", "");
        m_shell->setHomeVisible(false);
        if(m_browser && !m_pendingHtml.isEmpty() && !sessionWindowPending()){QByteArray html=m_pendingHtml;m_pendingHtml.clear();m_engine->load_html(m_browser,html.constData());}
    }

    void beginPageWord()
    {
        // Cancel the contact WPE saw on down before applying the DOM range.
        // Even when the word is in a link, release only completes selection.
        m_engine->touch(m_browser,3,m_sequence,m_touchLastX,m_touchLastY);
        closePageWordNative();
        m_pageWordTracking=true;
        m_pageWordPending=m_sequence;
        m_pageWordCommit=m_engine->commit_serial(m_browser);
        m_pageWordSentX=(int)m_touchDownX;m_pageWordSentY=(int)m_touchDownY;
        m_pageWordDeadline=monotonicMilliseconds()+650;
        m_pageWordHoldStage=0;
        m_pageWordNextStageAt=0;
        m_pageWordDragging=false;
        m_engine->apply_page_word(m_browser,m_sequence);
    }

    void pageWordPump()
    {
        if(!m_pageGripHit[0])return;
        const long long now=monotonicMilliseconds();
        if(m_pageWordShareDeadline && now>=m_pageWordShareDeadline){
            m_pageWordShareDeadline=0;
            m_pageWordShare->deleteLater();
            m_pageWordShare=0;
        }
        if(!webInteractionAllowed()){
            closePageWordNative();
            m_pageWordPending=0;
            return;
        }
        if((m_pageWordNativeSerial || m_pageWordMenuSerial) && m_engine->commit_serial(m_browser)!=m_pageWordCommit)
            closePageWordNative();
        pumpPageWordAction(now);
        pumpPageGrip();
        refreshPageGripGeometry(now);
        if(m_contact && !m_touchMoved && !m_pageWordTracking){
            const long long held=now-m_contactStart;
            if(!m_pageWordPrepared && held>=330){
                m_pageWordPrepared=true;
                m_engine->prepare_page_word(m_browser,(int)m_touchDownX,(int)m_touchDownY,m_sequence);
            }else if(m_pageWordPrepared && held>=500 &&
                m_engine->page_word_status(m_browser,m_sequence)==1){
                beginPageWord();
            }
        }
        if(!m_pageWordPending)return;
        const int status=m_engine->page_word_status(m_browser,m_pageWordPending);
        if(status==0 || (status<0 && now>=m_pageWordDeadline) ||
            m_engine->commit_serial(m_browser)!=m_pageWordCommit){
            m_pageWordPending=0;
            return;
        }
        if(status!=2)return;

        const int x=(int)m_touchLastX,y=(int)m_touchLastY;
        if(qAbs(x-m_touchDownX)>16 || qAbs(y-m_touchDownY)>16)
            m_pageWordDragging=true;
        if(m_pageWordDragging && (qAbs(x-m_pageWordSentX)>=6 || qAbs(y-m_pageWordSentY)>=6)){
            m_pageWordSentX=x;m_pageWordSentY=y;
            m_pageWordDeadline=now+650;
            m_engine->extend_page_word(m_browser,x,y,m_pageWordPending);
        }else if(m_contact && !m_pageWordDragging && m_pageWordHoldStage<3 && m_engine->expand_page_word){
            // Give every range a full second after WebKit confirms it is active.
            if(!m_pageWordNextStageAt)m_pageWordNextStageAt=now+1000;
            else if(now>=m_pageWordNextStageAt){
                m_pageWordNextStageAt=0;
                m_pageWordDeadline=now+650;
                ++m_pageWordHoldStage;
                m_engine->expand_page_word(m_browser,m_pageWordPending,m_pageWordHoldStage);
                if(m_touchTrace)printf("PAGE_WORD hold stage=%u elapsed=%lld\n",m_pageWordHoldStage,now-m_contactStart);
            }
        }else if(!m_contact){
            if(!m_pageWordNativeRequested){
                m_pageWordNativeRequested=true;
                m_pageWordDeadline=now+650;
                m_engine->page_word_native(m_browser,m_pageWordPending);
                return;
            }
            char packet[24576];
            if(m_engine->page_word_native_result(m_browser,m_pageWordPending,packet,sizeof(packet))){
                const unsigned serial=m_pageWordPending;
                m_pageWordPending=0;
                const QList<QByteArray> fields=QByteArray(packet).split('|');
                if(setPageGripGeometry(fields)){
                    m_pageWordNativeSerial=serial;
                    if(!m_pageGripAssetChecked){
                        m_pageGripAssetChecked=true;
                        Image knob=stockPageGrip();
                        m_pageGripAssetAvailable=!knob.isNull();
                        if(m_pageGripAssetAvailable)for(int i=0;i<2;++i)m_pageGripMarker[i]->setImage(knob);
                    }
                    m_pageGripDirect=m_pageGripAssetAvailable;
                    positionPageGrips();
                    showPageWordMenu(serial,m_pageWordMenuAnchor);
                }else if(fields.size()==5 && fields[0]=="menu"){
                    showPageWordMenu(serial,pageWordMenuAnchor(fields,1));
                }
            }else if(now>=m_pageWordDeadline){
                m_pageWordPending=0;
            }
        }
    }

    bool setPageGripGeometry(const QList<QByteArray>& fields)
    {
        if(fields.size()!=11 || fields[0]!="grips")return false;
        for(int i=0;i<2;++i){
            const int k=1+3*i;
            m_pageGripLine[i]=QRectF(fields[k].toDouble(),fields[k+1].toDouble(),0,fields[k+2].toDouble());
        }
        m_pageWordMenuAnchor=pageWordMenuAnchor(fields,7);
        return true;
    }

    void refreshPageGripGeometry(long long now)
    {
        if(!m_pageGripDirect || !m_pageWordNativeSerial || m_pageGripSide>=0 || m_pinchPreview)return;
        if(m_gripGeometryInFlight){
            char packet[256];
            if(m_engine->page_word_native_result(m_browser,m_pageWordNativeSerial,packet,sizeof(packet))){
                m_gripGeometryInFlight=false;
                if(!*packet){closePageWordNative();return;}
                const QList<QByteArray> fields=QByteArray(packet).split('|');
                if(setPageGripGeometry(fields))positionPageGrips();
                else if(fields.value(0)=="menu"){
                    for(int i=0;i<2;++i){
                        m_pageGripHit[i]->setVisible(false);
                        m_pageGripMarker[i]->setVisible(false);
                        m_pageGripStem[i]->setVisible(false);
                    }
                }
            }else return;
        }
        const unsigned frame=m_engine->frames(m_browser);
        if(now<m_nextGripQuery || (frame==m_gripGeometryFrame && m_gripViewport==m_frame.size()))return;
        m_nextGripQuery=now+32;
        m_gripGeometryFrame=frame;
        m_gripViewport=m_frame.size();
        m_gripGeometryInFlight=true;
        m_engine->page_word_native(m_browser,m_pageWordNativeSerial);
    }

    QRectF displayedGripLine(int side) const
    {
        const QRectF line=m_pageGripLine[side];
        if(!m_pinchPreview)return line;
        const qreal scale=m_shell->pinchPreviewFactor(m_pinchTarget/m_pinchScale);
        const QPointF origin=m_pinchAnchor;
        return QRectF(origin+(line.topLeft()-origin)*scale,line.size()*scale);
    }

    qreal pageGripCenterY(const QRectF& line) const
    {
        // Q10 stock TextField capture: about 94 physical pixels between
        // the start of the exposed stem and the knob centre.
        return qMin(line.bottom()+94,m_frame.height()-11);
    }

    void positionPageGrips()
    {
        if(!m_pageGripDirect)return;
        // Divide adjacent hit areas at the midpoint for short words.
        const QRectF lines[]={displayedGripLine(0),displayedGripLine(1)};
        const qreal mid=(lines[0].x()+lines[1].x())/2;
        for(int i=0;i<2;i++){
            const QRectF& line=lines[i];
            if(line.bottom()<=0 || line.top()>=m_frame.height() ||
                line.x()<0 || line.x()>m_frame.width() || m_frame.height()<22){
                m_pageGripStem[i]->setVisible(false);
                m_pageGripMarker[i]->setVisible(false);
                m_pageGripHit[i]->setVisible(false);
                continue;
            }
            qreal l=line.x()-22,r=line.x()+22;
            if(qAbs(line.y()-lines[1-i].y())<line.height()/2){
                if(line.x()<=lines[1-i].x())r=qMin(r,mid);else l=qMax(l,mid);
            }
            const qreal y=pageGripCenterY(line);
            const qreal top=qBound<qreal>(0,line.top(),y);
            m_pageGripStem[i]->setTranslationX(line.x()-1);
            m_pageGripStem[i]->setTranslationY(top);
            m_pageGripStem[i]->setPreferredSize(2,y-top);
            // Keep the touch receivers alive when the moving endpoint crosses the anchor.
            const bool showDecoration=m_pageGripSide<0 || m_pageGripReleased || i==m_pageGripSide;
            m_pageGripStem[i]->setVisible(showDecoration);
            m_pageGripMarker[i]->setTranslationX(line.x()-10.5);
            m_pageGripMarker[i]->setTranslationY(y-11);
            m_pageGripMarker[i]->setVisible(showDecoration);
            m_pageGripHit[i]->setTranslationX(l);
            const qreal hitTop=qMax<qreal>(0,y-22);
            m_pageGripHit[i]->setTranslationY(hitTop);
            m_pageGripHit[i]->setPreferredSize(qMax<qreal>(1,r-l),qMin(m_frame.height(),y+22)-hitTop);
            m_pageGripHit[i]->setVisible(true);
            if(m_pageGripTrace)printf("GRIP area %d x=%.0f..%.0f y=%.0f\n",i,l,r,y);
        }
    }

    void capturePageGrip(bb::cascades::TouchEvent* event)
    {
        if(!m_pageWordNativeSerial||!m_pageGripDirect||!event||!webInteractionAllowed())return;
        const QPoint at(qRound(event->screenX()),qRound(event->screenY()));
        if(m_pageGripTrace)printf("GRIP event down=%d up=%d cancel=%d xy=%d,%d\n",event->isDown(),event->isUp(),event->isCancel(),at.x(),at.y());
        if(event->isCancel()){
            if(m_pageGripSide>=0){m_pageGripReleased=true;positionPageGrips();pumpPageGrip();}
            return;
        }
        if(event->isDown()){
            if(m_pageGripSide>=0)return;
            int i=-1;
            qreal closest=0;
            for(int side=0;side<2;side++){
                if(!m_pageGripHit[side]->isVisible())continue;
                const QRectF line=displayedGripLine(side);
                const QPointF center(line.x(),pageGripCenterY(line));
                const QPointF delta=at-(m_frame.topLeft()+center);
                const qreal distance=delta.x()*delta.x()+delta.y()*delta.y();
                if(distance<=22*22 && (i<0||distance<closest)){i=side;closest=distance;}
            }
            if(i<0)return;
            m_gripGeometryInFlight=false;
            m_gripViewport=QSizeF();
            m_pageGripSide=i;
            refreshEngineReaders();
            m_pageGripLastScreen=at;
            m_pageGripOffset=at-QPointF(m_pageGripLine[i].x(),m_pageGripLine[i].center().y());
            m_pageGripReleased=false;
            positionPageGrips();
            dismissPageWordMenu();
            return;
        }
        if(m_pageGripSide<0 || m_pageGripReleased)return;
        if(event->isMove() && m_pageGripLastScreen==at)return;
        m_pageGripLastScreen=at;
        m_pageGripTarget=(at-m_pageGripOffset).toPoint();
        m_pageGripDirty=true;
        if(event->isUp()){m_pageGripReleased=true;positionPageGrips();}
        pumpPageGrip();
    }

    void pumpPageGrip()
    {
        if(m_pageGripSide<0||!m_pageWordNativeSerial)return;
        if(m_pageGripWaiting){
            char data[256];
            int status=m_engine->grip_result(m_browser,m_pageWordNativeSerial,data,sizeof(data));
            if(!status)return;
            m_pageGripWaiting=false;
            if(m_pageGripTrace)printf("GRIP reply status=%d geometry=%s\n",status,status>0?data:"-");
            if(status<0){closePageWordNative();return;}
            QList<QByteArray> geometry=QByteArray(data).split('|');
            if(geometry.size()==12 || (geometry.size()==6 && geometry[0]=="menu")){
                const QByteArray side=geometry.takeLast();
                if(side=="0" || side=="1")m_pageGripSide=side.toInt();
            }
            if(setPageGripGeometry(geometry))positionPageGrips();
            else if(geometry.size()==5 && geometry[0]=="menu")
                m_pageWordMenuAnchor=pageWordMenuAnchor(geometry,1);
        }
        if(m_pageGripDirty){
            m_pageGripDirty=false;
            m_pageGripWaiting=true;
            m_engine->move_grip(m_browser,m_pageWordNativeSerial,m_pageGripSide,m_pageGripTarget.x(),m_pageGripTarget.y());
        }else if(m_pageGripReleased){
            m_pageGripSide=-1;
            showPageWordMenu(m_pageWordNativeSerial,m_pageWordMenuAnchor);
        }
    }

    void closePageWordNative()
    {
        dismissPageWordMenu();
        m_pageWordActionSerial=0;
        if(!m_pageWordNativeSerial)return;
        m_pageWordNativeSerial=0;
        m_gripGeometryInFlight=false;
        m_gripViewport=QSizeF();
        m_pageGripSide=-1;
        m_pageGripWaiting=m_pageGripDirty=m_pageGripDirect=false;
        for(int i=0;i<2;++i){
            m_pageGripHit[i]->setVisible(false);
            m_pageGripMarker[i]->setVisible(false);
            m_pageGripStem[i]->setVisible(false);
        }
    }

    QRectF pageWordMenuAnchor(const QList<QByteArray>& fields,int offset) const
    {
        return QRectF(fields[offset].toDouble(),fields[offset+1].toDouble(),
            fields[offset+2].toDouble(),fields[offset+3].toDouble());
    }

    void showPageWordMenu(unsigned serial,const QRectF& bounds)
    {
        if(!m_engine->copy_page_word || !m_engine->expand_page_word ||
            !m_engine->fetch_page_word_text || !m_engine->page_word_text_result || !webInteractionAllowed())return;
        QRectF selectionArea=bounds;
        if(m_pageGripDirect){
            for(int i=0;i<2;++i){
                if(!m_pageGripHit[i]->isVisible())continue;
                const QRectF line=displayedGripLine(i);
                selectionArea=selectionArea.united(QRectF(line.x()-11,pageGripCenterY(line)-11,22,22));
            }
        }
        const QRectF visible=selectionArea.intersected(QRectF(QPointF(0,0),m_frame.size()));
        if(visible.isEmpty())return;
        const QRect anchor=visible.translated(m_frame.topLeft()).toAlignedRect();
        if(!m_pageWordMenu){
            m_pageWordMenu=new bb::PpsObject(QLatin1String("/pps/services/dialog/control"),this);
            connect(m_pageWordMenu,SIGNAL(readyRead()),this,SLOT(readPageWordMenu()));
        }
        if(!m_pageWordMenu->isOpen() && !m_pageWordMenu->open())return;
        dismissPageWordMenu();
        // TextSelectionMenu is the system's floating text toolbar.
        const QByteArray id="wpebodytsm"+QByteArray::number((int)getpid())+"-"+QByteArray::number(++m_pageWordMenuSequence);
        const QString items=m_searchTemplate.isEmpty()?QLatin1String("\"copy\",\"select_all\",\"share\""):
            QLatin1String("\"copy\",\"select_all\",\"share\",\"lookup\"");
        const QByteArray request=QString::fromLatin1(
            "msg::show\nid::%1\ndat:json:{\"className\":\"TextSelectionMenu\",\"desc_obj\":{"
            "\"items\":[%6],\"areaX\":%2,\"areaY\":%3,\"areaWidth\":%4,\"areaHeight\":%5,"
            "\"restrictLeft\":0,\"restrictTop\":0,\"restrictRight\":0,\"restrictBottom\":0}}\n")
            .arg(QString::fromLatin1(id.constData())).arg(anchor.x()).arg(anchor.y()).arg(anchor.width())
            .arg(anchor.height()).arg(items).toLatin1();
        if(!m_pageWordMenu->write(request))return;
        m_pageWordMenuId=id;
        m_pageWordMenuSerial=serial;
        if(m_touchTrace)printf("PAGE_WORD menu requested serial=%u x=%d y=%d width=%d height=%d\n",
            serial,anchor.x(),anchor.y(),anchor.width(),anchor.height());
    }

    void dismissPageWordMenu()
    {
        if(!m_pageWordMenuSerial)return;
        const QByteArray id=m_pageWordMenuId;
        m_pageWordMenuId.clear();
        m_pageWordMenuSerial=0;
        m_pageWordMenu->write("msg::cancel\ndat:json:{\"id\":\""+id+"\"}\n");
    }

    void readPageWordMenu()
    {
        bool readOk=false,decodedOk=false;
        const QByteArray message=m_pageWordMenu->read(&readOk);
        if(!readOk || !m_pageWordMenuSerial)return;
        const QVariantMap root=bb::PpsObject::decode(message,&decodedOk);
        if(!decodedOk)return;
        const QVariantMap control=root.value(QLatin1String("@control")).toMap();
        const QVariantMap data=control.value(QLatin1String("dat")).toMap();
        const QVariantMap response=data.value(QLatin1String("resp_obj")).toMap();
        if(response.isEmpty())return;
        if(control.value(QLatin1String("id")).toByteArray()!=m_pageWordMenuId)return;
        const QVariantList selected=response.value(QLatin1String("selectedIndices")).toList();
        const unsigned serial=m_pageWordMenuSerial;
        m_pageWordMenuId.clear();
        m_pageWordMenuSerial=0;
        if(selected.size()!=1 || !webInteractionAllowed() || m_engine->commit_serial(m_browser)!=m_pageWordCommit)return;
        bool indexOk=false;
        const int action=selected[0].toInt(&indexOk);
        if(!indexOk || action<PageWordCopy || action>PageWordLookup)return;
        if(m_touchTrace)printf("PAGE_WORD menu action=%d serial=%u\n",action,serial);
        if(action==PageWordCopy){
            m_engine->copy_page_word(m_browser,serial);
        }else if(action==PageWordSelectAll){
            closePageWordNative();
            m_pageWordPending=serial;
            m_pageWordNativeRequested=false;
            m_pageWordDragging=false;
            m_pageWordDeadline=monotonicMilliseconds()+650;
            m_engine->expand_page_word(m_browser,serial,3);
        }else{
            m_pageWordAction=action;
            m_pageWordActionSerial=serial;
            m_pageWordActionDeadline=monotonicMilliseconds()+650;
            m_engine->fetch_page_word_text(m_browser,serial);
        }
    }

    /* Empty fields stay in WPE. Supply their paste button through dialogservice.
     * A nonempty field uses the stock editor's own magnifier and paste menu. */
    static bool clipboardHasPlainText()
    {
        char* buffer=0;
        const unsigned size=get_clipboard_data("text/plain",&buffer);
        const bool has=size!=(unsigned)-1 && size>0 && buffer && buffer[0];
        free(buffer);
        return has;
    }

    QRectF editorCaretRect(const QList<QByteArray>& fields,qreal scale) const
    {
        const QRectF field(fields[2].toDouble()*scale,fields[3].toDouble()*scale,
            fields[4].toDouble()*scale,fields[5].toDouble()*scale);
        // A single-line field centres its one line box vertically; a textarea
        // starts at its top padding. Both are where the caret is drawn.
        const qreal font=fields[10].toDouble()*scale;
        const qreal line=fields[28]=="TEXTAREA"?
            qMax<qreal>(1,fields[33].toDouble()*scale):
            qMin(field.height(),qMax<qreal>(1,font*1.1));
        const qreal left=field.left()+(fields[13].toDouble()+fields[11].toDouble())*scale;
        const qreal top=fields[28]=="TEXTAREA"?
            field.top()+(fields[31].toDouble()+fields[29].toDouble())*scale:
            field.top()+(field.height()-line)/2;
        return QRectF(left,top,1,line);
    }

    /* Cache only the bounds for deciding whether a tap is on the focused
     * editor. WebKit hit-tests the text layout, including proportional fonts. */
    void cacheEditorFromSnapshot(const QList<QByteArray>& fields,qreal scale)
    {
        m_editorCacheField=QRectF(fields[2].toDouble()*scale,fields[3].toDouble()*scale,
            fields[4].toDouble()*scale,fields[5].toDouble()*scale);
        m_editorCacheCommit=m_engine->commit_serial?m_engine->commit_serial(m_browser):0;
        m_editorCacheValid=!m_editorCacheField.isEmpty();
    }

    /* WebKit's own caret rectangle, in the same view pixels the touch bridge
     * uses. It is exact for a filled field, where the caret sits after the text
     * and cannot be derived from the field box. Zero/empty rects happen when the
     * engine has no layout data yet; the caller then keeps the field fallback. */
    bool caretFromGeometry(QRectF* caret)
    {
        if(!m_engine->selection_geometry)return false;
        BB10SelectionGeometry geometry;
        if(!m_engine->selection_geometry(m_browser,&geometry))return false;
        if(geometry.type!=1 || !geometry.editable)return false;
        if(geometry.start_height<=0 || geometry.start_width>4)return false;
        *caret=QRectF(geometry.start_x,geometry.start_y,1,geometry.start_height);
        return true;
    }

    void showEmptyEditorPaste(unsigned serial,const QRectF& caret)
    {
        if(!m_engine->edit || !webInteractionAllowed() || !m_shell || m_shell->homeVisible() || m_shell->menuOpen())return;
        const QRect visible=QRectF(caret).intersected(QRectF(QPointF(0,0),m_frame.size()))
            .translated(m_frame.topLeft()).toAlignedRect();
        if(visible.isEmpty())return;
        if(!m_editPasteMenu){
            m_editPasteMenu=new bb::PpsObject(QLatin1String("/pps/services/dialog/control"),this);
            connect(m_editPasteMenu,SIGNAL(readyRead()),this,SLOT(readEditorPaste()));
        }
        if(!m_editPasteMenu->isOpen() && !m_editPasteMenu->open())return;
        dismissEditorPaste();
        const QByteArray id="wpeeditpaste"+QByteArray::number((int)getpid())+"-"+QByteArray::number(++m_editPasteMenuSequence);
        const QByteArray request=QString::fromLatin1(
            "msg::show\nid::%1\ndat:json:{\"className\":\"TextSelectionMenu\",\"desc_obj\":{"
            "\"items\":[\"paste\"],\"areaX\":%2,\"areaY\":%3,\"areaWidth\":%4,\"areaHeight\":%5,"
            "\"restrictLeft\":0,\"restrictTop\":0,\"restrictRight\":0,\"restrictBottom\":0}}\n")
            .arg(QString::fromLatin1(id.constData())).arg(visible.x()).arg(visible.y())
            .arg(visible.width()).arg(visible.height()).toLatin1();
        if(!m_editPasteMenu->write(request))return;
        m_editPasteMenuId=id;
        m_editPasteMenuSerial=serial;
        /* TextSelectionMenu is placed below the caret and centred on it;
         * allow a generous hit area so the page touch handler does not cancel
         * the dialog before the system reports the selected button. */
        m_editPasteMenuHit=QRectF(caret.x()-80,caret.bottom()+10,160,160)
            .intersected(QRectF(QPointF(),m_frame.size()));
        m_editPasteCommit=m_engine->commit_serial(m_browser);
        printf("PASTE_MENU show x=%d y=%d w=%d h=%d hit=[%.0f,%.0f,%.0f,%.0f] source=empty-field\n",
            visible.x(),visible.y(),visible.width(),visible.height(),
            m_editPasteMenuHit.x(),m_editPasteMenuHit.y(),
            m_editPasteMenuHit.width(),m_editPasteMenuHit.height());
    }

    void dismissEditorPaste()
    {
        if(!m_editPasteMenuSerial)return;
        const QByteArray id=m_editPasteMenuId;
        m_editPasteMenuId.clear();
        m_editPasteMenuSerial=0;
        m_editPasteMenuHit=QRectF();
        m_editPasteMenu->write("msg::cancel\ndat:json:{\"id\":\""+id+"\"}\n");
        puts("PASTE_MENU hide");
    }

    void readEditorPaste()
    {
        bool readOk=false,decodedOk=false;
        const QByteArray message=m_editPasteMenu->read(&readOk);
        if(!readOk || !m_editPasteMenuSerial)return;
        const QVariantMap root=bb::PpsObject::decode(message,&decodedOk);
        if(!decodedOk)return;
        const QVariantMap control=root.value(QLatin1String("@control")).toMap();
        const QVariantMap data=control.value(QLatin1String("dat")).toMap();
        const QVariantMap response=data.value(QLatin1String("resp_obj")).toMap();
        if(response.isEmpty())return;
        if(control.value(QLatin1String("id")).toByteArray()!=m_editPasteMenuId)return;
        const QVariantList selected=response.value(QLatin1String("selectedIndices")).toList();
        m_editPasteMenuId.clear();
        m_editPasteMenuSerial=0;
        m_editPasteMenuHit=QRectF();
        if(selected.size()!=1 || selected[0].toInt()!=0 || !webInteractionAllowed()){puts("PASTE_MENU dismiss");return;}
        // The native editor session owns the field while it is primed; drop it
        // first so the paste lands in WPE, which is the page's own caret.
        if(m_fccSerial || m_fccPending)fccHide();
        const int issued=m_engine->edit?m_engine->edit(m_browser,3):0;
        printf("PASTE_MENU paste issued=%d\n",issued);
        // A successful paste consumes the clipboard: watch for WebKit's read
        // of text/plain (clipboard_read_time advances only on a real read),
        // then empty the system clipboard so later taps do not offer the
        // same content again. The engine bridge cannot report whether the
        // command applied, so confirm through the read instead of clearing
        // blindly right after issuing it.
        if(issued){
            m_editPasteConfirmReadTime=clipboard_read_time();
            m_editPasteConfirmDeadline=monotonicMilliseconds()+1500;
        }
    }

    /* After the paste bubble issued a paste, wait until WebKit actually read
     * the clipboard, then clear it. Runs from the main pump; a navigation or
     * a missed read within the deadline just resets the watch. */
    void confirmEditorPaste()
    {
        if(!m_editPasteConfirmDeadline)return;
        if(!m_browser || (m_engine->commit_serial &&
            m_engine->commit_serial(m_browser)!=m_editPasteCommit) ||
            monotonicMilliseconds()>=m_editPasteConfirmDeadline){
            m_editPasteConfirmDeadline=0;
            return;
        }
        if(clipboard_read_time()==m_editPasteConfirmReadTime)return;
        m_editPasteConfirmDeadline=0;
        if(empty_clipboard()==0)
            puts("PASTE_MENU clipboard cleared after paste");
        else
            puts("PASTE_MENU clipboard clear failed");
    }

    void pumpPageWordAction(long long now)
    {
        if(!m_pageWordActionSerial)return;
        if(m_engine->commit_serial(m_browser)!=m_pageWordCommit || now>=m_pageWordActionDeadline){
            m_pageWordActionSerial=0;
            return;
        }
        const char* selection=0;
        const int status=m_engine->page_word_text_result(m_browser,m_pageWordActionSerial,&selection);
        if(status<0)return;
        m_pageWordActionSerial=0;
        if(!status || !selection)return;
        const QByteArray text(selection);
        if(m_pageWordAction==PageWordShare){
            if(m_pageWordShare)return;
            const QString action=QLatin1String("bb.action.SHARE");
            InvokeQuery* query=InvokeQuery::create().mimeType(QLatin1String("text/plain")).data(text).invokeActionId(action);
            m_pageWordShare=Invocation::create(query).parent(this);
            query->setParent(m_pageWordShare);
            connect(m_pageWordShare,SIGNAL(armed()),this,SLOT(pageWordShareArmed()));
            connect(m_pageWordShare,SIGNAL(finished()),this,SLOT(pageWordShareFinished()));
            m_pageWordShareCommit=m_pageWordCommit;
            m_pageWordShareDeadline=now+3000;
        }else{
            const QString query=QString::fromUtf8(text).simplified();
            if(query.isEmpty() || m_searchTemplate.isEmpty())return;
            QByteArray url=m_searchTemplate;
            url.replace("%s",QUrl::toPercentEncoding(query));
            if(url.size()>=4096){
                if(m_shell)m_shell->setErrorMessage(tr("The selected text is too long to search"));
                return;
            }
            closePageWordNative();
            if(m_tabs && bb10_tab_list_count(m_tabs)<BB10_TAB_MAX)shellNewTab();
            navigateText(QString::fromLatin1(url));
            if(m_touchTrace)puts("PAGE_WORD lookup opened");
        }
    }

    void pageWordShareArmed()
    {
        if(sender()!=m_pageWordShare || !m_pageWordShareDeadline)return;
        if(!webInteractionAllowed() || m_engine->commit_serial(m_browser)!=m_pageWordShareCommit){
            pageWordShareFinished();
            return;
        }
        m_pageWordShareDeadline=0;
        m_pageWordShare->trigger(QLatin1String("bb.action.SHARE"));
        if(m_touchTrace)puts("PAGE_WORD share invoked");
    }

    void pageWordShareFinished()
    {
        if(sender()!=m_pageWordShare)return;
        m_pageWordShare->deleteLater();
        m_pageWordShare=0;
        m_pageWordShareDeadline=0;
    }

    void fccCreate()
    {
        Container* body=m_shell->pageBody();
        if(!body)return;
        m_fccBox=Container::create().layout(AbsoluteLayout::create());
        m_fccBox->setHorizontalAlignment(HorizontalAlignment::Left);
        m_fccBox->setVerticalAlignment(VerticalAlignment::Top);
        m_fccBox->setTouchPropagationMode(TouchPropagationMode::PassThrough);
        m_fccBox->setOverlapTouchPolicy(OverlapTouchPolicy::Allow);
        m_fccBox->setVisible(false);
        body->add(m_fccBox);
        m_fccPage=new WebPage(this);
        m_fccView=new WebView(m_fccPage,m_fccBox);
        m_fccView->setOverlapTouchPolicy(OverlapTouchPolicy::Allow);
        m_fccPage->setParent(m_fccView);
        m_fccView->setPreferredWidth(m_frame.width());
        m_fccView->setPreferredHeight(m_frame.height());
        m_fccView->settings()->setBackground(Color::fromARGB(0));
        m_fccView->setLayoutProperties(AbsoluteLayoutProperties::create().x(0).y(0));
        m_fccEvents=new WebPageEventHandler(this);
        connect(m_fccPage,SIGNAL(initialized(const QString&)),this,SLOT(fccReady(const QString&)));
        connect(m_fccPage,SIGNAL(javaScriptResult(int,const QVariant&)),this,SLOT(fccScriptResult(int,const QVariant&)));
        connect(m_fccView,SIGNAL(messageReceived(const QVariantMap&)),this,SLOT(fccMirrorMessage(const QVariantMap&)));
        connect(m_fccPage,SIGNAL(contextMenuShowRequested(bb::cascades::ActionSet*)),
            this,SLOT(fccMenuRequested(bb::cascades::ActionSet*)));
        connect(m_fccEvents,SIGNAL(eventHandled(bb::cascades::Event*)),this,SLOT(fccEventHandled(bb::cascades::Event*)));
        connect(m_fccView,SIGNAL(touchCapture(bb::cascades::TouchEvent*)),this,SLOT(fccRealTouch(bb::cascades::TouchEvent*)));
        fccConnectPage(m_fccPage->uniqueId());
        m_fccView->loadData("<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'>"
            "<style>body{margin:0;background:transparent}input,textarea{position:absolute;box-sizing:border-box;"
            "visibility:hidden;border:1px solid transparent;outline:0;color:rgba(17,17,17,.004);"
            "-webkit-text-fill-color:rgba(17,17,17,.004);background:transparent;-webkit-user-select:text;"
            "margin:0;padding-top:0;padding-bottom:0;font-family:sans-serif}"
            "button{position:absolute;display:none;box-sizing:border-box;border:0;padding:0;"
            "background:rgba(0,0,0,.004);-webkit-appearance:none}</style>"
            "<input id=mirror type=text tabindex=-1><button type=button tabindex=-1></button>"
            "<button type=button tabindex=-1></button><button type=button tabindex=-1></button>"
            "<button type=button tabindex=-1></button>"
            "<script>var field=document.getElementById('mirror'),buttons=document.getElementsByTagName('button');"
            // The stock compositor gives its selection overlay a fixed alpha.
            // Hide the composited editor contents during a range, leaving the
            // separate native selection controls visible above the WPE page.
            "function updateMirrorInk(e){var opacity=e.selectionStart===e.selectionEnd?'':'0';"
            "if(e.style.opacity!==opacity)e.style.opacity=opacity;}"
            "function focusMirror(e,a,b){e.setSelectionRange(a,b);updateMirrorInk(e);"
            "e.style.visibility='visible';e.focus();"
            "if(e.selectionStart!==a||e.selectionEnd!==b)e.setSelectionRange(a,b);}"
            "function editorChanged(event){updateMirrorInk(field);if(navigator.cascades)"
            "navigator.cascades.postMessage(event&&event.type==='input'?'fcc-input':'fcc-update');}"
            "function installField(multiline){"
            "if(multiline!==(field.tagName==='TEXTAREA')){var next=document.createElement(multiline?'textarea':'input');"
            "next.id='mirror';next.tabIndex=-1;field.parentNode.replaceChild(next,field);field=next;}"
            "field.setAttribute('spellcheck','false');"
            "field.oncompositionstart=function(){field.composing=true;};"
            "field.oncompositionend=function(){field.composing=false;editorChanged();};"
            "field.oninput=editorChanged;"
            "field.onselect=editorChanged;"
            "return field;}"
            "function nativeAdvance(text){if(!text)return 0;var run=field.cloneNode(false);run.removeAttribute('id');"
            "run.style.width='1px';run.style.minWidth='0';run.style.maxWidth='1px';run.style.border='0';run.style.padding='0';"
            "run.style.left='-10000px';run.style.visibility='hidden';run.style.webkitTransform='none';run.style.textAlign='left';"
            "run.value=text;document.body.appendChild(run);try{return run.scrollWidth;}finally{document.body.removeChild(run);}}"
            "function nativeRunWidth(e){var text=e.value.split('\\n'),i=0;while(i<text.length&&!text[i].trim())i++;"
            "if(i===text.length)return 0;var run=document.createElement('span'),style=getComputedStyle(e);"
            "run.style.cssText='position:fixed;left:-10000px;top:0;visibility:hidden;white-space:pre';"
            "var keys=['fontFamily','fontSize','fontWeight','fontStyle','letterSpacing','wordSpacing','textTransform','direction'];"
            "for(var k=0;k<keys.length;k++)run.style[keys[k]]=style[keys[k]];"
            "run.style.webkitTabSize=e.style.webkitTabSize;run.textContent=text[i];document.body.appendChild(run);"
            "try{return run.getBoundingClientRect().width;}finally{document.body.removeChild(run);}}"
            "function outsideTap(x,y){if(navigator.cascades)"
            "navigator.cascades.postMessage('fcc-outside|'+x/innerWidth+'|'+y/innerWidth);}"
            "for(var i=0;i<buttons.length;i++){var b=buttons[i];"
            "b.onclick=function(e){outsideTap(e.clientX,e.clientY);e.preventDefault();};"
            "b.ontouchstart=function(e){var p=e.changedTouches[0];this.contact=[p.clientX,p.clientY,Date.now()];};"
            "b.ontouchcancel=function(){this.contact=null;};"
            "b.ontouchend=function(e){var p=e.changedTouches[0],a=this.contact;this.contact=null;"
            "if(a&&Date.now()-a[2]<450&&Math.abs(a[0]-p.clientX)<12&&Math.abs(a[1]-p.clientY)<12){"
            "outsideTap(p.clientX,p.clientY);e.preventDefault();}};}</script>",
            QString::fromLatin1("text/html"),QUrl("local:///"));
    }

    void fccRunBridgeSelftest()
    {
        if(!m_fccBridgeSelftest||m_fccBridgePhase==4||!m_browser||!m_engine->fcc_snapshot||!m_engine->fcc_result
            ||!m_engine->fcc_range||m_dialogFixturePending||!m_engine->finished(m_browser))return;
        const QByteArray title(m_engine->title(m_browser));
        if(m_fccBridgePhase==0 && title.startsWith("WPE focus a caret ")){
            m_engine->fcc_snapshot(m_browser,300,300,100001);
            m_fccBridgePhase=1;
        }else if(m_fccBridgePhase==1){
            char response[8192];
            if(!m_engine->fcc_result(m_browser,100001,response,sizeof(response)))return;
            QList<QByteArray> fields=QByteArray(response).split('|');
            if(fields.size()<37||fields[1]!="1"||!fields[15].startsWith("The%20quick")){
                puts("FCC_BRIDGE FAIL snapshot could not identify active field a");
                m_fccBridgePhase=4;
                return;
            }
            puts("FCC_BRIDGE PASS snapshot identified active field a");
            m_engine->fcc_range(m_browser,100001,20,20);
            m_fccBridgePhase=2;
        }else if(m_fccBridgePhase==2 && title=="WPE focus a caret 20-20"){
            puts("FCC_BRIDGE PASS WPE DOM caret moved to 20");
            m_engine->fcc_snapshot(m_browser,300,495,100002);
            m_fccBridgePhase=3;
        }else if(m_fccBridgePhase==3){
            char response[128];
            if(!m_engine->fcc_result(m_browser,100002,response,sizeof(response)))return;
            printf("FCC_BRIDGE %s switch to inactive field b starts a separate sequence\n",
                QByteArray(response)=="2|0"?"PASS":"FAIL");
            m_fccBridgePhase=4;
        }
    }

    void fccReady(const QString& id)
    {
        if(sender()==m_fccPage)fccConnectPage(id);
    }

    void fccMirrorMessage(const QVariantMap& message)
    {
        if(sender()!=m_fccView || !m_fccSerial)return;
        const QString kind=message.value(QLatin1String("data")).toString();
        // A paste from the native menu can edit the mirror without another
        // touch on the field. Publish it via the usual checked WPE exchange.
        if(kind==QLatin1String("fcc-input")){
            m_fccNativeContact=true;
            m_fccNextAt=0;
            return;
        }
        if(m_fccStage || m_fccRestorePending)return;
        if(kind==QLatin1String("fcc-update")){
            m_fccNextAt=0;
            return;
        }
        const QStringList fields=kind.split(QLatin1Char('|'));
        if(fields.size()!=3 || fields[0]!=QLatin1String("fcc-outside"))return;
        bool okX=false,okY=false;
        const qreal x=fields[1].toDouble(&okX)*m_fccBounds.width();
        const qreal y=fields[2].toDouble(&okY)*m_fccBounds.width();
        if(okX && okY && x>=0 && x<m_fccBounds.width() && y>=0 && y<m_fccBounds.height())
            fccRelayTap(m_fccBounds.topLeft()+QPointF(x,y));
    }

    void fccConnectPage(const QString& id)
    {
        if(!id.isEmpty() && !m_fccConnected){m_fccConnected=true;m_fccEvents->connectToWebPage(id);}
    }

    void fccEventHandled(bb::cascades::Event* event)
    {
        delete event;
    }

    void fccMenuRequested(bb::cascades::ActionSet* actions)
    {
        if(sender()==m_fccPage && actions)puts("FCC_NATIVE context menu requested");
    }

    void fccSyntheticTap(long long now)
    {
        const bool down=(m_fccStage%2)!=0;
        Event* event=m_fccEvents->createTouchEvent(down?TouchType::Down:TouchType::Up);
        if(!event){fccHide();return;}
        struct timespec clock;
        clock_gettime(CLOCK_MONOTONIC,&clock);
        m_fccEvents->addTouchPoint(event,m_fccX-(int)m_fccBounds.x(),m_fccY-(int)m_fccBounds.y(),
            m_fccX,m_fccY,0,100,0,
            m_fccSequence,1000000000LL*clock.tv_sec+clock.tv_nsec);
        m_fccEvents->handleEvent(event);
        if(!down)++m_fccSequence;
        m_fccStage=down?2:0;
        if(!down && m_fccPrimeHoldMs>70){
            printf("FCC_TRACE priming_tap at=%d,%d restore=%d-%d\n",m_fccX,m_fccY,m_fccStart,m_fccEnd);
            m_fccRestorePending=true;
        }else if(!down){
            // A repeat tap reached WPE while the mirror was starting. Let the
            // stock recognizer place the caret and show its loupe exactly once.
            m_fccNativeContact=true;
            m_fccView->requestFocus();
            setInputOwner(OwnerNativeEditor,"fcc-editor-ready");
        }
        // Replay a held contact long enough for the stock recognizer to
        // select a word. The user's release already happened in WPE.
        m_fccNextAt=down?now+m_fccPrimeHoldMs:(m_fccRestorePending?now+70:now);
    }

    void fccScriptResult(int token,const QVariant& result)
    {
        if(!m_fccSerial||sender()!=m_fccPage)return;
        if(token==m_fccInitQuery){
            m_fccInitQuery=0;
            const QString reply=result.toString();
            if(!reply.startsWith(QLatin1String("ready|"))){
                m_fccNextAt=monotonicMilliseconds()+60;
                return;
            }
            if(m_pageGripTrace)printf("FCC_LAYOUT advances=%s\n",reply.mid(6).toLatin1().constData());
            m_fccInitScript.clear();
            m_fccEvents->setKeyboardFocus(true);
            if(m_fccPrimeHoldMs){
                m_fccStage=1;
            }else{
                // WPE already handled this contact. The mirror has the final
                // range; a second hit test here can briefly move it to either end.
                m_fccView->requestFocus();
                setInputOwner(OwnerNativeEditor,"fcc-editor-ready-no-tap");
            }
            m_fccNextAt=0;
        }else if(token==m_fccRestoreQuery){
            m_fccRestoreQuery=0;
            m_fccRestorePending=false;
            const QString reply=result.toString();
            const bool nativeRange=reply==QLatin1String("native-range");
            if(nativeRange){
                m_fccNativeContact=true;
                m_fccNextAt=0;
            }
            if(nativeRange || reply==QLatin1String("restored")){
                // Stock fields can retain DOM focus while Screen still routes touch
                // to WPE. Transfer ownership after the priming contact ends.
                m_fccView->requestFocus();
                setInputOwner(OwnerNativeEditor,"fcc-editor-ready");
            }
            printf("FCC_PRIME caret=%d-%d source=%s\n",m_fccStart,m_fccEnd,nativeRange?"native-range":"page");
        }else if(token==m_fccRangeQuery){
            m_fccRangeQuery=0;
            const QStringList fields=result.toString().split(QLatin1Char('|'));
            if(fields.size()!=5 || m_fccExitOnRelease)return;
            m_fccSampleStart=fields[0].toInt();m_fccSampleEnd=fields[1].toInt();
            m_fccComposing=fields[2]==QLatin1String("1");
            m_fccSampleValue=fields[3].toLatin1();
            bool validScroll=false;
            const qreal scrollLeft=fields[4].toDouble(&validScroll);
            const bool scrollChanged=validScroll && scrollLeft!=m_fccSampleScrollLeft;
            if(validScroll)m_fccSampleScrollLeft=scrollLeft;
            m_fccExchangeMode=0;
            if(m_fccNativeContact && !m_fccComposing){
                if(m_fccSampleValue!=m_fccValue)m_fccExchangeMode=2;
                else if(m_fccSampleStart!=m_fccStart||m_fccSampleEnd!=m_fccEnd)m_fccExchangeMode=1;
            }
            m_fccExchange=++m_fccExchangeSequence;
            m_fccExchangeDeadline=monotonicMilliseconds()+650;
            // Keep the stock editor fixed under the finger. Publish its caret and
            // text viewport in one exchange, including scrolling at an unchanged caret.
            m_fccExchangeScroll=m_engine->fcc_exchange_scroll && m_fccNativeContact &&
                !m_fccComposing && validScroll && (scrollChanged || m_fccExchangeMode);
            if(m_fccExchangeScroll)
                m_engine->fcc_exchange_scroll(m_browser,m_fccSerial,m_fccExchange,m_fccExchangeMode,
                    m_fccValue.constData(),m_fccSampleValue.constData(),m_fccSampleStart,m_fccSampleEnd,m_fccSampleScrollLeft);
            else
                m_engine->fcc_exchange(m_browser,m_fccSerial,m_fccExchange,m_fccExchangeMode,
                    m_fccValue.constData(),m_fccSampleValue.constData(),m_fccSampleStart,m_fccSampleEnd);
        }
    }

    void fccReceiveExchange(long long now)
    {
        char response[8192];
        if(!m_engine->fcc_exchange_result(m_browser,m_fccExchange,response,sizeof(response))){
            if(now>=m_fccExchangeDeadline){fccHide();setInputOwner(OwnerWeb,"fcc-exchange-timeout");}
            return;
        }
        m_fccExchange=0;
        const QList<QByteArray> fields=QByteArray(response).split('|');
        if(fields.size()!=8){
            if(m_touchTrace)printf("FCC_EXCHANGE ended reason=%s\n",QByteArray(response)=="conflict"?"conflict":"focus");
            fccHide();setInputOwner(OwnerWeb,"fcc-exchange-ended");
            return;
        }
        const QRectF field(fields[4].toDouble(),fields[5].toDouble(),fields[6].toDouble(),fields[7].toDouble());
        if((field.topLeft()-m_fccField.topLeft()).manhattanLength()>8 ||
            qAbs(field.width()-m_fccField.width())>8 || qAbs(field.height()-m_fccField.height())>8){
            fccHide();setInputOwner(OwnerWeb,"fcc-field-moved");
            return;
        }
        m_fccValue=fields[0];m_fccStart=fields[1].toInt();m_fccEnd=fields[2].toInt();
        m_fccScrollLeft=fields[3].toDouble();
        if((m_fccExchangeMode || m_fccExchangeScroll) && m_touchTrace)
            printf("FCC_EXCHANGE wrote=%s range=%d-%d scroll=%.1f/%.1f\n",
                m_fccExchangeMode==2?"text":m_fccExchangeMode==1?"range":"viewport",
                m_fccStart,m_fccEnd,m_fccScrollLeft,m_fccSampleScrollLeft);
        if(m_fccComposing || (m_fccValue==m_fccSampleValue &&
            m_fccStart==m_fccSampleStart && m_fccEnd==m_fccSampleEnd))return;
        // The native user can keep typing while WebKit answers. Update only
        // the mirror revision whose contents and selection were sampled.
        QString sync;
        QTextStream code(&sync);
        code<<"(function(){var e=document.getElementById('mirror');if(e.composing||"
            <<"e.value!==decodeURIComponent(\""<<m_fccSampleValue.constData()<<"\")||e.selectionStart!=="
            <<m_fccSampleStart<<"||e.selectionEnd!=="<<m_fccSampleEnd
            <<"||Math.abs(e.scrollLeft/(e.wpeScrollScale||1)-("<<m_fccSampleScrollLeft<<"))>0.5)return;"
            <<"var value=decodeURIComponent(\""<<m_fccValue.constData()<<"\");if(e.value!==value)e.value=value;"
            <<"if(e.selectionStart!=="<<m_fccStart<<"||e.selectionEnd!=="<<m_fccEnd<<")e.setSelectionRange("
            <<m_fccStart<<","<<m_fccEnd<<");e.scrollLeft="<<m_fccScrollLeft<<"*(e.wpeScrollScale||1);updateMirrorInk(e);})()";
        m_fccPage->evaluateJavaScript(sync,JavaScriptWorld::Normal);
    }

    void fccRealTouch(bb::cascades::TouchEvent* event)
    {
        if(!m_fccSerial||!event)return;
        if(event->isUp() && m_fccNativeContact)m_fccNextAt=0;
        if(!event->isDown())return;
        if(!m_frame.contains(QPointF(event->screenX(),event->screenY()))){
            fccHide();
        }else fccNoteNativeContact();
    }

    void fccNoteNativeContact()
    {
        if(m_fccNativeContact || m_fccStage || m_fccRestorePending || !m_fccInitScript.isEmpty())return;
        m_fccNativeContact=true;
        puts("FCC_NATIVE first physical contact on the primed field");
    }

    QPointF webBiasAt(const QPointF& raw) const
    {
        // Keep small controls along the viewport perimeter directly reachable.
        // Fading the axes independently still applied the full vertical bias
        // to the Baidu close button sitting against the right edge.
        const int bias=qMax(qAbs(m_webTouchBias.x()),qAbs(m_webTouchBias.y()));
        if(!bias)return QPointF();
        const qreal edge=qMin(qMin(raw.x(),m_frame.width()-1-raw.x()),
                              qMin(raw.y(),m_frame.height()-1-raw.y()));
        const qreal preciseEdge=48; // physical pixels, one Q10 touch target
        const qreal weight=qBound<qreal>(0,(edge-preciseEdge)/(2*bias),1);
        return QPointF(m_webTouchBias)*weight;
    }

    void fccRelayTap(const QPointF& raw)
    {
        if(!webInteractionAllowed() || !m_fccBounds.contains(raw) || m_fccField.contains(raw))return;
        QPointF point=raw-webBiasAt(raw);
        // Cascades can deliver Down to the page and release to the native
        // margin. Finish that contact with its original sequence and point.
        // A margin tap with no pending Down needs the full touch pair.
        const bool pending=m_contact;
        if(pending){
            const QPointF delta=raw-m_contactBias-QPointF(m_touchDownX,m_touchDownY);
            if(!m_fccExitOnRelease || m_touchMoved || m_pageWordTracking ||
                delta.x()*delta.x()+delta.y()*delta.y()>m_touchSlop*m_touchSlop)return;
            m_contact=false;
            m_pageFocusAfterTouch=false;
            point=QPointF(m_touchDownX,m_touchDownY);
            registerIPCWakes(false);
        }else{
            ++m_fccTapSerial;
            ++m_sequence;
            m_engine->touch(m_browser,0,m_sequence,point.x(),point.y());
        }
        m_lastTapHoldMs=pending?monotonicMilliseconds()-m_contactStart:0;
        m_editorActiveAtDown=false;
        m_editorCaretAtDown=QRectF();
        m_engine->touch(m_browser,2,m_sequence,point.x(),point.y());
        if(m_engine->fcc_blur_outside)m_engine->fcc_blur_outside(m_browser,m_fccSerial,point.x(),point.y());
        fccHide(false);
        setInputOwner(OwnerWeb,"fcc-relay-tap");
        if(!m_control->isFocused())m_control->requestFocus();
        m_fccX=(int)point.x();m_fccY=(int)point.y();
        m_fccPending=m_fccTapSerial;
        m_fccRequestAt=monotonicMilliseconds()+95;
        m_fccFocusDeadline=m_fccRequestAt+550;
        printf("FCC_RELAY complete=%s x=%.0f y=%.0f\n",pending?"pending-up":"tap",
            point.x(),point.y());
    }

    void fccHide(bool restoreFocus=true)
    {
        // The overlay can borrow the system session without changing DOM
        // focus. Restore the service's target after WPE regains Screen focus.
        if(m_fccSerial && m_fccNativeContact && m_engine->reclaim_ime){
            m_fccResumeIme=true;
            m_fccResumeImeCommit=m_fccCommit;
        }
        if(m_fccSerial && m_engine->fcc_clear)m_engine->fcc_clear(m_browser,m_fccSerial);
        m_fccPending=m_fccSerial=m_fccStage=0;
        m_fccPrimeHoldMs=0;
        m_nativeFieldContact=false;
        m_fccInitQuery=m_fccRangeQuery=m_fccRestoreQuery=0;
        m_fccInitScript.clear();
        m_fccRestorePending=false;
        m_fccNativeContact=false;
        m_fccExitOnRelease=false;
        m_fccExchange=0;
        m_fccSampleValue.clear();m_fccValue.clear();
        m_fccScrollLeft=m_fccSampleScrollLeft=0;
        m_fccField=QRectF();
        if(m_fccBox && m_fccBox->isVisible()){
            m_fccEvents->setKeyboardFocus(false);
            m_fccBox->setVisible(false);
            // Native FCC tracks the previous touch inside its WebView. Each
            // WPE field session starts with a fresh native gesture history.
            Container* body=qobject_cast<Container*>(m_fccBox->parent());
            if(body)body->remove(m_fccBox);
            m_fccEvents->deleteLater();
            m_fccBox->deleteLater();
            m_fccBox=0;
            m_fccView=0;
            m_fccPage=0;
            m_fccEvents=0;
            m_fccConnected=false;
            if(restoreFocus && !m_control->isFocused())m_control->requestFocus();
        }
    }

    void restoreFccIme()
    {
        if(!m_fccResumeIme || !m_browser)return;
        if(m_engine->commit_serial(m_browser)!=m_fccResumeImeCommit){
            m_fccResumeIme=false;
            return;
        }
        if(m_fccSerial || m_pageWordNativeSerial || m_owner!=OwnerWeb || !m_control->isFocused() ||
            !webInteractionAllowed())return;
        m_fccResumeIme=false;
        const int restored=m_engine->reclaim_ime(m_browser);
        if(m_touchTrace)printf("FCC_IME handoff restored=%d\n",restored);
    }

    void finishFccPageTouch(bool blankTap=false)
    {
        if(!m_fccExitOnRelease)return;
        if(blankTap && m_engine->fcc_blur_outside)
            m_engine->fcc_blur_outside(m_browser,m_fccSerial,m_touchLastX,m_touchLastY);
        fccHide(false);
        setInputOwner(OwnerWeb,"fcc-return-to-page");
    }

    void fccPump()
    {
        if(!m_fccTest||!m_browser||!m_shell||!m_engine->fcc_snapshot||!m_engine->fcc_result||
            !m_engine->fcc_exchange||!m_engine->fcc_exchange_result)return;
        if(m_editPasteMenuSerial && (m_address->isFocused() || !applicationIsForeground() ||
            m_shell->homeVisible() || m_shell->menuOpen() ||
            m_engine->commit_serial(m_browser)!=m_editPasteCommit))
            dismissEditorPaste();
        if(m_address->isFocused()){
            if(m_fccSerial)fccHide(false);
            return;
        }
        if(!applicationIsForeground()||m_shell->homeVisible()||m_shell->menuOpen()){
            if(m_fccSerial)fccHide();
            return;
        }
        if(m_fccExitOnRelease)return;
        const long long now=monotonicMilliseconds();
        if(m_fccSerial && m_fccCommit!=m_engine->commit_serial(m_browser)){
            fccHide();setInputOwner(OwnerWeb,"fcc-document-changed");
            return;
        }
        if(m_editorCacheValid && m_engine->commit_serial &&
            m_engine->commit_serial(m_browser)!=m_editorCacheCommit)m_editorCacheValid=false;
        if(!m_fccBrowserPrimed && m_attached && m_engine->finished(m_browser)){
            m_fccBrowserPrimed=true;
            m_control->requestFocus();
            puts("FCC_TAP browser focus primed before touch");
        }
        if(m_fccStage && now>=m_fccNextAt)fccSyntheticTap(now);
        if(m_fccSerial && !m_fccInitScript.isEmpty()){
            if(now>=m_fccInitDeadline){
                fccHide();
                return;
            }
            if(!m_fccInitQuery && now>=m_fccNextAt)
                m_fccInitQuery=m_fccPage->evaluateJavaScript(m_fccInitScript,JavaScriptWorld::Normal);
        }else if(m_fccSerial && m_fccRestorePending){
            if(!m_fccRestoreQuery && now>=m_fccNextAt){
                // The held gesture can select a word. Keep it if the stock
                // recognizer succeeded; otherwise preserve the WPE selection.
                const QString command=QString::fromLatin1(
                    "(function(){var e=document.getElementById('mirror');e.focus();"
                    "if(e.selectionStart!==e.selectionEnd){updateMirrorInk(e);return 'native-range';}"
                    "e.setSelectionRange(%1,%2);"
                    "e.scrollLeft=%3*(e.wpeScrollScale||1);e.scrollTop=%4*(e.wpeVerticalScale||1);"
                    "updateMirrorInk(e);return 'restored';})()")
                    .arg(m_fccStart).arg(m_fccEnd).arg(m_fccScrollLeft).arg(m_fccInitialScrollTop);
                m_fccRestoreQuery=m_fccPage->evaluateJavaScript(command,JavaScriptWorld::Normal);
            }
        }else if(m_fccExchange){
            fccReceiveExchange(now);
        }else if(m_fccSerial
            && !m_fccStage && !m_fccRangeQuery && now>=m_fccNextAt){
            m_fccNextAt=now+(m_fccNativeContact?85:110);
            m_fccRangeQuery=m_fccPage->evaluateJavaScript(
                QString::fromLatin1("(function(){var e=document.getElementById('mirror');"
                    "updateMirrorInk(e);return [e.selectionStart,e.selectionEnd,e.composing?1:0,"
                    "encodeURIComponent(e.value),e.scrollLeft/(e.wpeScrollScale||1)].join('|');})()"),
                JavaScriptWorld::Normal);
        }
        if(!m_fccPending)return;
        if(m_fccWaitingForView==m_fccPending){
            if(now>=m_fccFocusDeadline){m_fccPending=0;return;}
            if(!m_fccConnected)return;
            // Recheck DOM focus and geometry after the native view starts.
            m_fccWaitingForView=0;
            m_fccRequested=0;
        }
        if(now>=m_fccFocusDeadline && m_fccRequested!=m_fccPending){
            m_fccPending=0;
            return;
        }
        if(m_fccRequested!=m_fccPending){
            if(now<m_fccRequestAt)return;
            m_fccRequested=m_fccPending;
            m_engine->fcc_snapshot(m_browser,m_fccX,m_fccY,m_fccPending);
        }
        char response[8192];
        if(!m_engine->fcc_result(m_browser,m_fccPending,response,sizeof(response))){
            if(now>=m_fccFocusDeadline)m_fccPending=0;
            return;
        }
        const unsigned serial=m_fccPending;
        QList<QByteArray> fields=QByteArray(response).split('|');
        const unsigned id=fields.isEmpty()?0:fields[0].toUInt();
        if((QByteArray(response)=="label-pending" || (id && fields.size()==2 && fields[1]=="0")) && now<m_fccFocusDeadline){
            // The WPE touch-up and DOM focus settle in different processes.
            // Wait for the hit editor to own DOM focus before priming native.
            m_fccRequested=0;
            m_fccRequestAt=now+55;
            return;
        }
        m_fccPending=0;
        const bool moved=id && fields.size()>=37 && fields[1]=="2";
        const bool ready=moved || (id && fields.size()>=37 && fields[1]=="1");
        if(m_touchTrace && fields.size()==3 && fields[0]=="unsupported")
            printf("FCC_TAP unsupported tag=%s type=%s\n",fields[1].constData(),fields[2].constData());
        if(m_touchTrace)printf("FCC_TAP field=%u primed=%d\n",id,ready);
        if(ready && fields[6].toDouble()>0)
            cacheEditorFromSnapshot(fields,m_frame.width()/fields[6].toDouble());
        // WebCore places the caret during the original touch. Copy that selection
        // into the mirror; a later snapshot must not reapply the tap to the page.
        const bool sameEditor=ready && (m_editorActiveAtDown || (!m_editorCaretAtDown.isEmpty() &&
            m_editorCacheField.contains(m_editorCaretAtDown.center())));
        const bool plainTap=ready && !moved && m_lastTapHoldMs<320 &&
            !m_editorDoubleTap && fields[7]==fields[8];
        const bool editorTap=plainTap && sameEditor;
        if(!ready||fields[6].toDouble()<=0)return;
        const qreal scale=m_frame.width()/fields[6].toDouble();
        if(fields[15].isEmpty()){
            if(editorTap && !m_fccSerial && clipboardHasPlainText()){
                QRectF caret;
                if(!caretFromGeometry(&caret))caret=editorCaretRect(fields,scale);
                caret.moveLeft(m_fccX);
                showEmptyEditorPaste(serial,caret);
            }
            return;
        }
        // This includes the wait for the stock WebView to connect. It can
        // process this same tap after startup and display its own paste menu.
        dismissEditorPaste();
        const QRectF field(fields[2].toDouble()*scale,fields[3].toDouble()*scale,
            fields[4].toDouble()*scale,fields[5].toDouble()*scale);
        if(field.isEmpty())return;
        if(moved){
            const QRectF visible=field.intersected(QRectF(QPointF(),m_frame.size()));
            if(visible.isEmpty())return;
            m_fccX=(int)visible.center().x();m_fccY=(int)visible.center().y();
        }else if(!field.contains(QPointF(m_fccX,m_fccY)))return;
        // Ordinary scrolling needs only WPE. Instantiate the stock WebView
        // when a focused, nonempty editor actually needs native controls.
        if(!m_fccConnected){
            if(!m_fccView)fccCreate();
            if(!m_fccView)return;
            m_fccWaitingForView=m_fccPending=serial;
            m_fccFocusDeadline=monotonicMilliseconds()+2500;
            return;
        }
        m_fccSerial=serial;
        m_fccPrimeHoldMs=0;
        if(!moved && m_lastTapHoldMs>=500)m_fccPrimeHoldMs=qBound(750LL,m_lastTapHoldMs,1100LL);
        else if(editorTap){
            m_fccPrimeHoldMs=70;
            // A single-line editor has one text baseline. Its vertical padding
            // must not turn a hit between letters into a start/end-of-line hit.
            if(fields[28]=="INPUT")m_fccY=qRound(field.center().y());
        }
        m_fccCommit=m_engine->commit_serial(m_browser);
        m_fccField=field;
        const qreal roomBelow=qMax<qreal>(0,fields[23].toDouble()*scale-field.bottom());
        const qreal roomAbove=qMax<qreal>(0,field.top()-fields[22].toDouble()*scale);
        // Leave room for the stock edit menu above an editor with little
        // space below. Keep the larger allowance for the bottom FCC grip.
        const bool needsUpperRoom=roomBelow<135 && roomAbove+field.height()/2<155;
        const qreal spaceAbove=needsUpperRoom?270:qMin<qreal>(270,roomBelow<135?qMax<qreal>(160,roomAbove):roomAbove);
        // The stock control decides where its grip fits using its viewport.
        // If the viewport reaches the previous editor, relay its taps below.
        m_fccBounds=field.adjusted(-122,-spaceAbove,122,qMin<qreal>(270,roomBelow)).intersected(
            QRectF(0,0,m_frame.width(),m_frame.height()));
        if(m_touchTrace)printf("FCC_VIEWPORT y=%.0f h=%.0f below=%.0f\n",
            m_fccBounds.y(),m_fccBounds.height(),roomBelow);
        m_fccBox->setTranslationX(m_fccBounds.x());
        m_fccBox->setTranslationY(m_fccBounds.y());
        m_fccBox->setMaxWidth(m_fccBounds.width());
        m_fccBox->setMaxHeight(m_fccBounds.height());
        m_fccBox->setPreferredWidth(m_fccBounds.width());
        m_fccBox->setPreferredHeight(m_fccBounds.height());
        m_fccView->setPreferredWidth(m_fccBounds.width());
        m_fccView->setPreferredHeight(m_fccBounds.height());
        m_fccStart=fields[7].toInt();m_fccEnd=fields[8].toInt();
        printf("FCC_TRACE snapshot tap=%d,%d sel=%d-%d held=%lld native=%d\n",
            m_fccX,m_fccY,m_fccStart,m_fccEnd,m_lastTapHoldMs,m_fccSerial!=0);
        m_fccValue=fields[15];
        m_fccSampleScrollLeft=m_fccScrollLeft=fields[9].toDouble();
        m_fccBox->setVisible(true);
        QString script;
        QTextStream code(&script);
        const QByteArray alignment=fields[20];
        const char* align=alignment=="right"?"right":alignment=="center"?"center":alignment=="end"?"end":"start";
        const bool multiline=fields[28]=="TEXTAREA";
        m_fccInitialScrollTop=fields[34].toDouble();
        code<<"(function(){var e=installField("<<(multiline?"true":"false")<<"),width="<<m_fccBounds.width()<<";"
            <<"if(!e||Math.abs(innerWidth*devicePixelRatio-width)>5)return 'not-ready';"
            <<"var u=innerWidth/width;function p(n){return n*u+'px'};var h="<<field.height()
            <<",font="<<fields[10].toDouble()*scale<<",line=Math.min(h,Math.max(1,font*1.1));"
            <<"e.style.left=p("<<field.left()-m_fccBounds.left()<<");"
            <<"e.style.width=p("<<field.width()<<");";
        if(multiline){
            code<<"e.style.top=p("<<field.top()-m_fccBounds.top()<<");e.style.height=p(h);"
                <<"e.style.paddingTop=p("<<fields[29].toDouble()*scale<<");e.style.paddingBottom=p("<<fields[30].toDouble()*scale<<");"
                <<"e.style.borderTopWidth=p("<<fields[31].toDouble()*scale<<");e.style.borderBottomWidth=p("<<fields[32].toDouble()*scale<<");"
                <<"var lh="<<fields[33].toDouble()*scale<<";e.style.lineHeight=lh?p(lh):'normal';"
                <<"e.wrap='"<<(fields[35]=="0"?"off":"soft")<<"';e.style.resize='none';";
        }else{
            code<<"e.style.top=p("<<field.top()-m_fccBounds.top()<<"+(h-line)/2);"
                <<"e.style.height=p(line);e.style.webkitTransform='scaleY('+(h/line)+')';";
        }
        code<<"e.style.fontSize=p(font);"
            <<"e.style.paddingLeft=p("<<fields[11].toDouble()*scale<<");"
            <<"e.style.paddingRight=p("<<fields[12].toDouble()*scale<<");"
            <<"e.style.borderLeftWidth=p("<<fields[13].toDouble()*scale<<");"
            <<"e.style.borderRightWidth=p("<<fields[14].toDouble()*scale<<");"
            <<"e.style.fontFamily=decodeURIComponent(\""<<QString::fromLatin1(fields[16].constData())<<"\");"
            <<"e.style.fontWeight="<<(fields[17].toInt()>0?fields[17].toInt():400)<<";"
            <<"e.style.fontStyle='"<<(fields[18]=="italic"?"italic":"normal")<<"';"
            <<"e.style.letterSpacing=p("<<fields[19].toDouble()*scale<<");"
            <<"e.style.textAlign='"<<align<<"';e.dir='"<<(fields[21]=="rtl"?"rtl":"ltr")<<"';"
            <<"e.value=decodeURIComponent(\""<<QString::fromLatin1(fields[15].constData())<<"\");"
            <<"e.wpeVerticalScale=e.wpeScrollScale=u*"<<scale<<";";
        if(fields.size()>=41)
            code<<"e.style.wordSpacing=p("<<fields[38].toDouble()*scale<<");"
                <<"e.style.textTransform=decodeURIComponent(\""<<fields[39].constData()<<"\");"
                <<"e.style.webkitTabSize=decodeURIComponent(\""<<fields[40].constData()<<"\");";
        // One calibration per session. Correct the width of the old font
        // before the stock editor wraps it or locates the caret on a line.
        {
            code<<"var actual="<<(multiline?"nativeRunWidth(e)":"nativeAdvance(e.value)")
                <<",target="<<fields[36].toDouble()*scale<<"*u;"
                <<"var k=actual>0&&target>0?target/actual:1;if(isFinite(k)&&k>0){"
                <<"e.style.width=p("<<field.width()<<"/k);"
                <<"e.style.paddingLeft=p("<<fields[11].toDouble()*scale<<"/k);"
                <<"e.style.paddingRight=p("<<fields[12].toDouble()*scale<<"/k);"
                <<"e.style.borderLeftWidth=p("<<fields[13].toDouble()*scale<<"/k);"
                <<"e.style.borderRightWidth=p("<<fields[14].toDouble()*scale<<"/k);"
                <<"e.style.webkitTransformOrigin='0 50%';e.style.webkitTransform='translateZ(0) scale('+k+','+"
                <<(multiline?"1":"(h/line)")<<"+')';"
                <<"e.measuredAdvance=[target,actual,k].join(',');e.wpeScrollScale=u*"<<scale<<"/k;}";
        }
        const QRectF hit=m_fccBounds.intersected(field);
        const QRectF strips[]={
            QRectF(m_fccBounds.left(),m_fccBounds.top(),m_fccBounds.width(),hit.top()-m_fccBounds.top()),
            QRectF(m_fccBounds.left(),hit.bottom(),m_fccBounds.width(),m_fccBounds.bottom()-hit.bottom()),
            QRectF(m_fccBounds.left(),hit.top(),hit.left()-m_fccBounds.left(),hit.height()),
            QRectF(hit.right(),hit.top(),m_fccBounds.right()-hit.right(),hit.height())};
        for(unsigned i=0;i<sizeof(strips)/sizeof(strips[0]);++i){
            const QRectF& band=strips[i];
            if(band.isEmpty())continue;
            code<<"var band=document.getElementsByTagName('button')["<<i<<"].style;"
                <<"band.left=p("<<band.left()-m_fccBounds.left()<<");"
                <<"band.top=p("<<band.top()-m_fccBounds.top()<<");"
                <<"band.width=p("<<band.width()<<");band.height=p("<<band.height()<<");band.display='block';";
        }
        code<<"focusMirror(e,"<<m_fccStart<<","<<m_fccEnd<<");e.scrollLeft="<<m_fccScrollLeft<<"*(e.wpeScrollScale||1);e.scrollTop="<<m_fccInitialScrollTop<<"*(e.wpeVerticalScale||1);return 'ready|'+(e.measuredAdvance||'');";
        code<<"})()";
        m_fccInitDeadline=now+850;
        m_fccNextAt=now+45;
        m_fccInitScript=script;
    }
    /* Copy the pending <select> popup right after iterating; labels are only
     * valid until the next iterate or answer. */
    void syncOptionMenu(){
        BB10OptionMenuRequest request;
        if(m_browser && m_engine->option_peek){
            unsigned count=0,serial=m_engine->option_peek(m_browser,&count);
            if(serial==m_options->serial())return;
            if(serial){
                request.serial=serial;
                for(unsigned i=0;i<count;++i){
                    const char* label=0;int flags=0;
                    if(!m_engine->option_item(m_browser,serial,i,&label,&flags)){request.items.clear();break;}
                    BB10OptionMenuItem item;item.label=QString::fromUtf8(label?label:"");
                    item.enabled=flags&1;item.groupLabel=flags&2;item.groupChild=flags&4;item.selected=flags&8;
                    request.items.append(item);
                }
                printf("OPTION_MENU show serial=%u items=%u\n",serial,count);
                /* Unreadable popup: close it rather than leave the page waiting. */
                if(request.items.isEmpty()){m_engine->option_respond(m_browser,serial,-1);request.serial=0;}
            }
        }
        m_options->sync(request);
    }
    void traceSelectionGeometry(){
        if(!m_dialogFixture || m_fccTest || !m_browser || !m_engine->selection_geometry)return;
        BB10SelectionGeometry g;
        if(!m_engine->selection_geometry(m_browser,&g) || g.identifier==m_selectionMarkerIdentifier)return;
        m_selectionMarkerIdentifier=g.identifier;
        printf("SELECTION_GEOMETRY id=%llu type=%d editable=%d start=%d,%d,%d,%d end=%d,%d,%d,%d\n",(unsigned long long)g.identifier,g.type,g.editable,
            g.start_x,g.start_y,g.start_width,g.start_height,g.end_x,g.end_y,g.end_width,g.end_height);
    }
    static QString htmlEscape(const QString& text){
        QString out;out.reserve(text.size()+16);
        for(int i=0;i<text.size();++i){
            const QChar c=text.at(i);
            if(c==QLatin1Char('&'))out+=QLatin1String("&amp;");else if(c==QLatin1Char('<'))out+=QLatin1String("&lt;");
            else if(c==QLatin1Char('>'))out+=QLatin1String("&gt;");else if(c==QLatin1Char('"'))out+=QLatin1String("&quot;");
            else if(c==QLatin1Char('\''))out+=QLatin1String("&#39;");else out+=c;
        }
        return out;
    }
    /* Replace a failed load with a localized page. Certificate failures get
     * their own explanation and no way to proceed. */
    void showLoadFailure(){
        if(!m_engine->failure_peek || !m_browser)return;
        int kind=0;const char* uri=0;const char* message=0;unsigned tls=0;
        unsigned serial=m_engine->failure_peek(m_browser,&kind,&uri,&message,&tls);
        if(!serial || serial==m_failureSerial)return;
        m_failureSerial=serial;
        QString address=QString::fromUtf8(uri?uri:""),detail=QString::fromUtf8(message?message:"");
        printf("LOAD_FAILURE serial=%u kind=%d tls=%u\n",serial,kind,tls);
        QString title=kind==2?tr("This connection is not secure"):tr("This page can't be opened");
        QString body=kind==2?tr("The site's security certificate could not be verified, so the page was not loaded. Your information could be read or changed by someone else if you continued."):tr("The page could not be loaded. Check the address and your network connection, then try again.");
        if (kind == 3) {
            title = tr("The web page stopped responding");
            body = tr("The browser's web process closed unexpectedly. You can reload this page.");
        }
        QString html=QString::fromLatin1("<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>%1</title>"
            "<style>body{margin:24px;font:18px sans-serif;background:#f4f4f4;color:#262626}h1{font-size:24px;font-weight:normal}p{line-height:1.5}"
            ".a{word-break:break-all;color:#555}.d{color:#777;font-size:15px}a.b{display:inline-block;margin-top:12px;padding:12px 28px;background:#00a8df;color:#fff;text-decoration:none}</style></head>"
            "<body><h1>%1</h1><p>%2</p><p class='a'>%3</p><p class='d'>%4</p>%5</body></html>")
            .arg(htmlEscape(title),htmlEscape(body),htmlEscape(address),htmlEscape(detail),
                 kind==2?QString():QString::fromLatin1("<a class='b' href=\"%1\">%2</a>").arg(htmlEscape(address),htmlEscape(tr("Try Again"))));
        if(!m_engine->show_error_page(m_browser,html.toUtf8().constData(),uri?uri:"about:blank"))puts("FAIL showing load failure page");
        else m_errorPageShown=true;
    }
    void shellStop(){
        if(m_shell && m_shell->initialLoadVisible())m_shell->hideInitialLoad();
        if(m_browser && m_engine->stop)m_engine->stop(m_browser);
    }
    /* ---- Tabs: one WebKit view, a saved session per tab (bb10-tab-list.h).
     * Switching restores the tab's session, so its page is loaded again. */
    void pushTabsToShell(){
        if(!m_shell || !m_tabs)return;
        QList<BB10TabInfo> tabs;int active=bb10_tab_list_active(m_tabs);
        for(int i=0;i<bb10_tab_list_count(m_tabs);++i){
            BB10TabInfo tab;tab.title=QString::fromUtf8(bb10_tab_list_title(m_tabs,i));tab.address=QString::fromUtf8(bb10_tab_list_address(m_tabs,i));tab.active=i==active;tabs.append(tab);
        }
        m_shell->setTabs(tabs);
    }
    /* Keep the active tab's title and address current while its page shows. */
    void syncActiveTabPage(){
        if(!m_tabs || !m_browser || !m_activeTabHasPage)return;
        const char* uri=m_engine->uri(m_browser);const char* title=m_engine->title(m_browser);int active=bb10_tab_list_active(m_tabs);
        if(!uri)uri="";if(!title)title="";
        if(strcmp(uri,bb10_tab_list_address(m_tabs,active)) || strcmp(title,bb10_tab_list_title(m_tabs,active))){
            bb10_tab_list_set_page(m_tabs,active,title,uri);pushTabsToShell();
        }
    }
    /* Store what the active tab needs to come back: its session and whether
     * it was showing the home page. */
    bool leaveActiveTab(){
        if(!m_tabs)return false;
        int active=bb10_tab_list_active(m_tabs);
        bb10_tab_list_set_home(m_tabs,active,!m_shell || m_shell->homeVisible());
        if(m_restoreAfterAttach)return true;
        if(m_browser && m_activeTabHasPage && m_engine->session_save){
            size_t length=0;void* data=m_engine->session_save(m_browser,&length);
            const bool saved=data && bb10_tab_list_set_session(m_tabs,active,data,length);
            if(!saved)printf("TABS session not saved tab=%d\n",active);
            if(data)m_engine->session_free(data);
            return saved;
        }else bb10_tab_list_set_session(m_tabs,active,0,0);
        return true;
    }
    /* Show the (already activated) tab: restore its session or present an
     * empty tab on the home page. */
    void enterActiveTab(){
        if(!m_tabs || !m_shell)return;
        int active=bb10_tab_list_active(m_tabs);size_t length=0;const void* session=bb10_tab_list_session(m_tabs,active,&length);
        m_pendingUri.clear();m_pendingHtml.clear();m_errorPageShown=false;
        m_shell->setErrorMessage(QString());m_shell->setLoading(false);m_wasLoading=false;
        m_restoreAfterAttach=false;
        if(session && sessionWindowPending()){
            m_restoreAfterAttach=true;m_activeTabHasPage=false;m_restoreLoad=false;
            m_shell->setAddressText(QString::fromUtf8(bb10_tab_list_address(m_tabs,active)));
            m_shell->setHomeVisible(bb10_tab_list_home(m_tabs,active)!=0);
            pushTabsToShell();syncShellCapabilities();return;
        }
        if(session && m_browser && m_engine->session_restore && m_engine->session_restore(m_browser,session,length)){
            m_activeTabHasPage=true;m_restoreLoad=true;
            m_shell->setAddressText(QString::fromUtf8(bb10_tab_list_address(m_tabs,active)));
            m_shell->setHomeVisible(bb10_tab_list_home(m_tabs,active)!=0);
        }else{
            if(session)printf("TABS session not restored tab=%d\n",active);
            if(m_browser && m_engine->session_reset)m_engine->session_reset(m_browser);
            m_activeTabHasPage=false;m_restoreLoad=false;
            bb10_tab_list_set_session(m_tabs,active,0,0);bb10_tab_list_set_page(m_tabs,active,"","");
            m_shell->setAddressText(QString());
            m_shell->setHomeVisible(true);
        }
        printf("TABS active=%d count=%d page=%d\n",active,bb10_tab_list_count(m_tabs),m_activeTabHasPage);
        pushTabsToShell();syncShellCapabilities();
    }
    void toggleIncognito()
    {
        if(!m_shell || !m_tabs || !m_engine->createSession || !m_engine->prepareWindow || m_switchingSession)return;
        QScopedValueRollback<bool> switching(m_switchingSession);
        m_switchingSession=true;
        const bool entering=!m_shell->incognito();
        if(entering && !leaveActiveTab()){
            m_shell->setErrorMessage(tr("The current tab could not be saved"));
            return;
        }
        BB10TabList* nextTabs=entering?bb10_tab_list_new():m_normalTabs;
        if(!nextTabs){m_shell->setErrorMessage(tr("The browser session could not be opened"));return;}

        if(m_browser){
            endTouchGesture("session-change");
            setInputOwner(OwnerBackground,"session-change");
            fccHide(false);m_fccResumeIme=false;
            m_editorCacheValid=false;m_lastEditorTapDownAt=0;
            closePageWordNative();m_pageWordPending=0;
            dismissEditorPaste();m_editPasteConfirmDeadline=0;
            m_dialogs->sync(BB10ScriptDialogRequest());m_options->sync(BB10OptionMenuRequest());
            m_engine->visible(m_browser,0);
            void* old=m_browser;m_browser=0;
            m_engine->destroy(old);
            m_nativeTouchEnabled=false;
            m_failureSerial=m_recordedCommit=m_newWindowSerial=m_blockedSeen=m_unwrapSeen=0;
            m_thumbnailCommit=m_thumbnailRequest=0;m_thumbnailUrl=QUrl();
            m_blockedNotice.clear();m_shellFrameReported=false;
        }
        m_sessionWindow=0;m_attached=false;m_restoreAfterAttach=false;
        m_control->setWindowId(QString::fromLatin1("bb10-browser-session-%1").arg(++m_sessionGeneration));
        if(entering)m_normalTabs=m_tabs;
        else {bb10_tab_list_free(m_tabs);m_normalTabs=0;}
        m_tabs=nextTabs;
        m_failed=false;
        m_shell->setIncognito(entering);
        enterActiveTab();
        // layoutChanged creates the new WPE view on a later event-loop turn.
    }
    void shellNewTab(){
        if(!m_tabs || !m_engine->session_save)return;
        if(bb10_tab_list_count(m_tabs)>=BB10_TAB_MAX){if(m_shell)m_shell->setErrorMessage(tr("Close a tab before opening another"));return;}
        leaveActiveTab();
        if(bb10_tab_list_add(m_tabs)<0){puts("TABS add failed");return;}
        enterActiveTab();
    }
    void shellTabSelected(int index){
        if(!m_tabs || index==bb10_tab_list_active(m_tabs) || index<0 || index>=bb10_tab_list_count(m_tabs))return;
        leaveActiveTab();
        if(bb10_tab_list_activate(m_tabs,index))enterActiveTab();
    }
    void shellTabClose(int index){
        if(!m_tabs || index<0 || index>=bb10_tab_list_count(m_tabs))return;
        if(m_shell && m_shell->incognito() && bb10_tab_list_count(m_tabs)==1){toggleIncognito();return;}
        bool wasActive=index==bb10_tab_list_active(m_tabs);
        if(bb10_tab_list_close(m_tabs,index)<0)return;
        /* The closed tab's page is gone; show whichever tab is active now. */
        if(wasActive)enterActiveTab();else pushTabsToShell();
    }
    /* A page asked for a new window by user action: open it as a new tab. */
    void syncNewWindowRequest(){
        if(!m_browser || !m_engine->new_window_peek || !m_tabs)return;
        const char* uri=0;unsigned serial=m_engine->new_window_peek(m_browser,&uri);
        if(!serial || serial==m_newWindowSerial)return;
        m_newWindowSerial=serial;
        QString address=QString::fromUtf8(uri?uri:"");
        if(bb10_tab_list_count(m_tabs)>=BB10_TAB_MAX){navigateText(address);return;} /* no room: open here */
        shellNewTab();navigateText(address);
    }
    void shellAddBookmark(){
        if(!m_library || !m_browser || !m_shell || m_shell->homeVisible())return;
        const char* uri=m_engine->uri(m_browser);const char* pageTitle=m_engine->title(m_browser);
        m_library->addBookmark(QString::fromUtf8(uri?uri:""),QString::fromUtf8(pageTitle?pageTitle:""));
    }
    void recentVisitsChanged(const QVariantList& visits){
        if(!m_shell)return;
        m_shell->setRecentVisits(visits);
        // The first snapshot attempt may precede completion of the SQLite visit.
        if(!visits.isEmpty() && m_browser && m_engine->uri && m_engine->commit_serial &&
           m_engine->commit_serial(m_browser)==m_thumbnailCommit && m_thumbnailRequest!=m_thumbnailCommit){
            const char* uri=m_engine->uri(m_browser);
            if(uri && m_shell->hasHomeTile(QUrl(QString::fromUtf8(uri))))m_thumbnailCommit=0;
        }
    }
    void libraryOpen(const QString& url){navigateText(url);}
    void libraryReady(bool){if(m_shell && m_browser)syncShellCapabilities();else if(m_shell)m_shell->setCapabilities(baseShellCapabilities());}
    void shellRestoreWebFocus(){if(m_shell && !m_shell->homeVisible() && !m_shell->libraryVisible() && !sessionWindowPending())m_control->requestFocus();}
    void shellFocusChanged(bool focused){
        /* Focus moving away from the page is a different owner, not just a
         * "web focus = 0": exactly one place decides, so the address bar and
         * the engine cannot both believe they are receiving keys. */
        if(!focused && m_pageWordNativeSerial)return;
        if(!focused && m_fccSerial && applicationIsForeground() && !m_address->isFocused()){
            // The native overlay borrows Screen focus; WPE retains the DOM editor.
            setInputOwner(OwnerNativeEditor,"native-editor-focus");
            return;
        }
        if(focused && m_shell && !m_shell->homeVisible())setInputOwner(OwnerWeb,"view-focus");
        else if(!focused)setInputOwner(m_address && m_address->isFocused()?OwnerAddress:OwnerBackground,"view-blur");
        if(m_browser && m_engine->focus)m_engine->focus(m_browser,focused && applicationIsForeground()?1:0);
    }
    void addressFocusChanged(bool focused){
        if(focused)setInputOwner(OwnerAddress,"address-focus");
        else if(m_control->isFocused() && m_shell && !m_shell->homeVisible())setInputOwner(OwnerWeb,"address-blur");
    }
    /* A menu covers the page: input belongs to the menu, not to the page
     * behind it, until it closes. */
    void menuChanged(bool open){
        if(open)setInputOwner(OwnerPanel,"menu-open");
        else if(m_shell && !m_shell->homeVisible())setInputOwner(OwnerWeb,"menu-closed");
    }
    void syncShellCapabilities(){
        if(!m_shell || !m_browser)return;
        unsigned caps=BB10BrowserShell::Navigate|BB10BrowserShell::Home|BB10BrowserShell::Reload;
        if(m_downloads)caps|=BB10BrowserShell::Downloads;
        if(!m_searchTemplate.isEmpty())caps|=BB10BrowserShell::Search;
        if(m_library && m_library->isReady())caps|=BB10BrowserShell::Bookmarks|BB10BrowserShell::History|BB10BrowserShell::SelectItems;
        if(m_tabs && m_engine->session_save)caps|=BB10BrowserShell::NewTab;
        if(m_engine->set_desktop && m_engine->has_reloadable_uri)caps|=BB10BrowserShell::DesktopMode;
        if(m_tabs && m_engine->session_save && m_engine->createSession && m_engine->prepareWindow)caps|=BB10BrowserShell::PrivateBrowse;
        if(m_engine->can_back && m_engine->can_back(m_browser))caps|=BB10BrowserShell::Back;
        if(m_engine->can_forward && m_engine->can_forward(m_browser))caps|=BB10BrowserShell::Forward;
        if(caps!=m_shellCapabilities){m_shellCapabilities=caps;m_shell->setCapabilities(caps);}
    }
    void pumpShellHistoryTest(){
        if(monotonicMilliseconds()>m_shellHistoryDeadline){printf("FAIL shell history timeout phase=%d\n",m_shellHistoryPhase);m_shellHistoryPhase=-1;QCoreApplication::exit(21);return;}
        if(!applicationIsForeground())return;
        if(m_shellHistoryPhase==0){m_shellHistoryPhase=1;navigateText(QString::fromLatin1("https://example.com/?bb10-history=one"));return;}
        if(!m_browser || !m_engine->finished(m_browser) || m_engine->failed(m_browser))return;
        const char* uri=m_engine->uri(m_browser);if(!uri)return;
        if(m_shellHistoryPhase==1 && !strcmp(uri,"https://example.com/?bb10-history=one")){
            puts("SHELL_HISTORY first loaded");m_shellHistoryPhase=2;shellHome();navigateText(QString::fromLatin1("https://example.com/?bb10-history=two"));
        }else if(m_shellHistoryPhase==2 && !strcmp(uri,"https://example.com/?bb10-history=two") && (m_shellCapabilities&BB10BrowserShell::Back)){
            puts("SHELL_HISTORY second loaded; back enabled");m_shellHistoryPhase=3;back();
        }else if(m_shellHistoryPhase==3 && !strcmp(uri,"https://example.com/?bb10-history=one") && (m_shellCapabilities&BB10BrowserShell::Forward)){
            puts("SHELL_HISTORY back loaded; forward enabled");m_shellHistoryPhase=4;forward();
        }else if(m_shellHistoryPhase==4 && !strcmp(uri,"https://example.com/?bb10-history=two")){
            puts("PASS shell host history state and back/forward navigation; no touch interaction tested");m_shellHistoryPhase=-1;QCoreApplication::exit(0);
        }
    }
    void shellHome(){if(m_library && m_library->isVisible())m_library->hide();if(m_shell){m_shell->setLoading(false);m_shell->setErrorMessage(QString());m_shell->setHomeVisible(true);}setInputOwner(OwnerBackground,"home");}
    void captureHomeThumbnail(const QUrl& url)
    {
        BB10LoopScope profile("host_thumbnail_capture");
        if(m_shell->incognito()||!m_engine->home_snapshot_request||!m_engine->home_snapshot_result||!m_engine->commit_serial||m_errorPageShown||
            m_contact||!m_thumbnailEncodingUrl.isEmpty()||
            monotonicMilliseconds()-m_contactLastActivity<350||!applicationIsForeground())return;
        const unsigned commit=m_engine->commit_serial(m_browser);
        if(!commit||commit==m_thumbnailCommit)return;
        if(!m_shell->hasHomeTile(url)){m_thumbnailCommit=commit;return;}
        if(m_thumbnailRequest!=commit){
            if(m_engine->home_snapshot_request(m_browser,commit)){m_thumbnailRequest=commit;m_thumbnailUrl=url;}
            return;
        }
        const unsigned char* pixels=0;
        int width=0,height=0,stride=0;
        const int status=m_engine->home_snapshot_result(m_browser,commit,&pixels,&width,&height,&stride);
        if(status<0)return;
        m_thumbnailCommit=commit;
        if(!status||m_thumbnailUrl!=url){
            if(m_engine->release_home_snapshot)m_engine->release_home_snapshot(m_browser,commit);
            if(m_touchTrace)puts("HOME_THUMBNAIL snapshot unavailable");
            return;
        }
        // QImage must own the pixels before the engine releases the snapshot.
        const QImage source=QImage(pixels,width,height,stride,QImage::Format_ARGB32_Premultiplied).copy();
        if(m_engine->release_home_snapshot)m_engine->release_home_snapshot(m_browser,commit);
        if(source.isNull())return;
        m_thumbnailEncodingUrl=url;
        m_thumbnailEncoding=QtConcurrent::run(encodeHomeThumbnail,source);
    }
    void publishHomeThumbnail()
    {
        if(!m_shell||m_thumbnailEncodingUrl.isEmpty()||!m_thumbnailEncoding.isFinished()||
           m_contact||monotonicMilliseconds()-m_contactLastActivity<350)return;
        BB10LoopScope profile("host_thumbnail_publish");
        const QByteArray thumbnail=m_thumbnailEncoding.result();
        if(!thumbnail.isEmpty())m_shell->setHomeThumbnail(m_thumbnailEncodingUrl,thumbnail);
        m_thumbnailEncodingUrl=QUrl();
        if(m_touchTrace)printf("HOME_THUMBNAIL stored bytes=%d\n",thumbnail.size());
    }
    void changePageZoom(int action)
    {
        if(!m_browser||!m_shell||m_shell->homeVisible()||!m_engine->set_layout_zoom)return;
        const int percent=action?qBound(50,m_pageZoomPercent+action*10,200):defaultPageZoomPercent;
        if(percent==m_pageZoomPercent||!m_engine->set_layout_zoom(m_browser,percent))return;
        m_pageZoomPercent=percent;
        m_shell->setPageZoomPercent(percent);
        QSettings settings(QLatin1String(pagePreferencesFile),QSettings::IniFormat);
        settings.setValue(QLatin1String(pageZoomKey),percent);
        settings.sync();
        if(settings.status()!=QSettings::NoError)
            fputs("Could not save browser page zoom preference\n",stderr);
        if(m_touchTrace || m_closeLab)printf("PAGE_ZOOM layout percent=%d\n",percent);
    }
    void shellDesktop(bool desired){if(desired!=m_desktop)toggleDesktop();}
    void toggleDesktop(){
        if(!m_browser || !m_engine->set_desktop)return;
        bool next=!m_desktop;if(!m_engine->set_desktop(m_browser,next?1:0))return;
        m_desktop=next;if(m_shell)m_shell->setDesktopMode(m_desktop);else if(m_mode)m_mode->setText(m_desktop?tr("Mobile Version"):tr("Desktop Version"));
        if(m_engine->has_reloadable_uri && m_engine->has_reloadable_uri(m_browser))m_engine->reload(m_browser);
    }
    void back(){endTouchGesture("back");if(m_browser)m_engine->back(m_browser);}
    void forward(){endTouchGesture("forward");if(m_browser)m_engine->forward(m_browser);}
    void reload(){endTouchGesture("reload");if(m_browser)m_engine->reload(m_browser);}
    void clearKeySelfTest(){if(m_nativeTest)m_nativeTest->setText("");if(m_browser)m_engine->load_html(m_browser,keySelfTestFixture);m_lastDown.clear();m_lastUp.clear();if(m_keyStatus)m_keyStatus->setText(QString::fromUtf8("按键：等待输入"));}
    void toggleKeyRecording(){
        if(!m_recordButton || !m_keyStatus)return;
        if(!m_recording){m_recorded.clear();m_pressedKeys.clear();m_recordLastTime=0;m_recordOverflow=false;m_recording=true;m_recordButton->setText(QString::fromUtf8("结束录制"));m_keyStatus->setText(QString::fromUtf8("录制中：请只输入测试按键"));return;}
        if(!m_pressedKeys.isEmpty()){m_keyStatus->setText(QString::fromUtf8("请松开所有按键后再结束"));return;}
        m_recording=false;m_recordButton->setText(QString::fromUtf8("开始录制"));
        if(m_recordOverflow || m_recorded.isEmpty()){m_keyStatus->setText(QString::fromUtf8("未保存：无按键或记录过长"));return;}
        QByteArray path=qgetenv("SANDBOX")+"/data/keyboard-selftest-recording.txt",temp=path+".tmp";
        QByteArray data("BB10_KEYS_V1\n");
        for(int i=0;i<m_recorded.size();++i){const RecordedPhysicalKey& key=m_recorded[i];data+=QByteArray::number(key.delay)+' '+QByteArray::number(key.cap)+' '+QByteArray::number(key.symbol)+' '+QByteArray::number(key.modifiers)+' '+QByteArray::number(key.pressed)+' '+QByteArray::number(key.repeat)+'\n';}
        QFile file(QString::fromUtf8(temp));bool ok=file.open(QIODevice::WriteOnly|QIODevice::Truncate);
        if(ok){ok=::fchmod(file.handle(),0600)==0 && file.write(data)==data.size() && file.flush();file.close();}
        if(ok)ok=::rename(temp.constData(),path.constData())==0;
        if(!ok)QFile::remove(QString::fromUtf8(temp));
        m_keyStatus->setText(ok?QString::fromUtf8("已保存 %1 个按键事件").arg(m_recorded.size()):QString::fromUtf8("录制保存失败"));
    }
    void observeSelfTestKey(bb::cascades::KeyEvent* event){
        if(!m_keyStatus || !event)return;
        if(m_recording){
            bool down=event->isPressed(),repeat=down && m_pressedKeys.contains(event->keycap());
            if(down)m_pressedKeys.insert(event->keycap());else m_pressedKeys.remove(event->keycap());
            long long now=monotonicMilliseconds(),delta=m_recordLastTime?now-m_recordLastTime:0;m_recordLastTime=now;
            if(delta<0)delta=0;if(delta>5000)delta=5000;
            RecordedPhysicalKey key={(int)delta,event->keycap(),event->key(),(event->isShiftPressed()?1:0)|(event->isCtrlPressed()?2:0)|(event->isAltPressed()?4:0),down?1:0,repeat?1:0};
            if(m_recorded.size()<256)m_recorded.append(key);else m_recordOverflow=true;
        }
        QString detail=QString::fromUtf8("码:%1 值:%2 Alt:%3 Shift:%4 Ctrl:%5").arg(event->keycap()).arg(event->key()).arg(event->isAltPressed()?1:0).arg(event->isShiftPressed()?1:0).arg(event->isCtrlPressed()?1:0);
        if(event->isPressed())m_lastDown=detail;else m_lastUp=detail;
        m_keyStatus->setText(QString::fromUtf8("按下 ")+m_lastDown+QString::fromUtf8("\n松开 ")+m_lastUp);
    }
    void touched(bb::cascades::TouchEvent* event){
        if(!m_browser || !event)return;unsigned phase;
        if(!m_nativeContacts.isEmpty() && !m_deliveringNativeTouch)return;
        static const bool scrollTrace=qgetenv("BB10_RESEARCH_SCROLL_TRACE")=="1";
        if(m_closeLab && !event->isMove() && event->localX()>500 && event->localY()<150)
            fprintf(stderr,"CLOSE_HOST local=%.1f/%.1f down=%d up=%d\n",event->localX(),event->localY(),event->isDown(),event->isUp());
        if(scrollTrace){
            char line[160];
            int n=snprintf(line,sizeof(line),"SCROLL_TRACE stage=touch_host us=%lld down=%d up=%d cancel=%d y=%.0f\n",
                monotonicMilliseconds()*1000,event->isDown(),event->isUp(),event->isCancel(),event->localY());
            if(n>0 && n<(int)sizeof(line))(void)write(STDOUT_FILENO,line,n);
        }
        if(m_pinchActive)return;
        if(m_options->active() && (event->isDown() || event->isUp() || event->isCancel()))printf("OPTION_MENU page_touch_while_open down=%d up=%d cancel=%d\n",event->isDown(),event->isUp(),event->isCancel());
        QByteArray isolated=touchIsolationPath("touch-isolation-cascades");
        if(!isolated.isEmpty() && access(isolated.constData(),F_OK)==0){if(event->isDown())puts("TOUCH_ISOLATION cascades-only");return;}
        /* The web view is the only source of page touches; the name is kept so
         * lines from older packages stay distinguishable. */
        const QObject* touchSource=sender();
        const char* touchFrom=touchSource==(const QObject*)m_control?"view":(touchSource?"other":"direct");
        if(!webInteractionAllowed()){
            if(event->isDown() || event->isCancel())printf("TOUCH_HOST blocked reason=%s owner=%s home=%d menu=%d dialog=%d foreground=%d\n",touchFrom,inputOwnerName(m_owner),m_shell?m_shell->homeVisible():-1,m_shell?m_shell->menuOpen():-1,m_dialogs->active(),applicationIsForeground());
            return;
        }
        const QPointF raw(event->localX(),event->localY());
        /* The system TextSelectionMenu is a separate dialog window. Leave its
         * own taps alone; cancelling it here on Down prevented the paste
         * button from ever being reported by dialogservice. */
        if(event->isDown() && m_editPasteMenuSerial && m_editPasteMenuHit.contains(raw)){
            printf("PASTE_MENU touch left to system x=%.0f y=%.0f\n",raw.x(),raw.y());
            return;
        }
        const long long contactNow=monotonicMilliseconds();
        if(m_fccTest && event->isDown())
            printf("TOUCH_TRACE host_down x=%.0f y=%.0f fcc=%d owner=%s\n",
                raw.x(),raw.y(),m_fccSerial!=0,inputOwnerName(m_owner));
        // Keep one translation for the whole gesture: deltas and release
        // velocity remain in physical pixels, including near an edge.
        if(event->isDown())m_contactBias=webBiasAt(raw);
        const QPointF point=raw-m_contactBias;
        if(event->isDown()){
            /* Decide focus before touching WebKit: the first contact on a
             * field only focuses it and must not offer paste. A cached field
             * is not enough; WebKit must still report an editable caret. */
            const bool inNativeEditor=m_fccSerial && m_fccField.contains(raw);
            const bool inCachedEditor=inNativeEditor || (m_editorCacheValid && m_editorCacheField.contains(raw));
            if(!inCachedEditor)m_editorCacheValid=false;
            m_editorCaretAtDown=QRectF();
            const bool editorCaretActive=caretFromGeometry(&m_editorCaretAtDown);
            // When geometry is available the snapshot must identify the same
            // field. A caret in another input cannot make this a repeat tap.
            m_editorActiveAtDown=inNativeEditor || (inCachedEditor && !editorCaretActive);
            m_editorDoubleTap=contactNow-m_lastEditorTapDownAt<420
                && qAbs(raw.x()-m_lastEditorTapX)<30 && qAbs(raw.y()-m_lastEditorTapY)<30;
            m_lastEditorTapDownAt=contactNow;
            m_lastEditorTapX=raw.x();m_lastEditorTapY=raw.y();
            if(m_fccTest)printf("TOUCH_TRACE editor_state cache=%d geom=%d native=%d active=%d double=%d\n",
                inCachedEditor,editorCaretActive,inNativeEditor,m_editorActiveAtDown,m_editorDoubleTap);
            if(m_fccSerial && m_fccField.contains(raw)){
                fccNoteNativeContact();
                printf("TOUCH_TRACE native_field_down x=%.0f y=%.0f sel=%d-%d\n",raw.x(),raw.y(),m_fccStart,m_fccEnd);
                // The stock editor owns the entire contact, including its menu.
                m_nativeFieldContact=true;
                dismissEditorPaste();
                return;
            }
            if(m_contact){
                if(m_touchTrace)printf("TOUCH_HOST down_while_contact age_ms=%lld\n",monotonicMilliseconds()-m_contactStart);
                endTouchGesture("missed-up");
            }
            if(m_fccTest && m_engine->fcc_snapshot){
                // Cascades cancels the underlying contact if the overlapping
                // native WebView is removed while dispatching its Down.
                m_fccExitOnRelease=m_fccSerial!=0;
                m_fccPending=0;
                m_fccX=(int)point.x();m_fccY=(int)point.y();
                ++m_fccTapSerial;
            }
            if(!m_fccExitOnRelease && m_owner!=OwnerWeb)setInputOwner(OwnerWeb,"page-touch");
            // Moving Screen focus during Down cancels the contact that
            // arrived from the other editor. Restore it after release.
            m_pageFocusAfterTouch=!m_control->isFocused();
            m_contact=true;m_contactStart=m_contactLastActivity=monotonicMilliseconds();
            m_pageWordPrepared=false;
            m_pageWordTracking=false;
            dismissPageWordMenu();
            dismissEditorPaste();
            m_pageWordPending=0;
            m_pageWordNativeRequested=false;
            m_touchMoved=false;
            m_touchDownX=m_touchLastX=point.x();m_touchDownY=m_touchLastY=point.y();++m_sequence;phase=0;
        }else if(event->isMove()){
            if(!m_contact)return;
            m_contactLastActivity=monotonicMilliseconds();
            m_touchLastX=point.x();m_touchLastY=point.y();
            if(m_pageWordTracking)return;
            const double dx=qRound(point.x())-qRound(m_touchDownX);
            const double dy=qRound(point.y())-qRound(m_touchDownY);
            if(dx*dx+dy*dy>double(m_touchSlop)*m_touchSlop)m_touchMoved=true;
            // The WebKit touch recognizer consumes a Move even when our host
            // still considers the contact a tap. Use one tap/drag boundary.
            if(!m_touchMoved)return;
            phase=1;
        }else if(event->isUp()){
            if(m_nativeFieldContact){
                m_nativeFieldContact=false;
                return;
            }
            if(!m_contact)return;
            // The snapshot that decides the caret UI arrives after release, so
            // keep the contact length here to tell a tap from a held press.
            m_lastTapHoldMs=monotonicMilliseconds()-m_contactStart;
            if(m_fccTest)
                printf("TOUCH_TRACE host_up x=%.0f y=%.0f hold=%lld fcc=%d owner=%s\n",
                    point.x(),point.y(),m_lastTapHoldMs,m_fccSerial!=0,inputOwnerName(m_owner));
            if(!m_pageWordTracking && m_pageWordPrepared && !m_touchMoved &&
                monotonicMilliseconds()-m_contactStart>=500 &&
                m_engine->page_word_status(m_browser,m_sequence)==1)
                beginPageWord();
            m_contact=false;
            if(m_pageWordTracking){
                const bool restoreFocus=m_fccExitOnRelease && m_pageFocusAfterTouch;
                finishFccPageTouch();
                m_touchLastX=point.x();m_touchLastY=point.y();
                m_pageWordTracking=false;
                m_pageFocusAfterTouch=false;
                if(restoreFocus && !m_control->isFocused())m_control->requestFocus();
                return;
            }
            if(!m_touchMoved)closePageWordNative();
            phase=2;
        }else if(event->isCancel()){
            m_nativeFieldContact=false;
            m_fccPending=0;
            // A stock grip can take over a contact after Cascades delivers
            // its Down to the page. Cancel leaves ownership with that grip.
            m_fccExitOnRelease=false;
            if(!m_contact)return;
            m_contact=false;
            if(m_pageWordTracking){
                m_pageWordTracking=false;
                m_pageWordPending=0;
                m_pageFocusAfterTouch=false;
                return;
            }
            phase=3;
        }else return;
        registerIPCWakes(phase==0 || phase==1);
        if(phase!=1 && m_touchTrace)printf("TOUCH_HOST time_ms=%lld phase=%u src=%s x=%.0f y=%.0f focused=%d moved=%d forwarded=%d owner=%s\n",monotonicMilliseconds(),phase,touchFrom,point.x(),point.y(),m_control->isFocused(),m_touchMoved,(int)m_control->forwardedInputTypes(),inputOwnerName(m_owner));
        const float x=phase==2 && !m_touchMoved?m_touchDownX:point.x();
        const float y=phase==2 && !m_touchMoved?m_touchDownY:point.y();
        if(m_engine->timedTouch){
            // Use the contact's event clock for release velocity. Queued
            // callbacks can arrive together after a costly frame or page script.
            const long long now=monotonicMilliseconds();
            const QTime timestamp=event->timestamp();
            if(!phase){
                m_contactClock=QTime::currentTime();
                m_contactClockAnchor=now;
                m_contactLastSample=0;
            }
            long long sample=now;
            if(m_contactClock.isValid() && timestamp.isValid()){
                // The first callback can already be late. Align wall and
                // monotonic clocks at the same instant, independently of Down.
                int elapsed=m_contactClock.msecsTo(timestamp);
                const int day=24*60*60*1000;
                if(elapsed>day/2)elapsed-=day;
                else if(elapsed< -day/2)elapsed+=day;
                sample=qBound(m_contactLastSample,m_contactClockAnchor+elapsed,now);
            }
            if(m_deliveringNativeTouch && m_nativeTouchTime>=0)
                sample=qBound(m_contactLastSample,m_nativeTouchTime,now);
            if(scrollTrace){
                char line[144];
                int n=snprintf(line,sizeof(line),"SCROLL_TRACE stage=contact_clock phase=%u sample_ms=%lld delivery_ms=%lld\n",phase,sample,now);
                if(n>0 && n<(int)sizeof(line))(void)write(STDOUT_FILENO,line,n);
            }
            m_contactLastSample=sample;
            m_engine->timedTouch(m_browser,phase,m_sequence,x,y,(unsigned)sample);
        }else m_engine->touch(m_browser,phase,m_sequence,x,y);
        if(phase==2){
            m_touchLastX=x;m_touchLastY=y;
            finishFccPageTouch(!m_touchMoved);
        }
        if(phase==2 && m_fccTest){
            /* Cascades can deliver a tiny Move even for a stationary tap.
             * Use the actual down/up distance for the editor snapshot; the
             * separate m_touchMoved flag still governs page scrolling. */
            const double tapDx=point.x()-m_touchDownX,tapDy=point.y()-m_touchDownY;
            if(tapDx*tapDx+tapDy*tapDy<=double(m_touchSlop)*m_touchSlop){
                m_fccPending=m_fccTapSerial;
                m_fccRequestAt=monotonicMilliseconds()+95;
                m_fccFocusDeadline=m_fccRequestAt+550;
                if(m_touchTrace)printf("TOUCH_TRACE snapshot_queued serial=%u dx=%.0f dy=%.0f moved=%d\n",
                    m_fccPending,tapDx,tapDy,m_touchMoved);
            }
        }
        if(phase>=2 && m_pageFocusAfterTouch){
            m_pageFocusAfterTouch=false;
            if(phase==2 && m_owner==OwnerWeb && !m_control->isFocused())m_control->requestFocus();
        }
        if(phase==2 && m_shell)m_shell->collapseAddressBar();
    }
    void pinchStarted(bb::cascades::PinchEvent* event)
    {
        if(event && m_nativeContacts.isEmpty() &&
            (!m_engine->viewportTouchAllowed || m_engine->viewportTouchAllowed(m_browser)))
            beginPinch(event->distance(),QPointF(event->midPointX(),event->midPointY()));
    }
    void beginPinch(double distance,const QPointF& center)
    {
        if(!m_engine->magnification||!m_engine->magnify_at||!m_engine->commit_serial||
            !webInteractionAllowed()||!qIsFinite(distance)||distance<24)return;
        if(!m_deliveringNativeTouch)endTouchGesture("pinch");
        if(m_pinchReleased){
            updatePinchHandoff();
            if(m_pinchReleased)return;
        }
        dismissPageWordMenu();
        dismissEditorPaste();
        m_pageWordPending=0;
        if(m_fccSerial||m_fccPending)fccHide();
        m_pinchActive=true;
        m_pinchCommit=m_engine->commit_serial(m_browser);
        m_pinchDistance=distance;
        m_pinchScale=m_engine->magnification(m_browser);
        m_pinchTarget=m_pinchScale;
        m_pinchAnchor=QPoint(qBound(0,qRound(center.x()),qMax(0,qRound(m_frame.width())-1)),
                             qBound(0,qRound(center.y()),qMax(0,qRound(m_frame.height())-1)));
        m_pinchSamples=0;
        m_pinchPreviewAttempted=false;
        if(m_shell&&m_pinchScale>1.0&&m_engine->pinch_snapshot_request&&m_engine->pinch_snapshot_result)
            preparePinchBacking();
    }
    void pinchUpdated(bb::cascades::PinchEvent* event)
    {
        if(event && m_nativeContacts.isEmpty())updatePinch(event->distance());
    }
    void updatePinch(double distance)
    {
        if(!m_pinchActive||!webInteractionAllowed()||
            m_engine->commit_serial(m_browser)!=m_pinchCommit)return;
        if(!qIsFinite(distance)||distance<=0)return;
        /* A fixed start point and damped log-distance give symmetric changes
         * in both directions. Remove the first few percent of finger jitter. */
        const double change=std::log(distance/m_pinchDistance);
        const double travel=qMax(0.0,std::fabs(change)-0.025);
        const double scale=qBound(1.0,m_pinchScale*std::exp(std::copysign(0.70*travel,change)),4.0);
        if(qAbs(scale-m_pinchTarget)<0.003)return;
        m_pinchTarget=scale;
        if(!m_pinchPreviewAttempted){
            m_pinchPreviewAttempted=true;
            m_pinchPreview=m_engine->magnification_ready && capturePinchPreview();
            if(qgetenv("BB10_RESEARCH_SCROLL_TRACE")=="1")
                printf("SCROLL_TRACE stage=pinch_capture ok=%d\n",int(m_pinchPreview));
        }
        if(m_pinchPreview){
            m_shell->scalePinchPreview(scale/m_pinchScale);
            positionPageGrips();
            ++m_pinchSamples;
        }
    }
    void pinchEnded(bb::cascades::PinchEvent*)
    {
        if(m_nativeContacts.isEmpty())finishPinch();
    }
    void cascadesPinchCancelled()
    {
        if(m_pinchActive && m_nativeContacts.isEmpty())pinchCancelled();
    }
    void finishPinch()
    {
        if(!m_pinchActive)return;
        m_pinchActive=false;
        /* A release event can already have a missing finger. The last valid
         * two-finger update is the scale actually shown to the user. */
        if(!webInteractionAllowed()||m_engine->commit_serial(m_browser)!=m_pinchCommit||
            qAbs(m_pinchTarget-m_pinchScale)<0.003){pinchCancelled();return;}
        m_pinchFrames=m_engine->frames(m_browser);
        if(!m_engine->magnify_at(m_browser,m_pinchTarget,m_pinchAnchor.x(),m_pinchAnchor.y())){
            pinchCancelled();
            return;
        }
        if(m_touchTrace || m_closeLab)printf("PAGE_ZOOM visual scale=%.3f start=%.3f preview_updates=%u commits=1\n",
            m_pinchTarget,m_pinchScale,m_pinchSamples);
        if(m_pinchPreview){
            m_pinchReleased=monotonicMilliseconds();
        }
    }
    void pinchCancelled()
    {
        m_pinchActive=false;
        m_pinchReleased=0;
        m_pinchSnapshotSerial=0;
        m_pinchBackingRequested=false;
        if(m_pinchPreview)m_shell->hidePinchPreview();
        m_pinchPreview=false;
        m_gripViewport=QSizeF();
        positionPageGrips();
    }
    void updatePinchHandoff()
    {
        if(!m_pinchActive&&!m_pinchReleased)return;
        if(!webInteractionAllowed()||m_engine->failed(m_browser)||m_engine->commit_serial(m_browser)!=m_pinchCommit){
            pinchCancelled();
            return;
        }
        if(m_pinchActive&&m_pinchBackingRequested){
            if(!m_pinchSnapshotSerial)requestPinchBacking();
            else if(m_pinchPreview&&m_pinchTarget<m_pinchScale){applyPinchBacking();positionPageGrips();}
        }
        if(m_pinchReleased && m_engine->frames(m_browser)!=m_pinchFrames &&
           m_engine->magnification_ready(m_browser)){
            if(m_touchTrace || m_closeLab)printf("PAGE_ZOOM handoff elapsed_ms=%lld frame=1\n",monotonicMilliseconds()-m_pinchReleased);
            pinchCancelled();
        }
    }
    void preparePinchBacking()
    {
        const int width=qRound(m_frame.width()),height=qRound(m_frame.height());
        if(width<2||height<2||width>2048||height>2048)return;
        // At 1x the view can see scale times as far in each direction from
        // the anchor. Capture that union once at roughly screen resolution.
        const double margin=m_pinchScale-1.0;
        const int left=qCeil(m_pinchAnchor.x()*margin)+2;
        const int top=qCeil(m_pinchAnchor.y()*margin)+2;
        const int right=qCeil((width-m_pinchAnchor.x())*margin)+2;
        const int bottom=qCeil((height-m_pinchAnchor.y())*margin)+2;
        m_pinchBackingRect=QRect(-left,-top,width+left+right,height+top+bottom);
        m_pinchBackingRequested=true;
        requestPinchBacking();
    }
    void requestPinchBacking()
    {
        if(++m_nextPinchSnapshot==0)++m_nextPinchSnapshot;
        const QRect& rect=m_pinchBackingRect;
        const int pixelWidth=qRound(rect.width()/m_pinchScale);
        const int pixelHeight=qRound(rect.height()/m_pinchScale);
        const int result=m_engine->pinch_snapshot_request(m_browser,m_nextPinchSnapshot,
            rect.x(),rect.y(),rect.width(),rect.height(),pixelWidth,pixelHeight);
        if(result<0)return; // A cancelled gesture still has a paint in flight.
        if(!result){m_pinchBackingRequested=false;return;}
        m_pinchSnapshotSerial=m_nextPinchSnapshot;
    }
    void applyPinchBacking()
    {
        const unsigned char* pixels=0;
        int width=0,height=0,stride=0;
        const int result=m_engine->pinch_snapshot_result(m_browser,m_pinchSnapshotSerial,&pixels,&width,&height,&stride);
        if(result<0)return;
        m_pinchBackingRequested=false;
        if(!result)return;
        bb::ImageData image(bb::PixelFormat::RGBX,width,height);
        if(!image.isValid())return;
        unsigned char* dst=image.pixels();
        for(int y=0;y<height;++y){
            const unsigned char* row=pixels+y*stride;
            unsigned char* out=dst+y*image.bytesPerLine();
            for(int x=0;x<width*4;x+=4){
                out[x]=row[x+2];out[x+1]=row[x+1];out[x+2]=row[x];out[x+3]=255;
            }
        }
        m_shell->setPinchPreviewBacking(image,m_pinchBackingRect,m_pinchAnchor);
        m_shell->scalePinchPreview(m_pinchTarget/m_pinchScale);
        if(m_touchTrace || m_closeLab)printf("PAGE_ZOOM backing region=%d,%d %dx%d pixels=%dx%d\n",
            m_pinchBackingRect.x(),m_pinchBackingRect.y(),m_pinchBackingRect.width(),m_pinchBackingRect.height(),width,height);
    }
    bool capturePinchPreview()
    {
        if(!m_shell||!m_engine->frame_region)return false;
        const int width=qRound(m_frame.width()),height=qRound(m_frame.height());
        if(width<2||height<2||width>2048||height>2048)return false;
        bb::ImageData image(bb::PixelFormat::RGBX,width,height);
        if(!image.isValid())return false;
        unsigned char* pixels=image.pixels();
        const int stride=image.bytesPerLine();
        int actualWidth=0,actualHeight=0;
        if(!m_engine->frame_region(m_browser,0,0,width,height,pixels,stride,&actualWidth,&actualHeight)||
            actualWidth!=width||actualHeight!=height)return false;
        /* WPE ARGB8888 is laid out as BGRA on ARM; Cascades takes RGBX. */
        for(int y=0;y<height;++y){
            unsigned char* row=pixels+y*stride;
            for(int x=0;x<width*4;x+=4)qSwap(row[x],row[x+2]);
        }
        const unsigned char* edge=pixels+(height-2)*stride+4*(width-2);
        const unsigned background=0xff000000u|(unsigned(edge[0])<<16)|(unsigned(edge[1])<<8)|edge[2];
        m_shell->showPinchPreview(image,m_pinchAnchor,background);
        return true;
    }
    void keyed(bb::cascades::KeyEvent* event){
        if(!event)return;bool trace=m_focusProbe && ((unsigned)event->keycap()==KEYCODE_RETURN || event->key()==13);
        if(trace)printf("TRACE view key pressed=%d cap=%u key=%u alt=%d ctrl=%d shift=%d view_focused=%d address_focused=%d accepted=%d\n",event->isPressed(),(unsigned)event->keycap(),(unsigned)event->key(),event->isAltPressed(),event->isCtrlPressed(),event->isShiftPressed(),m_control->isFocused(),m_address->isFocused(),event->isAccepted());
        if(m_focusProbe && ((unsigned)event->keycap()==KEYCODE_LEFT_ALT || (unsigned)event->keycap()==KEYCODE_RIGHT_ALT))
            printf("TRACE view ALT key pressed=%d alt=%d view_focused=%d accepted=%d\n",event->isPressed(),event->isAltPressed(),m_control->isFocused(),event->isAccepted());
        if(m_focusProbe && qgetenv("BB10_RESEARCH_IMF_PHYSICAL_KEYS")=="1"){
            unsigned cap=(unsigned)event->keycap(),symbol=(unsigned)event->key();
            bool alpha0=(cap>='a' && cap<='z') || (cap>='A' && cap<='Z');
            bool alpha1=(symbol>='a' && symbol<='z') || (symbol>='A' && symbol<='Z');
            if(alpha0 || alpha1)printf("TRACE web letter_shape pressed=%d alpha0=%d alpha1=%d same_fold=%d upper0=%d upper1=%d\n",event->isPressed(),alpha0,alpha1,alpha0 && alpha1 && ((cap|32u)==(symbol|32u)),cap>='A' && cap<='Z',symbol>='A' && symbol<='Z');
        }
        /* Content-free diagnostic: that a key arrived, never which key. */
        if(m_touchTrace)printf("KEY_HOST source=%s pressed=%d view_focused=%d address_focused=%d accepted=%d\n",m_keyFromPage?"page":"view",event->isPressed(),m_control->isFocused(),m_address?m_address->isFocused():-1,event->isAccepted());
        /* Single delivery point: keys reach the page only while the page owns
         * input. The page-level listener exists for keys that bubbled up from
         * another control, so it must not act while the address bar, a dialog
         * or a menu owns input: one keystroke must never edit two targets. */
        if(m_browser && webInteractionAllowed() && m_owner!=OwnerWeb &&
           (m_control->isFocused() || (m_keyFromPage && m_address && !m_address->isFocused())))
            setInputOwner(OwnerWeb,"key-autopromote");
        if(!m_browser || !webInteractionAllowed() || m_owner!=OwnerWeb){
            if(m_touchTrace && !m_keyFromPage)printf("KEY_HOST dropped reason=not-web-owner owner=%s\n",inputOwnerName(m_owner));
            return;
        }
        restoreFccIme();
        /* Keys can arrive from two paths: the page's own Screen window (engine
         * poll) and this Cascades listener. BB10_RESEARCH_KEY_SINGLE_PATH=1
         * suppresses the listener copy, so the device test can measure whether
         * a key is delivered twice instead of guessing. Default keeps the
         * listener as a fallback. */
        if(m_singleKeyPath && !m_keyFromPage && m_control->forwardedInputTypes()==InputType::Keyboard){
            if(m_touchTrace)printf("KEY_HOST path=cascades-suppressed forwarded=1\n");
            event->accept();return;
        }
        if(!m_control->isFocused() && !(m_keyFromPage && m_shell && !m_address->isFocused()))return;
        /* Remember what is held, so a focus change can release it. */
        if(event->isPressed())m_downKeys.insert((unsigned)event->keycap());else m_downKeys.remove((unsigned)event->keycap());
        if(m_focusProbe && qgetenv("BB10_RESEARCH_IMF_ALT_EXPERIMENT")=="1" && ((unsigned)event->keycap()==KEYCODE_LEFT_ALT || (unsigned)event->keycap()==KEYCODE_RIGHT_ALT)){
            unsigned qnxModifiers=(event->isShiftPressed()?1u:0u)|(event->isCtrlPressed()?2u:0u)|(event->isAltPressed()?4u:0u);
            if(m_engine->screen_note_alt && m_engine->screen_note_alt(m_browser,event->isPressed()?1:0))qnxModifiers=event->isPressed()?(qnxModifiers|4u):(qnxModifiers&~4u);
            int sent=m_engine->native_modifier_fixture && m_engine->native_modifier_fixture(m_browser,event->isPressed()?1:0,(unsigned)event->keycap(),qnxModifiers);
            printf("TRACE IMF modifier dispatched pressed=%d transfer=%d\n",event->isPressed(),sent);
            if(sent){event->accept();return;}
        }
        if(m_focusProbe && qgetenv("BB10_RESEARCH_IMF_ALT_EXPERIMENT")=="1" && (unsigned)event->keycap()==KEYCODE_RETURN && event->key()==13){
            int screenPending=m_engine->screen_alt_enter_pending?m_engine->screen_alt_enter_pending(m_browser):-1;
            bool pending=screenPending>=0?!!screenPending:m_altExperimentDown;
            if(event->isPressed() && pending){event->accept();return;}
            if((event->isPressed() && (event->isAltPressed() || (m_engine->screen_alt_held && m_engine->screen_alt_held(m_browser)))) || (!event->isPressed() && pending)){
                int sent=m_engine->native_alt_fixture && m_engine->native_alt_fixture(m_browser,event->isPressed()?1:0);
                printf("TRACE IMF ALT dispatched pressed=%d transfer=%d\n",event->isPressed(),sent);
                if(event->isPressed())m_altExperimentDown=sent;else m_altExperimentDown=false;
                if(screenPending>=0 && m_engine->screen_note_alt_enter)m_engine->screen_note_alt_enter(m_browser,event->isPressed()?1:0,sent);
                if(sent || !event->isPressed()){event->accept();return;}
            }
        }
        unsigned modifiers=(event->isCtrlPressed()?1u:0u)|(event->isShiftPressed()?2u:0u)|(event->isAltPressed()?4u:0u);
        /* The IME owns physical keys whenever it is running. This listener is
         * the fallback for keys that never reach the view's own Screen queue
         * (the poll path goes quiet whenever Screen focus moves), and it used
         * to hand those keys straight to WebKit, skipping the input service
         * entirely: that is the "only Latin letters, candidate bar stuck"
         * state, and it is also how a stray Return could still submit a form.
         * Hand them to the same physical-key sender first; only fall through
         * to WebKit when there is no IMF session or the service refuses. */
        unsigned symbol=(unsigned)event->key();
        if(event->isAltPressed() && !event->isCtrlPressed() && symbol==(unsigned)event->keycap()){
            // Cascades exposes the active Alt layer as a boolean. Let the
            // system's current keyboard layout resolve an untranslated keycap.
            const QString translated=event->toUnicode(bb::cascades::KeyModifier::Alt);
            if(translated.size()==1 && translated.at(0)>=QLatin1Char('0') && translated.at(0)<=QLatin1Char('9'))
                symbol=translated.at(0).unicode();
        }
        if(qgetenv("BB10_RESEARCH_IMF_PHYSICAL_KEYS")=="1"){
            unsigned qnxModifiers=(event->isShiftPressed()?1u:0u)|(event->isCtrlPressed()?2u:0u)|(event->isAltPressed()?4u:0u);
            int sent=m_engine->physical_key_fixture && m_engine->physical_key_fixture(m_browser,event->isPressed()?1:0,(unsigned)event->keycap(),symbol,qnxModifiers,modifiers);
            if(m_touchTrace)printf("KEY_HOST imf posted=%d\n",sent);
            if(sent){event->accept();return;}
        }
        int handled=m_engine->qnx_key(m_browser,event->isPressed(),(unsigned)event->keycap(),symbol,modifiers);
        if(m_touchTrace)printf("KEY_HOST forwarded handled=%d\n",handled);
        if(handled)event->accept();if(trace)printf("TRACE view key bridge_handled=%d accepted=%d\n",handled,event->isAccepted());
    }
    /* Page-level listener: receives keys that bubble up from whichever
     * control has focus. Skip events the web view listener already took. */
    void keyedOnPage(bb::cascades::KeyEvent* event){
        if(!event || event->isAccepted())return;
        m_keyFromPage=true;keyed(event);m_keyFromPage=false;
    }
    void scriptDialogAnswered(unsigned serial,bool accepted,const QString& text,bool suppress){
        QByteArray utf8=text.toUtf8();
        if(!m_browser || !m_engine->dialog_respond || !m_engine->dialog_respond(m_browser,serial,accepted?1:0,utf8.constData(),suppress?1:0))
            printf("SCRIPT_DIALOG stale answer serial=%u\n",serial);
        else printf("SCRIPT_DIALOG answered serial=%u accepted=%d suppress=%d\n",serial,accepted,suppress);
    }
    void optionMenuChosen(unsigned serial,int index){
        if(!m_browser || !m_engine->option_respond)return;
        bool ok=m_engine->option_respond(m_browser,serial,index)!=0;
        /* The engine rejects disabled rows and group headers; close the popup
         * instead of leaving the page waiting for an answer. */
        if(!ok && index!=-1)ok=m_engine->option_respond(m_browser,serial,-1)!=0;
        printf("OPTION_MENU answered serial=%u chosen=%d applied=%d\n",serial,index,ok);
    }
    /* A <select> popup keeps the page focused: the element stays the
     * focused control while the native list is open, as with other ports'
     * pickers. Removing web focus here would blur the page. */
    void optionMenuActive(bool active){
        printf("OPTION_MENU active=%d web_focus_unchanged=1\n",active);
        if(active){setInputOwner(OwnerPanel,"option-open");return;}
        if(m_dialogs->active() || (m_downloads && m_downloads->active()))return;
        if(m_shell && m_shell->homeVisible())return;
        if(m_control->isFocused())setInputOwner(OwnerWeb,"option-closed");
    }
    void scriptDialogActive(bool active){
        if(!m_browser || !m_engine->focus)return;
        if(active){setInputOwner(OwnerNativeDialog,"script-dialog");return;}
        if(m_dialogs->active() || (m_downloads && m_downloads->active()))return;
        /* The system dialog may not move Cascades focus, so restore the web
         * view directly when its control still holds focus. */
        if(m_shell && m_shell->homeVisible()){setInputOwner(OwnerBackground,"dialog-closed-home");return;}
        if(m_control->isFocused())setInputOwner(OwnerWeb,"dialog-closed");
        else if(m_shell)m_control->requestFocus();
    }
    void suspendWebFocus(){setInputOwner(OwnerBackground,"lifecycle-suspend");if(m_browser && m_engine->focus){m_altExperimentDown=false;m_engine->focus(m_browser,0);if(m_focusProbe)puts("TRACE web lifecycle focus=0");}}
    void resumeWebFocus(){
        if(!m_browser)return;
        if(!applicationIsForeground())return;
        if(m_shell && (m_shell->homeVisible() || m_shell->menuOpen()))return;
        if(m_dialogs->active() || (m_downloads && m_downloads->active()))return;
        setInputOwner(OwnerWeb,"lifecycle-resume");
        if(m_engine->focus && m_control->isFocused())m_engine->focus(m_browser,1);
        if(m_focusProbe)puts("TRACE web lifecycle focus=1");
    }
    void traceViewFocus(bool focused){if(m_focusProbe){if(!focused)m_altExperimentDown=false;printf("TRACE view focused=%d\n",focused);if(qgetenv("BB10_RESEARCH_SNAPSHOT_EDITOR_PROBE")=="1"){if(focused)resumeWebFocus();else suspendWebFocus();}}}
    void traceAddressFocus(bool focused){if(m_focusProbe)printf("TRACE address focused=%d\n",focused);}
    void traceAddressSubmit(){if(m_focusProbe)printf("TRACE address submitted view_focused=%d address_focused=%d\n",m_control->isFocused(),m_address->isFocused());}
    void tracePageKey(bb::cascades::KeyEvent* event){if(m_focusProbe && event && ((unsigned)event->keycap()==KEYCODE_RETURN || event->key()==13))printf("TRACE page key pressed=%d cap=%u key=%u view_focused=%d address_focused=%d accepted=%d\n",event->isPressed(),(unsigned)event->keycap(),(unsigned)event->key(),m_control->isFocused(),m_address->isFocused(),event->isAccepted());}
private:
    Engine* m_engine;BB10ScriptDialogPresenter* m_dialogs;BB10OptionMenuPresenter* m_options;ForeignWindowControl* m_control;TextField* m_address;Button* m_mode;BB10BrowserShell* m_shell;QByteArray m_pendingUri,m_pendingHtml,m_exitRecoveryHtml,m_searchTemplate;unsigned m_failureSerial=0,m_recordedCommit=0;bool m_errorPageShown=false;BB10LibraryController* m_library=0;BB10TabList* m_tabs=bb10_tab_list_new();bool m_activeTabHasPage=false,m_restoreLoad=false;unsigned m_newWindowSerial=0;unsigned m_blockedSeen=0;QString m_blockedNotice;unsigned m_unwrapSeen=0;bool m_keyFromPage=false;bool m_touchMoved=false;float m_touchDownX=0,m_touchDownY=0;bool m_touchTrace=qgetenv("BB10_RESEARCH_TOUCH_TRACE")=="1";bool m_wasLoading=false;long long m_loadStart=0;bool m_dialogFixturePending=false,m_dialogFixture=false;bool m_shellFrameReported=false;unsigned m_shellCapabilities=0;int m_shellHistoryPhase=-1;long long m_shellHistoryDeadline=0;int m_exitRecoveryPhase=-1,m_exitDriverPhase=-1;long long m_exitRecoveryDeadline=0,m_exitDriverDeadline=0;bool m_cursorWaitReported=false,m_cursorBeginReported=false;Label* m_keyStatus;Button* m_recordButton;TextField* m_nativeTest;QString m_lastDown,m_lastUp;QVector<RecordedPhysicalKey> m_recorded;QSet<int> m_pressedKeys;bool m_recording,m_recordOverflow;long long m_recordLastTime;void* m_browser;void* m_asyncQueue;QTimer* m_timer;QRectF m_frame;bool m_selftest;bool m_httpsTest;bool m_tapTest;bool m_focusProbe;bool m_asyncTest;bool m_modeTest;int m_perfTest;bool m_idleTest;bool m_routeActive;bool m_desktop;bool m_attached;bool m_failed;bool m_contact;bool m_focusObserved;bool m_submitObserved;bool m_foregroundPerfStarted;bool m_nativeInputObserved;bool m_altExperimentDown;unsigned m_altCallbackCount,m_sequence;int m_testPhase;unsigned m_testFrames;unsigned m_mobileWidth;long long m_tapStart,m_cpuStart;InputOwner m_owner;const char* m_ownerReason;long long m_contactStart;unsigned m_gestureAborts;float m_touchLastX,m_touchLastY;QSet<unsigned> m_downKeys;bool m_singleKeyPath=qgetenv("BB10_RESEARCH_KEY_SINGLE_PATH")=="1";
    quint64 m_selectionMarkerIdentifier=0;
    BB10BrowserDownloads* m_downloads=0;
    bool m_scrollFixturePending=!qgetenv("SANDBOX").isEmpty() && access((qgetenv("SANDBOX")+"/data/bb10-browser/scroll-fixture.flag").constData(),R_OK)==0;
    BB10TabList* m_normalTabs=0;
    unsigned m_sessionGeneration=0;
    bool m_switchingSession=false;
    bool m_restoreAfterAttach=false;
    screen_window_t m_sessionWindow=0;
    const bool m_fccTest=qgetenv("BB10_RESEARCH_FCC_LAYER")=="1";
    const bool m_fccBridgeSelftest=m_fccTest && QFile::exists(
        QString::fromLocal8Bit(qgetenv("SANDBOX"))+QLatin1String("/data/fcc-bridge-selftest"));
    int m_fccBridgePhase=0;
    bool m_fccConnected=false,m_fccBrowserPrimed=false,m_fccNativeContact=false,m_fccExitOnRelease=false;
    unsigned m_fccWaitingForView=0;
    bool m_pageGripAssetChecked=false,m_pageGripAssetAvailable=false;
    Container* m_pageGripStem[2]={0,0};
    ImageView* m_pageGripMarker[2]={0,0};
    Container* m_pageGripHit[2]={0,0};
    QRectF m_pageGripLine[2];
    QSizeF m_gripViewport;
    unsigned m_gripGeometryFrame=0;
    long long m_nextGripQuery=0;
    bool m_gripGeometryInFlight=false;
    QPointF m_pageGripOffset;
    QPoint m_pageGripTarget,m_pageGripLastScreen;
    bb::MemoryInfo* m_memoryInfo=0;
    unsigned m_framesBeforeInitialCommit=0;
    const bool m_navigationTiming=!qgetenv("BB10_RESEARCH_NAV_TRACE").isEmpty();
    int m_pageGripSide=-1;
    bool m_pageGripDirect=false,m_pageGripWaiting=false,m_pageGripDirty=false,m_pageGripReleased=false;
    bool m_pageGripTrace=access("data/bb10-browser/grip-trace.flag",R_OK)==0;
    bb::PpsObject* m_pageWordMenu=0;
    QRectF m_pageWordMenuAnchor;
    QByteArray m_pageWordMenuId;
    unsigned m_pageWordMenuSerial=0,m_pageWordMenuSequence=0;
    /* Standalone paste menu for WPE-owned empty fields. */
    bb::PpsObject* m_editPasteMenu=0;
    QByteArray m_editPasteMenuId;
    unsigned m_editPasteMenuSerial=0,m_editPasteMenuSequence=0;
    QRectF m_editPasteMenuHit;
    unsigned m_editPasteCommit=0;
    /* A paste bubble belongs to a caret that was already in the editor when
     * the contact began. The first tap that merely focuses a field must be
     * left alone; otherwise every random tap with a clipboard offers paste.
     * The cache is filled from the native FCC snapshot (WebKit's own active
     * element), so it does not invent focus from touch coordinates alone. */
    bool m_editorActiveAtDown=false,m_editorDoubleTap=false;
    bool m_nativeFieldContact=false;
    long long m_lastEditorTapDownAt=0;
    int m_lastEditorTapX=-1,m_lastEditorTapY=-1;
    bool m_editorCacheValid=false;
    QRectF m_editorCacheField,m_editorCaretAtDown;
    unsigned m_editorCacheCommit=0;
    /* Pending "paste consumed the clipboard" confirmation: baseline read
     * time captured when the paste was issued, and a deadline after which
     * the watch is dropped without clearing. */
    uint64_t m_editPasteConfirmReadTime=0;
    long long m_editPasteConfirmDeadline=0;
    long long m_lastTapHoldMs=0;
    enum { PageWordCopy, PageWordSelectAll, PageWordShare, PageWordLookup };
    int m_pageWordAction=PageWordCopy;
    unsigned m_pageWordActionSerial=0,m_pageWordShareCommit=0;
    long long m_pageWordActionDeadline=0,m_pageWordShareDeadline=0;
    Invocation* m_pageWordShare=0;
    bool m_pageWordPrepared=false,m_pageWordTracking=false,m_pageWordNativeRequested=false;
    bool m_pageWordDragging=false;
    unsigned m_pageWordHoldStage=0;
    long long m_pageWordNextStageAt=0;
    bool m_pageFocusAfterTouch=false;
    int m_pageWordSentX=0,m_pageWordSentY=0;
    unsigned m_pageWordPending=0,m_pageWordNativeSerial=0,m_pageWordCommit=0;
    long long m_pageWordDeadline=0;
    bool m_fccRestorePending=false;
    Container* m_fccBox=0;
    WebPage* m_fccPage=0;
    WebView* m_fccView=0;
    WebPageEventHandler* m_fccEvents=0;
    unsigned m_fccTapSerial=0,m_fccPending=0,m_fccSerial=0,m_fccRequested=0;
    int m_fccX=0,m_fccY=0,m_fccStart=0,m_fccEnd=0,m_fccSequence=100,m_fccStage=0;
    long long m_fccPrimeHoldMs=0;
    qreal m_fccInitialScrollTop=0;
    qreal m_fccScrollLeft=0,m_fccSampleScrollLeft=0;
    int m_fccInitQuery=0,m_fccRangeQuery=0,m_fccRestoreQuery=0;
    long long m_fccNextAt=0,m_fccRequestAt=0,m_fccFocusDeadline=0,m_fccInitDeadline=0;
    bool m_fccResumeIme=false;
    unsigned m_fccResumeImeCommit=0;
    unsigned m_thumbnailCommit=0,m_thumbnailRequest=0;
    QUrl m_thumbnailUrl;
    QUrl m_thumbnailEncodingUrl;
    QFuture<QByteArray> m_thumbnailEncoding;
    unsigned m_pinchCommit=0,m_pinchFrames=0,m_pinchSamples=0;
    QAtomicInt m_touchReplyWakePosted;
    QEvent::Type m_touchReplyWakeType=static_cast<QEvent::Type>(QEvent::registerEventType());
    int m_labPinchStep=-1;
    int m_targetFixtureIndex=-1;
    bool m_closeLab=false;
    bool m_scrollLabInlineIPC=false;
    bool m_scrollLabDownFirst=false,m_followFullDragBatch=false;
    unsigned m_fullDragBatches=0;
    bool m_frameWakeEnabled=false,m_frameWakeRegistered=false;
    bool m_touchReplyWakeEnabled=qgetenv("BB10_RESEARCH_TOUCH_REPLY_WAKE")=="1",m_touchReplyWakeRegistered=false;
    QTimer* m_scrollLabTimer=0;
    long long m_scrollLabStart=-1;
    unsigned m_scrollLabCommit=0;
    bool m_enginePumpQueued=false;
    bool m_inEnginePump=false;
    bool m_nativeTouchEnabled=false,m_nativeMultiTouch=false,m_nativePinchBlocked=false,m_deliveringNativeTouch=false;
    QHash<unsigned,QPointF> m_nativeContacts;
    unsigned m_nativePrimary=0;
    double m_nativePinchStart=-1;
    QPointF m_nativePinchCenter;
    long long m_nativeTouchTime=-1,m_nativeTouchSince=0;
    QHash<int,QSocketNotifier*> m_engineReaders;
    QTime m_contactClock;
    QScopedPointer<ScreenTouchTrace> m_screenTouchTrace;
    long long m_contactClockAnchor=0;
    long long m_contactLastSample=0;
    const QPoint m_webTouchBias=readWebTouchBias();
    QPointF m_contactBias;
    unsigned m_touchSlop=16;
    unsigned m_pinchSnapshotSerial=0,m_nextPinchSnapshot=0;
    double m_pinchDistance=0,m_pinchScale=1,m_pinchTarget=1;
    QPoint m_pinchAnchor;
    QRect m_pinchBackingRect;
    long long m_contactLastActivity=0;
    long long m_pinchReleased=0;
    bool m_pinchActive=false,m_pinchPreview=false,m_pinchPreviewAttempted=false;
    bool m_pinchBackingRequested=false;
    int m_pageZoomPercent=100;
    long long m_fccExchangeDeadline=0;
    unsigned m_fccCommit=0,m_fccExchange=0,m_fccExchangeSequence=0;
    int m_fccSampleStart=0,m_fccSampleEnd=0,m_fccExchangeMode=0;
    bool m_fccExchangeScroll=false;
    bool m_fccComposing=false;
    QByteArray m_fccValue,m_fccSampleValue;
    QString m_fccInitScript;
    QRectF m_fccBounds,m_fccField;
};

extern "C" __attribute__((visibility("default"))) int bb10_modern_research_gui_run(int argc,char** argv,const char* library)
{
    Application application(argc,argv);
    /* Set before anything can spawn a web process: BB10_RESEARCH_SELFTEST wins,
     * otherwise the sandbox file, exactly like the mode switch below. */
    {
        QByteArray mode=qgetenv("BB10_RESEARCH_SELFTEST");
        if(mode.isEmpty()){
            QFile file(QString::fromLocal8Bit(qgetenv("HOME"))+QLatin1String("/bb10-browser/selftest.txt"));
            if(file.open(QIODevice::ReadOnly))mode=file.readLine().trimmed();
        }
        if(mode=="selection")setenv("BB10_RESEARCH_SELECTION_TRACE","1",1);
    }
    /* UI language: zh_CN translation or English source strings. The
     * bootstrap passes the packaged directory; fall back to the standard
     * relative asset path of a BB10 app. */
    QByteArray translationDir=qgetenv("BB10_BROWSER_TRANSLATIONS");
    BB10BrowserTranslations* translations=new BB10BrowserTranslations(translationDir.isEmpty()?QString::fromLatin1("app/native/assets/translations"):QString::fromLocal8Bit(translationDir),&application);
    Engine engine;if(!engine.open(library)){puts("FAIL research engine symbols");return 2;}
    if(argc>1 && !strcmp(argv[1],"--self-test-underline-api"))return testUnderlineAPI(engine.library);
    if(argc>1 && !strcmp(argv[1],"--self-test-tls-distrust")){
        int (*test)(void)=reinterpret_cast<int(*)(void)>(dlsym(engine.library,"bb10_research_browser_probe_tls_distrust_fixture"));
        if(!test || !test()){puts("FAIL sandbox distrust-after certificate fixture");return 34;}
        puts("PASS sandbox synthetic distrust-after and wrong-host validation; no network or release store");return 0;
    }
    if(argc>1 && !strcmp(argv[1],"--self-test-tls-multistore")){
        int (*test)(void)=reinterpret_cast<int(*)(void)>(dlsym(engine.library,"bb10_research_browser_probe_tls_multistore_fixture"));
        if(!test || !test()){puts("FAIL sandbox synthetic multistore enumeration");return 35;}
        puts("PASS sandbox synthetic multistore count and selected CA; no cutoff or network tested");return 0;
    }
    ForeignWindowControl* view=ForeignWindowControl::create().windowId("bb10-modern-research-view");
    view->setFocusPolicy(FocusPolicy::KeyAndTouch);
    view->setHorizontalAlignment(HorizontalAlignment::Fill);view->setVerticalAlignment(VerticalAlignment::Fill);
    view->setLayoutProperties(StackLayoutProperties::create().spaceQuota(1));
    TextField* address=TextField::create().hintText(QCoreApplication::translate("ResearchHost","Enter address"));address->setInputMode(TextFieldInputMode::Url);
    address->setMinWidth(0);
    /* Hardware Enter must stay with the focused web view; address focus is
     * requested by tapping the address field. */
    address->setFocusPolicy(FocusPolicy::Touch);
    address->setLayoutProperties(StackLayoutProperties::create().spaceQuota(1));
    Button* go=Button::create().text(QCoreApplication::translate("ResearchHost","Go"));
    Button* back=Button::create().text(QCoreApplication::translate("ResearchHost","Back"));
    go->setMinWidth(0);go->setPreferredWidth(110);
    back->setMinWidth(0);back->setPreferredWidth(110);
    Button* forward=Button::create().text(QCoreApplication::translate("ResearchHost","Forward"));
    Button* reload=Button::create().text(QCoreApplication::translate("ResearchHost","Reload"));
    Button* mode=Button::create().text(QCoreApplication::translate("ResearchHost","Desktop Version"));
    if(!engine.set_desktop || !engine.has_reloadable_uri)mode->setEnabled(false);
    Container* toolbar=Container::create().layout(StackLayout::create().orientation(LayoutOrientation::LeftToRight));toolbar->add(back);toolbar->add(address);toolbar->add(go);
    Container* actions=Container::create().layout(StackLayout::create().orientation(LayoutOrientation::LeftToRight));actions->add(forward);actions->add(reload);actions->add(mode);
    bool cursorFixture=qgetenv("BB10_RESEARCH_CURSOR_FIXTURE")=="1";
    bool keySelfTest=qgetenv("BB10_RESEARCH_KEY_SELFTEST")=="1" && !cursorFixture;
    bool useBrowserShell=!keySelfTest && argc==1 && qgetenv("BB10_RESEARCH_BROWSER_SHELL")=="1";
    if(useBrowserShell && (!engine.loading || !engine.failed || !engine.uri)){puts("FAIL research shell engine status symbols");return 4;}
    BB10BrowserShell* shell=useBrowserShell?new BB10BrowserShell(view,&application):0;
    if(shell && !shell->isValid()){puts("FAIL experimental browser shell construction");return 5;}
    if(shell && !QObject::connect(translations,SIGNAL(languageChanged()),shell,SLOT(retranslate()))){puts("FAIL language change connection");return 5;}
    TextField* nativeTest=0;Label* keyStatus=0;Button* clearTest=0;Button* recordTest=0;
    Container* root=Container::create();if(!shell)root->add(view);
    if(keySelfTest){
        nativeTest=TextField::create().hintText(QString::fromUtf8("系统原生输入框"));nativeTest->setFocusPolicy(FocusPolicy::Touch);
        keyStatus=Label::create().text(QString::fromUtf8("按键：等待输入"));keyStatus->setMultiline(true);
        clearTest=Button::create().text(QString::fromUtf8("清空测试"));
        recordTest=Button::create().text(QString::fromUtf8("开始录制"));
        Container* testActions=Container::create().layout(StackLayout::create().orientation(LayoutOrientation::LeftToRight));testActions->add(recordTest);testActions->add(clearTest);
        root->add(nativeTest);root->add(keyStatus);root->add(testActions);
    }else{root->add(toolbar);root->add(actions);}
    if(shell){delete root;root=0;address=shell->addressField();mode=0;}
    bool httpsTest=argc>1 && !strcmp(argv[1],"--self-test-https");
    bool tapTest=argc>1 && !strcmp(argv[1],"--self-test-tap");
    bool focusProbe=argc>1 && !strcmp(argv[1],"--manual-focus-test");
    bool asyncTest=argc>1 && !strcmp(argv[1],"--self-test-async-ime");
    bool modeTest=argc>1 && !strcmp(argv[1],"--self-test-display-mode");
    int perfTest=argc>1 && !strcmp(argv[1],"--self-test-pump-comparison")?2:(argc>1 && !strcmp(argv[1],"--self-test-scroll-perf")?1:0);
    bool idleTest=argc>1 && !strcmp(argv[1],"--self-test-idle-perf");
    bool selftest=httpsTest || tapTest || asyncTest || modeTest || perfTest || idleTest || (argc>1 && !strcmp(argv[1],"--self-test"));
    if(asyncTest && (!engine.ime_update || !engine.ime_commit || !engine.async_ime_open || !engine.async_ime_close || !engine.ime_route_register || !engine.ime_route_post || !engine.ime_route_retire)){puts("FAIL async IME symbols");return 4;}
    if(cursorFixture && !engine.imf_cursor_fixture){puts("FAIL cursor fixture symbol");return 4;}
    if(qgetenv("BB10_RESEARCH_IME_STYLE_FIXTURE")=="1" && !engine.ime_style_fixture){puts("FAIL style fixture symbol");return 4;}
    if(modeTest && (!engine.set_desktop || !engine.has_reloadable_uri)){puts("FAIL display mode symbols");return 4;}
    ResearchHost* host=new ResearchHost(&engine,view,address,mode,selftest,httpsTest,tapTest,focusProbe,asyncTest,modeTest,perfTest,idleTest,&application);
    if(shell){host->configureBrowserShell(shell);host->configureDownloads(shell);}
    if(keySelfTest)host->configureKeySelfTest(nativeTest,keyStatus,recordTest);
    KeyListener* keys=new KeyListener();view->addKeyListener(keys);
    LayoutUpdateHandler* layout=new LayoutUpdateHandler(view);
    /* Name every failed connection: a silent false here used to abort the whole
     * app at startup with no clue which signature stopped matching. */
    bool ok=true;
    struct Linker {
        bool* ok;
        Linker(bool* flag):ok(flag) {}
        void operator()(bool result,const char* what) { if(!result){printf("FAIL connect %s\n",what);*ok=false;} }
    } link(&ok);
    link(QObject::connect(layout,SIGNAL(layoutFrameChanged(QRectF)),host,SLOT(layoutChanged(QRectF))),"layoutFrameChanged");
    link(QObject::connect(view,SIGNAL(windowAttached(screen_window_t,QString,QString)),host,SLOT(attached(screen_window_t,QString,QString))),"windowAttached");
    link(QObject::connect(view,SIGNAL(boundToWindowChanged(bool)),host,SLOT(sessionWindowBound())),"window binding");
    link(QObject::connect(view,SIGNAL(touch(bb::cascades::TouchEvent*)),host,SLOT(touched(bb::cascades::TouchEvent*))),"view touch");
    if(engine.magnification && engine.magnify_at){
        PinchHandler* pinch=PinchHandler::create();
        view->addGestureHandler(pinch);
        link(QObject::connect(pinch,SIGNAL(pinchStarted(bb::cascades::PinchEvent*)),host,SLOT(pinchStarted(bb::cascades::PinchEvent*))),"view pinch start");
        link(QObject::connect(pinch,SIGNAL(pinchUpdated(bb::cascades::PinchEvent*)),host,SLOT(pinchUpdated(bb::cascades::PinchEvent*))),"view pinch update");
        link(QObject::connect(pinch,SIGNAL(pinchEnded(bb::cascades::PinchEvent*)),host,SLOT(pinchEnded(bb::cascades::PinchEvent*))),"view pinch end");
        link(QObject::connect(pinch,SIGNAL(pinchCancelled()),host,SLOT(cascadesPinchCancelled())),"view pinch cancel");
    }
    if(keySelfTest)link(QObject::connect(keys,SIGNAL(keyEvent(bb::cascades::KeyEvent*)),host,SLOT(observeSelfTestKey(bb::cascades::KeyEvent*))),"selftest keys");
    link(QObject::connect(keys,SIGNAL(keyEvent(bb::cascades::KeyEvent*)),host,SLOT(keyed(bb::cascades::KeyEvent*))),"view keys");
    if(keySelfTest){
        KeyListener* nativeKeys=new KeyListener();nativeTest->addKeyListener(nativeKeys);
        link(QObject::connect(nativeKeys,SIGNAL(keyEvent(bb::cascades::KeyEvent*)),host,SLOT(observeSelfTestKey(bb::cascades::KeyEvent*))),"native test keys");
        link(QObject::connect(clearTest,SIGNAL(clicked()),host,SLOT(clearKeySelfTest())),"clear test");
        link(QObject::connect(recordTest,SIGNAL(clicked()),host,SLOT(toggleKeyRecording())),"record test");
    }
    if(shell){
        link(QObject::connect(shell,SIGNAL(navigateRequested(QString)),host,SLOT(navigateText(QString))),"shell navigate");
        link(QObject::connect(shell,SIGNAL(homeRequested()),host,SLOT(shellHome())),"shell home");
        link(QObject::connect(shell,SIGNAL(backRequested()),host,SLOT(back())),"shell back");
        link(QObject::connect(shell,SIGNAL(forwardRequested()),host,SLOT(forward())),"shell forward");
        link(QObject::connect(shell,SIGNAL(reloadRequested()),host,SLOT(reload())),"shell reload");
        link(QObject::connect(shell,SIGNAL(stopRequested()),host,SLOT(shellStop())),"shell stop");
        link(QObject::connect(shell,SIGNAL(pageZoomRequested(int)),host,SLOT(changePageZoom(int))),"shell page zoom");
        shell->setPageZoomAvailable(engine.set_layout_zoom!=0);
        link(QObject::connect(shell,SIGNAL(newTabRequested()),host,SLOT(shellNewTab())),"shell new tab");
        link(QObject::connect(shell,SIGNAL(privateBrowseRequested()),host,SLOT(toggleIncognito())),"shell incognito");
        link(QObject::connect(shell,SIGNAL(tabSelected(int)),host,SLOT(shellTabSelected(int))),"shell tab selected");
        link(QObject::connect(shell,SIGNAL(tabCloseRequested(int)),host,SLOT(shellTabClose(int))),"shell tab close");
        /* Bookmarks and history in the app's private data directory. */
        QByteArray home=qgetenv("HOME");
        BB10LibraryController* library=home.isEmpty()?0:new BB10LibraryController(QString::fromLocal8Bit(home)+QLatin1String("/bb10-browser/library.sqlite"),host);
        if(library && library->isValid()){
            shell->setLibraryPanel(library->root());host->setLibrary(library);
            link(QObject::connect(shell,SIGNAL(bookmarksRequested()),library,SLOT(showBookmarks())),"shell bookmarks");
            link(QObject::connect(shell,SIGNAL(historyRequested()),library,SLOT(showHistory())),"shell history");
            link(QObject::connect(shell,SIGNAL(addBookmarkRequested()),host,SLOT(shellAddBookmark())),"shell add bookmark");
            link(QObject::connect(shell,SIGNAL(selectItemsRequested()),library,SLOT(startSelection())),"library select");
            link(QObject::connect(shell,SIGNAL(removeHomeRecordsRequested(QVariantList)),library,SLOT(removeHomeRecords(QVariantList))),"home remove");
            link(QObject::connect(shell,SIGNAL(homeThumbnailChanged(QUrl,QByteArray)),library,SIGNAL(saveThumbnail(QUrl,QByteArray))),"home thumbnail cache");
            link(QObject::connect(library,SIGNAL(recentChanged(QVariantList)),host,SLOT(recentVisitsChanged(QVariantList))),"home history");
            link(QObject::connect(library,SIGNAL(visibleChanged(bool)),shell,SLOT(setLibraryVisible(bool))),"library overlay");
            link(QObject::connect(shell,SIGNAL(homeRequested()),library,SLOT(hide())),"library home");
            link(QObject::connect(shell,SIGNAL(newTabRequested()),library,SLOT(hide())),"library new tab");
            link(QObject::connect(shell,SIGNAL(tabSelected(int)),library,SLOT(hide())),"library tab");
            link(QObject::connect(shell,SIGNAL(tabCloseRequested(int)),library,SLOT(hide())),"library tab close");
            link(QObject::connect(shell,SIGNAL(privateBrowseRequested()),library,SLOT(hide())),"library private");
            link(QObject::connect(shell,SIGNAL(downloadsRequested()),library,SLOT(hide())),"library downloads");
            link(QObject::connect(library,SIGNAL(openRequested(QString)),host,SLOT(libraryOpen(QString))),"library open");
            link(QObject::connect(library,SIGNAL(readyChanged(bool)),host,SLOT(libraryReady(bool))),"library ready");
        }else puts("LIBRARY unavailable; bookmarks and history stay disabled");
        link(QObject::connect(shell,SIGNAL(desktopModeRequested(bool)),host,SLOT(shellDesktop(bool))),"shell desktop mode");
        link(QObject::connect(shell,SIGNAL(webVisibilityRequested(bool)),host,SLOT(shellVisibility(bool))),"shell web visibility");
        link(QObject::connect(shell,SIGNAL(restoreWebFocusRequested()),host,SLOT(shellRestoreWebFocus())),"shell restore focus");
        link(QObject::connect(view,SIGNAL(focusedChanged(bool)),host,SLOT(shellFocusChanged(bool))),"view focus");
        link(QObject::connect(address,SIGNAL(focusedChanged(bool)),host,SLOT(addressFocusChanged(bool))),"address focus");
        link(QObject::connect(shell,SIGNAL(menuChanged(bool)),host,SLOT(menuChanged(bool))),"shell menu");
        link(QObject::connect(&application,SIGNAL(thumbnail()),host,SLOT(suspendWebFocus())),"app thumbnail");
        link(QObject::connect(&application,SIGNAL(invisible()),host,SLOT(suspendWebFocus())),"app invisible");
        link(QObject::connect(&application,SIGNAL(asleep()),host,SLOT(suspendWebFocus())),"app asleep");
        link(QObject::connect(&application,SIGNAL(fullscreen()),host,SLOT(resumeWebFocus())),"app fullscreen");
        link(QObject::connect(&application,SIGNAL(awake()),host,SLOT(resumeWebFocus())),"app awake");
        /* Default search engine by UI language until there is a setting:
         * Baidu for Chinese, Bing (the BB10 stock default) otherwise. */
        host->setSearchTemplate(translations->language()==QLatin1String("zh_CN")?QByteArray("https://www.baidu.com/s?wd=%s"):QByteArray("https://www.bing.com/search?q=%s"));
        host->configurePageWordNative();
        host->applyInitialShellState();
    }else{
        link(QObject::connect(go,SIGNAL(clicked()),host,SLOT(navigate())),"go");
        link(QObject::connect(back,SIGNAL(clicked()),host,SLOT(back())),"back");
        link(QObject::connect(forward,SIGNAL(clicked()),host,SLOT(forward())),"forward");
        link(QObject::connect(reload,SIGNAL(clicked()),host,SLOT(reload())),"reload");
        link(QObject::connect(mode,SIGNAL(clicked()),host,SLOT(toggleDesktop())),"mode");
        link(QObject::connect(address->input(),SIGNAL(submitted(bb::cascades::AbstractTextControl*)),host,SLOT(navigate())),"address submit");
    }
    Page* page=shell?shell->page():Page::create().content(root);
    if(shell){
        KeyListener* shellPageKeys=new KeyListener();page->addKeyListener(shellPageKeys);
        link(QObject::connect(shellPageKeys,SIGNAL(keyEvent(bb::cascades::KeyEvent*)),host,SLOT(keyedOnPage(bb::cascades::KeyEvent*))),"page keys");
    }
    if(focusProbe){
        KeyListener* pageKeys=new KeyListener();page->addKeyListener(pageKeys);
        link(QObject::connect(pageKeys,SIGNAL(keyEvent(bb::cascades::KeyEvent*)),host,SLOT(tracePageKey(bb::cascades::KeyEvent*))),"probe page keys");
        link(QObject::connect(view,SIGNAL(focusedChanged(bool)),host,SLOT(traceViewFocus(bool))),"probe view focus");
        link(QObject::connect(address,SIGNAL(focusedChanged(bool)),host,SLOT(traceAddressFocus(bool))),"probe address focus");
        link(QObject::connect(address->input(),SIGNAL(submitted(bb::cascades::AbstractTextControl*)),host,SLOT(traceAddressSubmit())),"probe address submit");
    }
    if(!ok){puts("FAIL research host signal binding");return 3;}
    // Cascades enables the top-edge menu gesture even when no Menu is installed.
    if(shell)application.setMenuEnabled(false);
    application.setScene(page);
    if(shell)printf("RESEARCH browser shell scene installed; interaction unverified menu_enabled=%d\n",application.isMenuEnabled());
    if((keySelfTest || cursorFixture || qgetenv("BB10_RESEARCH_FCC_LAYER")=="1" || qgetenv("BB10_RESEARCH_KEEP_AWAKE")=="1") && application.mainWindow()){
        application.mainWindow()->setScreenIdleMode(bb::cascades::ScreenIdleMode::KeepAwake);
        printf("RESEARCH screen_idle_keep_awake=%d\n",application.mainWindow()->screenIdleMode()==bb::cascades::ScreenIdleMode::KeepAwake);
    }
    if(keySelfTest)QTimer::singleShot(2500,host,SLOT(focusNativeSelfTest()));
    if(focusProbe && !keySelfTest)QTimer::singleShot(150000,QCoreApplication::instance(),SLOT(quit()));
    int result=Application::exec();delete host;return result;
}
#include "modern-cascades-host.moc"
