// Cascades browser host for the BB10 WPE port.
#include <bb/cascades/Application>
#include <clipboard/clipboard.h>
#include <stdlib.h>
#include <bb/MemoryInfo>
#include <bb/device/HardwareInfo>
#include <bb/LowMemoryWarningLevel>
#include <bb/cascades/Page>
#include <bb/cascades/Container>
#include <bb/cascades/ForeignWindowControl>
#include <bb/cascades/ActionItem>
#include <bb/cascades/ActionSet>
#include <bb/cascades/ContextMenuHandler>
#include <bb/cascades/ContextMenuShowingEvent>
#include "browser-shell/browser-shell-icons.h"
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
#include <bb/cascades/FocusRetentionPolicy>
#include <bb/cascades/Navigation>
#include <bb/cascades/NavigationFocusPolicy>
#include <bb/cascades/TrackpadHandler>
#include <bb/cascades/TrackpadEvent>
#include "bb10-trackpad.h"
#include "bb10-ime-chord.h"
#include "bb10-layout-zoom.h"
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
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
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

static bool applicationIsForeground(){
    bool fullscreen=false,awake=false;QObject* app=QCoreApplication::instance();
    return app && QMetaObject::invokeMethod(app,"isFullscreen",Qt::DirectConnection,Q_RETURN_ARG(bool,fullscreen))
        && QMetaObject::invokeMethod(app,"isAwake",Qt::DirectConnection,Q_RETURN_ARG(bool,awake)) && fullscreen && awake;
}

static const int defaultPageZoomPercent=BB10_DEFAULT_PAGE_ZOOM_PERCENT;
static const char pagePreferencesFile[]="data/bb10-browser/preferences.ini";
static const char pageZoomKey[]="browser/pageZoomPercent";

static int savedPageZoomPercent()
{
    QSettings settings(QLatin1String(pagePreferencesFile),QSettings::IniFormat);
    bool ok=false;
    const int percent=settings.value(QLatin1String(pageZoomKey)).toInt(&ok);
    return ok && percent>=50 && percent<=200 && percent%10==0 ? percent : defaultPageZoomPercent;
}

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
    int (*pollFds)(void*,int*,int)=0;
    int (*qnx_key)(void*,int,unsigned,unsigned,unsigned);

    int (*pointer)(void*,int,double,double,double,double,int)=0;
    int (*pointer_link)(void*)=0;
    int (*padEditor)(void*,int,int)=0;
    void (*screenPad)(void*,void(*)(void*,unsigned,int,int,long long))=0;
    void (*screenTouch)(void*,void(*)(void*,unsigned,unsigned,int,int,long long),void*)=0;


    int (*physical_key)(void*,int,unsigned,unsigned,unsigned,unsigned);

    int (*iterate)(void*);
    int (*finished)(void*);
    int (*failed)(void*);
    int (*loading)(void*);
    const char* (*uri)(void*);
    unsigned (*frames)(void*);

    void (*setFrameWake)(void (*)(void*),void*)=0;
    void (*setOrderedInlineIPC)(int)=0;
    int (*dispatchReady)()=0;
    int (*viewportTouchAllowed)(void*)=0;
    const char* (*title)(void*);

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
    Engine():library(0),create(0),load(0),load_html(0),back(0),forward(0),can_back(0),can_forward(0),reload(0),set_desktop(0),has_reloadable_uri(0),resize(0),visible(0),focus(0),touch(0),qnx_key(0),physical_key(0),iterate(0),finished(0),failed(0),loading(0),uri(0),frames(0),title(0),destroy(0),dialog_peek(0),dialog_respond(0),option_peek(0),option_item(0),option_respond(0),selection_geometry(0),edit(0),progress(0),stop(0),commit_serial(0),set_error_pages(0),failure_peek(0),show_error_page(0),session_save(0),session_free(0),session_restore(0),session_reset(0),new_window_peek(0),keyboard_route(0),blocked_serial(0),blocked_uri(0),unwrap_serial(0),unwrap_uri(0) {}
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
        if(!memoryWarning)return false;
        pollFds=reinterpret_cast<int(*)(void*,int*,int)>(dlsym(library,"bb10_research_browser_probe_poll_fds"));
        drag_threshold=reinterpret_cast<unsigned(*)(void*)>(dlsym(library,"bb10_research_browser_probe_drag_threshold"));
        qnx_key=reinterpret_cast<int(*)(void*,int,unsigned,unsigned,unsigned)>(dlsym(library,"bb10_research_browser_probe_qnx_key"));

        padEditor=reinterpret_cast<decltype(padEditor)>(dlsym(library,"bb10_research_browser_probe_pad_editor"));
        screenPad=reinterpret_cast<decltype(screenPad)>(dlsym(library,"bb10_research_browser_probe_screen_pad"));
        pointer_link=reinterpret_cast<decltype(pointer_link)>(dlsym(library,"bb10_research_browser_probe_pointer_link"));
        pointer=reinterpret_cast<decltype(pointer)>(dlsym(library,"bb10_research_browser_probe_pointer"));
        screenTouch=reinterpret_cast<decltype(screenTouch)>(dlsym(library,"bb10_research_browser_probe_screen_touch"));


        physical_key=reinterpret_cast<int(*)(void*,int,unsigned,unsigned,unsigned,unsigned)>(dlsym(library,"bb10_research_browser_probe_physical_key_fixture"));

        iterate=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_iterate"));
        finished=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_finished"));
        failed=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_failed"));
        loading=reinterpret_cast<int(*)(void*)>(dlsym(library,"bb10_research_browser_probe_loading"));

        setFrameWake=reinterpret_cast<void(*)(void (*)(void*),void*)>(dlsym(library,"bb10_research_set_frame_wake"));
        setOrderedInlineIPC=reinterpret_cast<void(*)(int)>(dlsym(library,"bb10_research_set_ordered_inline_ipc"));
        dispatchReady=reinterpret_cast<int(*)()>(dlsym(library,"bb10_research_dispatch_ready"));

        uri=reinterpret_cast<const char*(*)(void*)>(dlsym(library,"bb10_research_browser_probe_uri"));
        frames=reinterpret_cast<unsigned(*)(void*)>(dlsym(library,"bb10_research_browser_probe_frames"));
        title=reinterpret_cast<const char*(*)(void*)>(dlsym(library,"bb10_research_browser_probe_title"));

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
        return create && load && load_html && back && forward && reload && resize && visible && touch && qnx_key && iterate && finished && frames && title && destroy;
    }
};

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

class ResearchHost : public QObject {
    Q_OBJECT
public:
    ResearchHost(Engine* engine,ForeignWindowControl* control,TextField* address,QObject* parent)
        :QObject(parent),m_engine(engine),m_control(control),m_address(address),m_mode(0),m_shell(0),m_browser(0),m_desktop(false),m_attached(false),m_failed(false),m_contact(false),m_sequence(0),m_owner(OwnerBackground),m_contactStart(0),m_touchLastX(0),m_touchLastY(0) {
        m_hasTrackpad=bb::device::HardwareInfo().isTrackpadDevice();
        m_memoryInfo=new bb::MemoryInfo(this);
        connect(m_memoryInfo,SIGNAL(lowMemory(bb::LowMemoryWarningLevel::Type)),
                this,SLOT(systemMemoryWarning(bb::LowMemoryWarningLevel::Type)));

        m_dialogs=new BB10ScriptDialogPresenter(this);
        if(!connect(m_dialogs,SIGNAL(answered(unsigned,bool,QString,bool)),this,SLOT(scriptDialogAnswered(unsigned,bool,QString,bool))) || !connect(m_dialogs,SIGNAL(activeChanged(bool)),this,SLOT(scriptDialogActive(bool))))
            puts("FAIL script dialog signal connections");
        m_options=new BB10OptionMenuPresenter(this);
        if(!connect(m_options,SIGNAL(chosen(unsigned,int)),this,SLOT(optionMenuChosen(unsigned,int))) || !connect(m_options,SIGNAL(activeChanged(bool)),this,SLOT(optionMenuActive(bool))))
            puts("FAIL option menu signal connections");
        m_timer=new QTimer(this);connect(m_timer,SIGNAL(timeout()),this,SLOT(pump()));m_timer->start(10);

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

        if(m_engine->setFrameWake && m_engine->dispatchReady && m_engine->setOrderedInlineIPC
            && qputenv("BB10_SCROLL_PACING","1")){
            m_frameWakeEnabled=true;
            m_engine->setOrderedInlineIPC(1);
        }
        m_shell=shell;

    }
    // Some BB10 releases expose no matching theme bitmap. Keep selection
    // handles usable there without bundling files extracted from the device.
    Image pageGripImage()
    {
        Image stock=stockPageGrip();
        if(!stock.isNull())return stock;
        QImage knob(42,44,QImage::Format_ARGB32_Premultiplied);
        knob.fill(0);
        QPainter painter(&knob);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(Qt::white,2));
        painter.setBrush(QColor(0,146,204));
        painter.drawEllipse(QRectF(2,3,38,38));
        painter.end();
        QByteArray png;
        QBuffer out(&png);
        if(!out.open(QIODevice::WriteOnly) || !knob.save(&out,"PNG"))return Image();
        return Image(png);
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

    void installTrackpad()
    {
        if(!m_shell || !m_engine->pointer)return;
        // Cascades can open its own empty context menu on a long press.
        // Only our explicit short-click menu has a populated action set.
        m_padMenuHandler=ContextMenuHandler::create();
        m_control->setContextMenuHandler(m_padMenuHandler);
        connect(m_padMenuHandler,SIGNAL(populating(bb::cascades::ContextMenuShowingEvent*)),
                this,SLOT(padMenuPopulating(bb::cascades::ContextMenuShowingEvent*)),Qt::DirectConnection);
        connect(m_padMenuHandler,SIGNAL(depopulated()),this,SLOT(padMenuHidden()));
        TrackpadHandler* pad=TrackpadHandler::create();
        pad->setConsumeTrackpadEvents(ConsumeTrackpadEvent::Any);
        if(!connect(pad,SIGNAL(trackpad(bb::cascades::TrackpadEvent*)),
                    this,SLOT(trackpadInput(bb::cascades::TrackpadEvent*)))){
            delete pad;
            return;
        }
        m_control->addEventHandler(pad);
        // Navigation can restart on an ancestor after switching from touch.
        // It may supply motion, but switch presses stay with the target.
        TrackpadHandler* wake=TrackpadHandler::create();
        wake->setConsumeTrackpadEvents(ConsumeTrackpadEvent::None);
        connect(wake,SIGNAL(trackpad(bb::cascades::TrackpadEvent*)),
                this,SLOT(trackpadWake(bb::cascades::TrackpadEvent*)));
        m_shell->page()->content()->addEventHandler(wake);
        connect(m_control->navigation(),SIGNAL(wantsHighlightChanged(bool)),
                this,SLOT(pointerNavigationChanged(bool)));
    }
    static QByteArray cursorImage(int shape)
    {
        QImage image(32,34,QImage::Format_ARGB32_Premultiplied);
        image.fill(0);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor(35,35,35),1.25,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        painter.setBrush(Qt::white);
        if(shape==2){
            for(int pass=0;pass<2;++pass){
                painter.setPen(QPen(pass?Qt::black:Qt::white,pass?1.6:3.8,Qt::SolidLine,Qt::RoundCap));
                painter.drawLine(16,5,16,29);
                painter.drawLine(10,4,22,4);
                painter.drawLine(10,30,22,30);
            }
        }else if(shape==1){
            QPainterPath path;
            path.moveTo(11,18);
            path.lineTo(11,4);
            path.cubicTo(11,0.5,16,0.5,16,4);
            path.lineTo(16,12);
            path.cubicTo(17,9,21,10,21,13);
            path.cubicTo(22,11,26,12,26,15);
            path.cubicTo(28,13,30,15,30,18);
            path.cubicTo(30,23,28,27,27,31);
            path.lineTo(13,31);
            path.cubicTo(12,27,6,21,4,18);
            path.cubicTo(2,14,6,13,11,18);
            path.closeSubpath();
            painter.drawPath(path);
            painter.drawLine(16,12,16,17);
            painter.drawLine(21,13,21,18);
            painter.drawLine(26,15,26,19);
        }else{
            const QPoint tip(2,2),left(9,31),notch(15,21),right(30,18);
            const QPoint outline[]={tip,left,notch,right};
            const QPoint shade[]={tip,left,notch};
            painter.setPen(Qt::NoPen);
            painter.drawPolygon(outline,4);
            painter.setBrush(QColor(226,228,230));
            painter.drawPolygon(shade,3);
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(QColor(35,35,35),1.1,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            painter.drawPolygon(outline,4);
        }
        painter.end();
        QByteArray png;
        QBuffer out(&png);
        if(!out.open(QIODevice::WriteOnly)||!image.save(&out,"PNG"))return QByteArray();
        return png;
    }
    int pointerShape() const
    {
        return m_browser && m_engine->pointer_link ? m_engine->pointer_link(m_browser) : 0;
    }
    void showPointer()
    {
        const int shape=pointerShape();
        const bool update=!m_cursor || shape!=m_cursorShape;
        if(!m_cursor){
            m_cursor=ImageView::create();
            m_cursor->setHorizontalAlignment(HorizontalAlignment::Left);
            m_cursor->setVerticalAlignment(VerticalAlignment::Top);
            m_cursor->setTouchPropagationMode(TouchPropagationMode::None);
            m_cursor->setPreferredSize(32,34);
            m_cursor->navigation()->setFocusPolicy(NavigationFocusPolicy::NotFocusable);
            m_shell->pageBody()->add(m_cursor);
        }
        if(update){
            QByteArray& png=m_cursorImages[shape];
            if(png.isEmpty())png=cursorImage(shape);
            m_cursor->setImage(Image(png));
            m_cursorShape=shape;
        }
        // Anchor the fingertip or arrow tip, including on the last pixel.
        const int hotX=shape==2?16:shape==1?13:2;
        const int hotY=shape==2?17:2;
        bool left=m_pad.x>m_frame.width()-(32-hotX);
        bool up=m_pad.y>m_frame.height()-(34-hotY);
        m_cursor->setScaleX(left?-1:1);
        m_cursor->setScaleY(up?-1:1);
        m_cursor->setTranslationX(qRound(m_pad.x)-(left?32-hotX:hotX));
        m_cursor->setTranslationY(qRound(m_pad.y)-(up?34-hotY:hotY));
        m_cursor->setVisible(true);
    }
    void pointerEvent(int action,double dx=0,double dy=0)
    {
        if(!m_browser||!m_engine->pointer)return;
        bool outside=action==BB10PointerLeave || (action==BB10PointerUp && !m_pointerVisible);
        m_engine->pointer(m_browser,action,outside?-1:m_pad.x,outside?-1:m_pad.y,dx,dy,m_pad.pressed);
    }
    void endPointerScroll()
    {
        if(m_pad.scrolling)pointerEvent(BB10PointerWheelEnd);
        m_pad.scrolling=0;
    }
    void hidePointer()
    {
        m_padPagePress=BB10PadPagePress();
        m_padWordHeld=false;
        bb10_pointer_reset_speed(&m_pad,0);
        if(!m_pointerVisible)return;
        m_pointerVisible=false;
        if(m_cursor)m_cursor->setVisible(false);
        endPointerScroll();
        m_pad.toolbarPress=0;
        // Losing focus must not complete a click on the previous link.
        pointerEvent(BB10PointerLeave);
        if(m_pad.pressed){
            m_pad.pressed=0;
            pointerEvent(BB10PointerUp);
        }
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
    ~ResearchHost(){endTouchGesture("destroy");bb10_tab_list_free(m_normalTabs);bb10_tab_list_free(m_tabs);m_tabs=0;if(m_browser){m_engine->visible(m_browser,0);m_engine->destroy(m_browser);}}
    /* ---- input ownership ------------------------------------------------
     * Live UI state, not the ownership enum: a stale owner must never leave
     * the page untappable, which is indistinguishable from "the page ignores
     * taps" and is exactly the failure this layer has to rule out. */
    bool webInteractionAllowed(){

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

        ResearchHost* host=static_cast<ResearchHost*>(data);

        if(!host->webInteractionAllowed())return;
        const long long now=monotonicMilliseconds();
        const long long sample=screenTouchTime(timestamp,now);
        if(sample>=0 && sample<host->m_nativeTouchSince)return;

        host->dispatchScreenTouch(phase,id,QPointF(x,y),sample);
    }
    void dispatchScreenTouch(unsigned phase,unsigned id,const QPointF& position,long long sample)
    {
        const TouchType::Type types[]={TouchType::Down,TouchType::Move,TouchType::Up};
        if(phase>=sizeof(types)/sizeof(types[0]))return;
        QScopedValueRollback<bool> delivery(m_deliveringNativeTouch);
        m_deliveringNativeTouch=true;
        if(phase==0){
            hidePointer();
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
                if(m_nativeContacts.isEmpty()){
                    resetScreenTouch();
                    QTimer::singleShot(0,this,SLOT(restorePointerRoute()));
                }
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
        // Forwarding a type yields the corresponding Cascades session.
        // On Classic the focused control owns both TrackpadHandler and
        // KeyListener. Only touch goes directly to the child Screen window.
        return bb10_web_input_mask(m_hasTrackpad,m_nativeTouchEnabled,
                                   InputType::Keyboard,InputType::Touch);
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
        if(!m_browser){m_owner=next;return;}
        if(previous==next){
            /* Re-assert the routing after a page rebuild, but never re-request
             * focus here: a focus move during a touch is one of the suspected
             * causes of Cascades cancelling taps. */
            if(next==OwnerWeb && m_control->forwardedInputTypes()!=webInputTypes()){applyInputRouting();}
            return;
        }
        if(previous==OwnerWeb){
            resetPadEditor();
            m_padMotion.motionSource=0;
            m_lastScreenPad=0;
            m_screenSwitch=false;
            m_padSource=0;
            hidePointer();
            endTouchGesture("owner-change");
            releaseHeldKeys("owner-change");

        }
        m_owner=next;
        if(next==OwnerWeb)m_nativeTouchSince=monotonicMilliseconds();
        applyInputRouting();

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

        if(m_browser && m_engine->touch)m_engine->touch(m_browser,3,m_sequence,m_touchLastX,m_touchLastY);
    }
    /* Keys still held when the page stops owning input must not come back as
     * stuck modifiers (Alt held while a dialog opened, for example). */
    void releaseHeldKeys(const char* reason){
        // Release a language chord to the IMF session that saw its press,
        // before the native editor, toolbar or another application takes over.
        const BB10IMEChord held=m_imeChord;
        m_imeChord=BB10IMEChord();
        QSet<unsigned> keys;
        keys.swap(m_downKeys);
        if(held.returnHeld){
            keys.remove(KEYCODE_RETURN);
            if(m_engine->physical_key)
                m_engine->physical_key(m_browser,0,KEYCODE_RETURN,KEYCODE_RETURN,KEYMOD_ALT,4u);
        }
        if(held.altCap && m_engine->physical_key &&
           m_engine->physical_key(m_browser,0,held.altCap,held.altCap,0,0))
            keys.remove(held.altCap);
        for(QSet<unsigned>::const_iterator it=keys.constBegin();it!=keys.constEnd();++it)
            if(m_engine->qnx_key)m_engine->qnx_key(m_browser,0,*it,*it,0);
    }
    static void consumeScreenPad(void* data,unsigned buttons,int dx,int dy,long long timestamp)
    {
        ResearchHost* host=static_cast<ResearchHost*>(data);
        if(!host || !host->acceptsPagePointer())return;
        const long long now=monotonicMilliseconds();
        const long long sample=screenTouchTime(timestamp,now);
        if(sample>=0 && sample<host->m_nativeTouchSince)return;
        const bool down=buttons!=0;
        const long long when=sample>=0?sample:now;
        if(bb10_pad_accept_motion(&host->m_padMotion,2,dx,dy,now)){
            if(!host->m_lastScreenPad)host->dispatchPad(TrackpadEventType::Begin,0,0,when);
            host->m_lastScreenPad=now;
            host->dispatchPad(TrackpadEventType::Move,dx,dy,when);
        }
        if(down!=host->m_screenSwitch){
            host->m_screenSwitch=down;
            if((down && !host->m_padSource) || (!down && host->m_padSource==2)){
                host->m_padSource=down?2:0;
                host->dispatchPad(down?TrackpadEventType::Press:TrackpadEventType::Release,0,0,when);
            }
        }
    }
public slots:
    void clearPadGrips()
    {
        if(!m_padGrips)return;
        m_padGrips=false;
        if(m_pageWordNativeSerial)return;
        for(int i=0;i<2;++i){
            m_pageGripMarker[i]->setVisible(false);
            m_pageGripStem[i]->setVisible(false);
        }
    }
    void resetPadEditor()
    {
        m_padField=m_padSelecting=m_editSwitch=m_padHeld=m_padPending=false;
        m_padInspectAt=0;
        m_padDistance=0;
        clearPadGrips();
    }
    void sendPadEdit(int op,int steps=1)
    {
        if(!m_browser || !m_engine->padEditor)return;
        m_padInspectAt=0;
        m_padEditCommit=m_engine->commit_serial(m_browser);
        m_padPending=m_engine->padEditor(m_browser,op,steps)!=0;
        m_padDeadline=monotonicMilliseconds()+900;
    }
    void beginPadSelection()
    {
        if(!m_editSwitch || m_padHeld || !m_padField || !acceptsPagePointer())return;
        m_padHeld=m_padSelecting=true;
        sendPadEdit(PadAnchor);
    }
    void padEditorPump()
    {
        const long long now=monotonicMilliseconds();
        if(m_lastScreenPad && !m_screenSwitch && now-m_lastScreenPad>90){
            m_lastScreenPad=0;
            endPointerScroll();
            bb10_pointer_reset_speed(&m_pad,0);
        }
        if(!m_padField && !m_padPending && !m_padInspectAt)return;
        if(!m_browser || !webInteractionAllowed() || m_engine->commit_serial(m_browser)!=m_padEditCommit){
            resetPadEditor();
            return;
        }
        if(m_padInspectAt && now>=m_padInspectAt){
            m_padInspectAt=0;
            if(!m_fccSerial && !m_contact && !m_pad.pressed)sendPadEdit(PadInspect);
        }
        if(m_padPending){
            const int state=m_engine->padEditor(m_browser,-1,0);
            if(state<0 && now<m_padDeadline)return;
            m_padPending=false;
            if(state<=0){
                const bool resume=m_padField;
                resetPadEditor();
                if(resume && acceptsPagePointer())pointerNavigationChanged(true);
                return;
            }
            m_padField=true;
            m_padSelecting=state==2 || state==3;
            if(!m_padSelecting)clearPadGrips();
            hidePointer();
        }
        if(m_editSwitch && now-m_editPressedAt>=420)beginPadSelection();
        if(!m_padSelecting || m_pageWordNativeSerial || !m_engine->selection_geometry ||
           !m_pageGripMarker[0] || m_padPending)return;
        BB10SelectionGeometry g;
        if(!m_engine->selection_geometry(m_browser,&g) || !g.editable || !g.type)return;
        if(m_padGrips && m_padGeometry==g.identifier)return;
        m_padGeometry=g.identifier;
        if(!m_pageGripAssetChecked){
            m_pageGripAssetChecked=true;
            Image knob=pageGripImage();
            m_pageGripAssetAvailable=!knob.isNull();
            if(m_pageGripAssetAvailable)for(int i=0;i<2;++i)m_pageGripMarker[i]->setImage(knob);
        }
        if(!m_pageGripAssetAvailable)return;
        m_padGrips=true;
        for(int i=0;i<2;++i){
            const int x=i?g.end_x:g.start_x,y=i?g.end_y:g.start_y,h=i?g.end_height:g.start_height;
            const bool visible=(!i || g.type==2) && x>=0 && x<m_frame.width() && h>0 && y+h>0 && y<m_frame.height()-11;
            if(visible){
                const int top=qMax(0,y),bottom=qMin(int(m_frame.height())-11,y+h+36);
                m_pageGripStem[i]->setTranslationX(x-1);
                m_pageGripStem[i]->setTranslationY(top);
                m_pageGripStem[i]->setPreferredSize(2,bottom-top);
                m_pageGripMarker[i]->setTranslationX(x-10);
                m_pageGripMarker[i]->setTranslationY(bottom-11);
            }
            m_pageGripMarker[i]->setVisible(visible);
            m_pageGripStem[i]->setVisible(visible);
        }
    }
    void padMenuPopulating(bb::cascades::ContextMenuShowingEvent* event)
    {
        if(event && !m_padMenu){
            event->abort();
            if(m_editSwitch && m_padField)beginPadSelection();
        }
    }
    void showPadMenu()
    {
        if(m_padMenu || !m_engine->edit || !m_padField)return;
        m_padMenu=ActionSet::create();
        struct Entry { const char* label; int command; ShellIcons::Icon icon; };
        const Entry items[]={
            {"Select",5,ShellIcons::EditSelect},
            {"Copy",1,ShellIcons::EditCopy},
            {"Cut",2,ShellIcons::EditCut},
            {"Paste",3,ShellIcons::EditPaste},
            {"Select All",4,ShellIcons::EditAll}
        };
        for(const Entry& entry:items){
            ActionItem* item=ActionItem::create().title(QCoreApplication::translate("BB10BrowserShell",entry.label));
            item->setProperty("padCommand",entry.command);
            item->setImage(ShellIcons::image(entry.icon));
            if(entry.command==3)item->setEnabled(clipboardHasPlainText());
            connect(item,SIGNAL(triggered()),this,SLOT(padMenuAction()));
            m_padMenu->add(item);
        }
        m_control->addActionSet(m_padMenu);
        m_control->showContextMenu();
    }
    void padMenuAction()
    {
        if(!sender() || !m_browser || !m_engine->edit || !m_padField ||
            m_engine->commit_serial(m_browser)!=m_padEditCommit)return;
        const int action=sender()->property("padCommand").toInt();
        if(action==5){
            m_padSelecting=true;
            m_padDistance=0;
            sendPadEdit(PadAnchor);
            return;
        }
        if(action>=1 && action<=4)m_engine->edit(m_browser,action);
        m_padSelecting=false;
        clearPadGrips();
        sendPadEdit(PadFinish);
    }
    void padMenuHidden()
    {
        if(m_padMenu)QTimer::singleShot(0,this,SLOT(releasePadMenu()));
    }
    void releasePadMenu()
    {
        if(!m_padMenu)return;
        ActionSet* menu=m_padMenu;
        m_padMenu=0;
        m_control->removeActionSet(menu);
        menu->deleteLater();
        restorePointerRoute();
    }
    void editorStroke(TrackpadEventType::Type type,double dx,double dy,long long now)
    {
        if(type==TrackpadEventType::Begin || type==TrackpadEventType::End){
            m_padDistance=0;
        }else if(type==TrackpadEventType::Press){
            m_editPressedAt=now;
            m_editSwitch=true;
            m_padHeld=false;
        }else if(type==TrackpadEventType::Release && m_editSwitch){
            if(now-m_editPressedAt>=420)beginPadSelection();
            m_editSwitch=false;
            if(!m_padHeld)showPadMenu();
        }else if(type==TrackpadEventType::Move){
            if(m_editSwitch && !m_padHeld)return;
            const int direction=qAbs(dx)>=qAbs(dy)?(dx<0?PadLeft:PadRight):(dy<0?PadUp:PadDown);
            if(m_padDirection!=direction){m_padDirection=direction;m_padDistance=0;}
            m_padDistance+=qMax(qAbs(dx),qAbs(dy));
            const int step=direction<=PadRight?12:24;
            if(m_padDistance<step)return;
            const int count=qMin(6,int(m_padDistance/step));
            m_padDistance-=count*step;
            if(direction>PadRight && m_verticalIssued)return;
            m_verticalIssued=direction>PadRight;
            sendPadEdit(direction,count);
        }
        if(type==TrackpadEventType::End || type==TrackpadEventType::Begin)m_verticalIssued=false;
    }
public slots:
    bool acceptsPagePointer()
    {
        return !m_padMenu && m_shell && m_engine->pointer && webInteractionAllowed() && !sessionWindowPending()
            && !m_contact && m_nativeContacts.isEmpty() && !m_pinchActive && !m_fccSerial
            && !m_pageWordNativeSerial && !(m_pageWordViaPad && m_pageWordPending)
            && !m_shell->toolbarFocused();
    }
    void trackpadWake(bb::cascades::TrackpadEvent* event)
    {
        if(!event || !acceptsPagePointer() || (!event->isBegin() && !event->isMove()))return;
        if(!m_control->isFocused() || m_owner!=OwnerWeb)restorePointerRoute();
        // A motion reaching only the parent must not be lost. It may also
        // pass through the child handler, so arbitrate like a second source.
        const long long now=monotonicMilliseconds();
        if(event->isMove() && bb10_pad_accept_motion(&m_padMotion,3,event->deltaX(),event->deltaY(),now))
            dispatchPad(TrackpadEventType::Move,event->deltaX(),event->deltaY(),now);
    }
    void pointerNavigationChanged(bool active)
    {
        // The first stroke after touching the screen may be used entirely
        // to reactivate spatial navigation. Its target still needs a cursor.
        if(!active || m_padField || m_pointerVisible || !acceptsPagePointer())return;
        const int w=int(m_frame.width()),h=int(m_frame.height());
        if(w<2 || h<2)return;
        bb10_pointer_bounds(&m_pad,w,h);
        m_pointerVisible=true;
        pointerEvent(BB10PointerEnter);
        showPointer();
    }
    void restorePointerRoute()
    {
        if(!acceptsPagePointer())return;
        if(!m_control->isFocused())m_control->requestFocus();
        if(m_control->isFocused() && m_owner!=OwnerWeb)setInputOwner(OwnerWeb,"trackpad-resume");
    }
    void trackpadInput(bb::cascades::TrackpadEvent* event)
    {
        if(!event)return;
        const TrackpadEventType::Type type=event->trackpadEventType();
        const long long now=monotonicMilliseconds();
        if(type==TrackpadEventType::Move &&
            !bb10_pad_accept_motion(&m_padMotion,1,event->deltaX(),event->deltaY(),now))return;
        if(type==TrackpadEventType::Press){
            if(m_padSource)return;
            m_padSource=1;
        }
        if(type==TrackpadEventType::Release || type==TrackpadEventType::Cancel){
            if(m_padSource==2)return;
            m_padSource=0;
        }
        const QTime stamp=event->timestamp();
        const long long sample=stamp.isValid()?QTime(0,0).msecsTo(stamp):now;
        dispatchPad(type,event->deltaX(),event->deltaY(),sample);
    }
    // Return false only when a normal mouse click or drag should continue.
    bool resolvePadPagePress(double& dx,double& dy,bool release)
    {
        if(!m_padPagePress.serial)return false;
        if(!acceptsPagePointer() || !m_pointerVisible || m_padField ||
           m_engine->commit_serial(m_browser)!=m_padPagePress.commit ||
           m_sequence!=m_padPagePress.serial){
            m_padPagePress=BB10PadPagePress();
            return true;
        }
        const int status=m_padPagePress.prepared ?
            m_engine->page_word_status(m_browser,m_padPagePress.serial) : -1;
        const BB10PagePressAction action=bb10_pad_page_press(&m_padPagePress,
            monotonicMilliseconds(),dx,dy,release,status);
        if(action==PadWait)return true;
        if(action==PadLookup){
            m_engine->prepare_page_word(m_browser,qRound(m_pad.x),qRound(m_pad.y),m_padPagePress.serial);
            return true;
        }
        const BB10PadPagePress press=m_padPagePress;
        m_padPagePress=BB10PadPagePress();
        if(action==PadSelectWord){
            hidePointer();
            m_padWordHeld=!press.released;
            beginPageWord(true);
            return true;
        }
        if(action==PadDiscard)return true;
        if(action==PadDrag){dx=press.dx;dy=press.dy;}
        m_pad.pressed=1;
        pointerEvent(BB10PointerDown);
        return false;
    }
    void dispatchPad(TrackpadEventType::Type type,double rawX,double rawY,long long sample)
    {
        m_seenPad=true;
        if(m_padWordHeld){
            // The on-screen grips alone can move a document selection.
            if(type==TrackpadEventType::Release || type==TrackpadEventType::Cancel)
                m_padWordHeld=false;
            return;
        }
        const int w=int(m_frame.width()),h=int(m_frame.height());
        if(type==TrackpadEventType::Cancel){
            m_editSwitch=false;
            hidePointer();
            return;
        }
        if(m_fccSerial && !m_contact && !m_fccComposing && webInteractionAllowed() &&
            (type==TrackpadEventType::Begin || type==TrackpadEventType::Move || type==TrackpadEventType::Press)){
            fccHide();
            setInputOwner(OwnerWeb,"pad-editor");
            m_padField=true;
            sendPadEdit(PadInspect);
        }
        if(w<2 || h<2 || !acceptsPagePointer()){
            hidePointer();
            return;
        }
        if(!m_control->isFocused() || m_owner!=OwnerWeb)restorePointerRoute();
        if(m_padPagePress.serial){
            if(type!=TrackpadEventType::Move && type!=TrackpadEventType::Release)return;
            if(resolvePadPagePress(rawX,rawY,type==TrackpadEventType::Release))return;
        }
        if(m_padField){
            editorStroke(type,rawX,rawY,monotonicMilliseconds());
            return;
        }
        if(type==TrackpadEventType::End){
            bb10_pointer_reset_speed(&m_pad,0);
            endPointerScroll();
            return;
        }
        if(type==TrackpadEventType::Release && !m_pad.pressed && !m_pad.toolbarPress)return;
        if(type==TrackpadEventType::Begin)bb10_pointer_reset_speed(&m_pad,sample);
        bb10_pointer_bounds(&m_pad,w,h);
        if(!m_pointerVisible){
            m_pointerVisible=true;
            pointerEvent(BB10PointerEnter);
        }
        if(type==TrackpadEventType::Move){
            const double x=m_pad.x,y=m_pad.y;
            double dx=0,dy=0;
            bb10_trackpad_motion(&m_pad,w,h,rawX,rawY,sample,&dx,&dy);
            if(m_pad.x!=x || m_pad.y!=y)pointerEvent(BB10PointerMove,m_pad.x-x,m_pad.y-y);
            if(dx || dy){
                pointerEvent(BB10PointerWheel,dx,dy);
                m_pad.scrolling=1;
            }else endPointerScroll();
        }else if(type==TrackpadEventType::Press && !m_pad.pressed && !m_pad.toolbarPress){
            endPointerScroll();
            if(!bb10_pointer_press(&m_pad,h)){
                if(m_pageGripHit[0] && !m_pageWordPending && !m_padPending){
                    m_pad.pressed=0;
                    m_padInspectAt=0;
                    if(!++m_sequence)++m_sequence;
                    m_padPagePress.serial=m_sequence;
                    m_padPagePress.onText=pointerShape()==2;
                    m_padPagePress.commit=m_engine->commit_serial(m_browser);
                    m_padPagePress.started=monotonicMilliseconds();
                }else pointerEvent(BB10PointerDown);
            }
        }else if(type==TrackpadEventType::Release){
            if(m_pad.toolbarPress){
                hidePointer();
                m_pad.y=qMax(0,h-84);
                m_shell->focusToolbarFromWeb(m_pad.x/w);
                return;
            }
            m_pad.pressed=0;
            pointerEvent(BB10PointerUp);
            if(m_engine->padEditor){
                m_padEditCommit=m_engine->commit_serial(m_browser);
                m_padInspectAt=monotonicMilliseconds()+65;
            }
        }
        if(m_pointerVisible)showPointer();
    }
    void systemMemoryWarning(bb::LowMemoryWarningLevel::Type level)
    {
        if(level<bb::LowMemoryWarningLevel::Clear || level>bb::LowMemoryWarningLevel::HighPriority)return;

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
        if(!m_frameWakeRegistered || m_inEnginePump || !webInteractionAllowed())return true;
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

    }

    /* Drops the "opens another app" notice, but only while it is still the
     * message on screen: a real load failure that replaced it must survive. */
    void clearBlockedNotice(){
        if(!m_shell || m_blockedNotice.isEmpty())return;
        if(m_shell->errorMessage()==m_blockedNotice)m_shell->setErrorMessage(QString());
        m_blockedNotice.clear();
    }

    void configureShellView()
    {
        if(m_engine->set_layout_zoom){
            const int percent=savedPageZoomPercent();
            if(m_engine->set_layout_zoom(m_browser,percent)){
                m_pageZoomPercent=percent;
                m_shell->setPageZoomPercent(percent);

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
            if(m_engine->screenTouch){
                m_nativeTouchEnabled=true;
                m_nativeTouchSince=monotonicMilliseconds();
                m_engine->screenTouch(m_browser,consumeScreenTouch,this);
                if(m_engine->screenPad)m_engine->screenPad(m_browser,consumeScreenPad);
            }
            m_control->setForwardedInputTypes(routeToPage?webInputTypes():InputType::None);

        }else puts("KEYBOARD route unavailable; physical keys use the Cascades listener only");
        if(m_desktop && m_engine->set_desktop)m_engine->set_desktop(m_browser,1);
        syncShellCapabilities();
    }
    void layoutChanged(const QRectF& frame) {
        if(frame.size()!=m_frame.size()){hidePointer();pinchCancelled();}
        m_frame=frame;
        int width=(int)frame.width(),height=(int)frame.height();if(width<=0||height<=0)return;
        if(m_failed || m_switchingSession)return;
        if(!m_browser){
            // Home is a Cascades view. A new profile needs no web process until
            // a real page is requested or a previously visible tab is restored.
            if(m_sessionGeneration && m_shell && m_shell->homeVisible() && !m_restoreAfterAttach && m_pendingUri.isEmpty() && m_pendingHtml.isEmpty())return;
            QByteArray group=m_control->windowGroup().toUtf8(),id=m_control->windowId().toUtf8();
            if(group.isEmpty()||id.isEmpty())return;

            m_browser=(m_shell && m_engine->createSession)
                ? m_engine->createSession(group.constData(),id.constData(),width,height,m_shell->incognito()?1:0)
                : m_engine->create(group.constData(),id.constData(),width,height);
            if(!m_browser){m_failed=true;puts("FAIL modern research host create");if(m_shell)m_shell->setErrorMessage(tr("The web engine failed to start"));return;}

            if(m_engine->drag_threshold)m_touchSlop=m_engine->drag_threshold(m_browser);
            /* Initial owner: the page, unless the shell starts on Home. The
             * routing itself is applied by the block below. */
            m_owner=(m_shell && m_shell->homeVisible())?OwnerBackground:OwnerWeb;
            if(m_shell){
                if(m_sessionGeneration && !m_engine->prepareWindow(m_browser,width,height)){
                    m_engine->destroy(m_browser);m_browser=0;m_failed=true;
                    m_shell->setLoading(false);m_shell->setErrorMessage(tr("The browser session could not be opened"));return;
                }
                configureShellView();
                if(m_sessionGeneration){
                    applyInputRouting();
                    dispatchAttachedSession();
                }

                else if(!m_pendingUri.isEmpty()){QByteArray uri=m_pendingUri;m_pendingUri.clear();m_engine->load(m_browser,uri.constData());}
                else if(!m_pendingHtml.isEmpty()){QByteArray html=m_pendingHtml;m_pendingHtml.clear();m_engine->load_html(m_browser,html.constData());}
            }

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
        // Screen's default sensitivity transfers input focus on touch-up,
        // independently of Control::isFocused(). Prevent that transfer before
        // showing each new child (including after a private session switch).
        if(m_hasTrackpad){
            const int sensitivity=SCREEN_SENSITIVITY_NO_FOCUS;
            screen_context_t context=0;
            if(screen_get_window_property_pv(window,SCREEN_PROPERTY_CONTEXT,(void**)&context) ||
               !context || screen_set_window_property_iv(window,SCREEN_PROPERTY_SENSITIVITY,&sensitivity) ||
               screen_flush_context(context,0))
                puts("FAIL setting non-focusing trackpad child");
        }
        m_sessionWindow=window;
        m_attached=true;if(m_browser && (!m_shell || !m_shell->homeVisible()) && !m_engine->visible(m_browser,1))puts("FAIL showing research child window");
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
            const bool more=m_engine->iterate(m_browser);
            // A WebProcess hit test may arrive after the finger stops moving.
            if(m_pointerVisible && m_cursorShape!=pointerShape())showPointer();
            if(!more)return;
            if(monotonicMilliseconds()>=deadline){
                // Return from the Qt callback so pending touch input can
                // run before another batch of synchronous Screen operations.
                if(responsive)scheduleEnginePump();
                return;
            }
        }

        if(m_pageGripSide>=0)scheduleEnginePump();
    }
    void pump(){
        padEditorPump();

        if((m_contact || !m_nativeContacts.isEmpty()) && monotonicMilliseconds()-m_contactLastActivity>8000){
            endTouchGesture("timeout");
            if(m_fccExitOnRelease){
                finishFccPageTouch();
                if(webInteractionAllowed() && !m_control->isFocused())m_control->requestFocus();
            }
        }

        if(!m_browser && !m_failed)layoutChanged(m_frame);
        {  restoreFccIme(); }
        pumpEngine();
        refreshEngineReaders();
        {

            updatePinchHandoff();
            syncScriptDialog();syncOptionMenu();syncNewWindowRequest();
            pageWordPump();
            fccPump();
            confirmEditorPaste();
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

                }
            }
        }
        if(m_shell && m_browser)syncShellCapabilities();

        publishHomeThumbnail();
        if(m_shell && m_browser && !m_shell->homeVisible() && m_engine->loading && m_engine->failed && m_engine->uri){
            bool loading=m_engine->loading(m_browser) || (!m_engine->finished(m_browser) && !m_engine->failed(m_browser));
            m_shell->setLoading(loading);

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

    }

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

        if(m_library && m_library->isVisible())m_library->hide();
        /* A navigation abandons the gesture that started it. */
        endTouchGesture("navigate");
        m_restoreAfterAttach=false;
        if(m_shell && !m_browser && !m_sessionGeneration && !m_failed && m_shell->homeVisible()){
            m_framesBeforeInitialCommit=0;
            m_shell->showInitialLoad(url.host());
        }
        if(m_shell){m_shell->setErrorMessage(QString());m_shell->setLoading(true);m_shell->setAddressText(url.toString());m_pendingUri=uri;m_shell->setHomeVisible(false);}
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

                if(!target.isEmpty()){
                    QByteArray uri=target.toUtf8();
                    m_shell->setAddressText(target);
                    m_shell->setHomeVisible(false);
                    m_shell->setLoading(true);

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

        m_blockedNotice=tr("This link opens another app: %1").arg(scheme);
        m_shell->setErrorMessage(m_blockedNotice);
        QTimer::singleShot(5000,this,SLOT(clearBlockedNotice()));
    }
    void shellVisibility(bool visible){if(m_browser){setInputOwner(visible && !sessionWindowPending()?OwnerWeb:OwnerBackground,"page-visibility");if((!visible || (m_attached && !sessionWindowPending())) && !m_engine->visible(m_browser,visible?1:0))puts("FAIL updating research child visibility");}}
    /* Copy the engine's pending dialog right after iterating; its strings are
     * only valid until the next iterate or answer. */
    void syncScriptDialog(){
        BB10ScriptDialogRequest request;
        if(m_browser && m_engine->dialog_peek){
            int type=0,offer=0;const char* message=0;const char* defaultText=0;
            unsigned serial=m_engine->dialog_peek(m_browser,&type,&message,&defaultText,&offer);
            if(serial==m_dialogs->serial())return;
            if(serial){request.serial=serial;request.type=type;request.message=QString::fromUtf8(message?message:"");request.defaultText=QString::fromUtf8(defaultText?defaultText:"");request.offerSuppress=offer!=0;}
        }
        m_dialogs->sync(request);
    }

    void beginPageWord(bool fromPad=false)
    {
        // Only touch sent a down. Trackpad presses are deferred until we
        // know whether they are clicks, drags or word selections.
        if(!fromPad)m_engine->touch(m_browser,3,m_sequence,m_touchLastX,m_touchLastY);
        closePageWordNative();
        m_pageWordViaPad=fromPad;
        m_pageWordNativeRequested=false;
        m_pageWordTracking=!fromPad;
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
        if(m_padPagePress.serial){
            double dx=0,dy=0;
            resolvePadPagePress(dx,dy,false);
        }
        const long long now=monotonicMilliseconds();
        if(m_pageWordShareDeadline && now>=m_pageWordShareDeadline){
            m_pageWordShareDeadline=0;
            m_pageWordShare->deleteLater();
            m_pageWordShare=0;
        }
        if(!webInteractionAllowed()){
            m_padWordHeld=false;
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
            m_padWordHeld=false;
            m_pageWordPending=0;
            return;
        }
        if(status!=2)return;

        const int x=(int)m_touchLastX,y=(int)m_touchLastY;
        const bool holding=m_pageWordViaPad?m_padWordHeld:m_contact;
        if(!m_pageWordViaPad && (qAbs(x-m_touchDownX)>16 || qAbs(y-m_touchDownY)>16))
            m_pageWordDragging=true;
        if(!m_pageWordViaPad && m_pageWordDragging && (qAbs(x-m_pageWordSentX)>=6 || qAbs(y-m_pageWordSentY)>=6)){
            m_pageWordSentX=x;m_pageWordSentY=y;
            m_pageWordDeadline=now+650;
            m_engine->extend_page_word(m_browser,x,y,m_pageWordPending);
        }else if(holding && !m_pageWordDragging && m_pageWordHoldStage<3 && m_engine->expand_page_word){
            // Give every range a full second after WebKit confirms it is active.
            if(!m_pageWordNextStageAt)m_pageWordNextStageAt=now+1000;
            else if(now>=m_pageWordNextStageAt){
                m_pageWordNextStageAt=0;
                m_pageWordDeadline=now+650;
                ++m_pageWordHoldStage;
                m_engine->expand_page_word(m_browser,m_pageWordPending,m_pageWordHoldStage);

            }
        }else if(!holding){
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
                        Image knob=pageGripImage();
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

        }
    }

    void capturePageGrip(bb::cascades::TouchEvent* event)
    {
        if(!m_pageWordNativeSerial||!m_pageGripDirect||!event||!webInteractionAllowed())return;
        const QPoint at(qRound(event->screenX()),qRound(event->screenY()));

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

    }

    void dismissEditorPaste()
    {
        if(!m_editPasteMenuSerial)return;
        const QByteArray id=m_editPasteMenuId;
        m_editPasteMenuId.clear();
        m_editPasteMenuSerial=0;
        m_editPasteMenuHit=QRectF();
        m_editPasteMenu->write("msg::cancel\ndat:json:{\"id\":\""+id+"\"}\n");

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
        if(empty_clipboard()!=0)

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
        if(m_engine->padEditor){
            TrackpadHandler* pad=TrackpadHandler::create();
            pad->setConsumeTrackpadEvents(ConsumeTrackpadEvent::Any);
            connect(pad,SIGNAL(trackpad(bb::cascades::TrackpadEvent*)),this,SLOT(trackpadInput(bb::cascades::TrackpadEvent*)));
            m_fccView->addEventHandler(pad);
        }
        m_fccPage->setParent(m_fccView);
        m_fccView->setPreferredWidth(m_frame.width());
        m_fccView->setPreferredHeight(m_frame.height());
        m_fccView->settings()->setBackground(Color::fromARGB(0));
        m_fccView->setLayoutProperties(AbsoluteLayoutProperties::create().x(0).y(0));
        m_fccEvents=new WebPageEventHandler(this);
        connect(m_fccPage,SIGNAL(initialized(const QString&)),this,SLOT(fccReady(const QString&)));
        connect(m_fccPage,SIGNAL(javaScriptResult(int,const QVariant&)),this,SLOT(fccScriptResult(int,const QVariant&)));
        connect(m_fccView,SIGNAL(messageReceived(const QVariantMap&)),this,SLOT(fccMirrorMessage(const QVariantMap&)));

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
            "function installField(multiline,predictive){"
            "if(multiline!==(field.tagName==='TEXTAREA')){var next=document.createElement(multiline?'textarea':'input');"
            "next.id='mirror';next.tabIndex=-1;field.parentNode.replaceChild(next,field);field=next;}"
            "field.setAttribute('spellcheck',predictive?'true':'false');"
            "field.setAttribute('autocorrect',predictive?'on':'off');"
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

    }

    void fccRelayTap(const QPointF& raw)
    {
        if(!webInteractionAllowed() || !m_fccBounds.contains(raw) || m_fccField.contains(raw))return;
        QPointF point=raw;
        // Cascades can deliver Down to the page and release to the native
        // margin. Finish that contact with its original sequence and point.
        // A margin tap with no pending Down needs the full touch pair.
        const bool pending=m_contact;
        if(pending){
            const QPointF delta=raw-QPointF(m_touchDownX,m_touchDownY);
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

    }

    void fccHide(bool restoreFocus=true)
    {
        // The overlay can borrow the system session without changing DOM
        // focus. Restore the service's target after WPE regains Screen focus.
        // focusMirror() takes keyboard focus before the first edit or second tap.
        // A trackpad handoff can therefore precede m_fccNativeContact.
        if(m_fccSerial && (m_fccNativeContact || m_owner==OwnerNativeEditor ||
                           m_fccInitScript.isEmpty()) && m_engine->reclaim_ime){
            m_fccResumeIme=true;
            m_fccResumeImeCommit=m_fccCommit;
        }
        if(m_fccSerial && m_engine->fcc_clear)m_engine->fcc_clear(m_browser,m_fccSerial);
        m_fccPending=m_fccSerial=m_fccStage=0;
        m_fccComposing=false;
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
        m_engine->reclaim_ime(m_browser);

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
        if(!m_browser||!m_shell||!m_engine->fcc_snapshot||!m_engine->fcc_result||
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

        m_fccBox->setTranslationX(m_fccBounds.x());
        m_fccBox->setTranslationY(m_fccBounds.y());
        m_fccBox->setMaxWidth(m_fccBounds.width());
        m_fccBox->setMaxHeight(m_fccBounds.height());
        m_fccBox->setPreferredWidth(m_fccBounds.width());
        m_fccBox->setPreferredHeight(m_fccBounds.height());
        m_fccView->setPreferredWidth(m_fccBounds.width());
        m_fccView->setPreferredHeight(m_fccBounds.height());
        m_fccStart=fields[7].toInt();m_fccEnd=fields[8].toInt();

        m_fccValue=fields[15];
        m_fccSampleScrollLeft=m_fccScrollLeft=fields[9].toDouble();
        m_fccBox->setVisible(true);
        QString script;
        QTextStream code(&script);
        const QByteArray alignment=fields[20];
        const char* align=alignment=="right"?"right":alignment=="center"?"center":alignment=="end"?"end":"start";
        const bool multiline=fields[28]=="TEXTAREA";
        m_fccInitialScrollTop=fields[34].toDouble();
        const bool predictive=fields.size()>41 && fields[41]=="1";
        code<<"(function(){var e=installField("<<(multiline?"true":"false")<<","<<(predictive?"true":"false")<<"),width="<<m_fccBounds.width()<<";"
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

                /* Unreadable popup: close it rather than leave the page waiting. */
                if(request.items.isEmpty()){m_engine->option_respond(m_browser,serial,-1);request.serial=0;}
            }
        }
        m_options->sync(request);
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
            m_blockedNotice.clear();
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
        if(!focused){
            hidePointer();
            if(m_contact && !m_pageWordTracking)QTimer::singleShot(0,this,SLOT(restorePointerRoute()));
        }
        /* Focus moving away from the page is a different owner, not just a
         * "web focus = 0": exactly one place decides, so the address bar and
         * the engine cannot both believe they are receiving keys. */
        if(!focused && (m_pageWordNativeSerial || m_padMenu || (m_editSwitch && m_padField)))return;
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

    void shellHome(){if(m_library && m_library->isVisible())m_library->hide();if(m_shell){m_shell->setLoading(false);m_shell->setErrorMessage(QString());m_shell->setHomeVisible(true);}setInputOwner(OwnerBackground,"home");}
    void captureHomeThumbnail(const QUrl& url)
    {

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

        const QByteArray thumbnail=m_thumbnailEncoding.result();
        if(!thumbnail.isEmpty())m_shell->setHomeThumbnail(m_thumbnailEncodingUrl,thumbnail);
        m_thumbnailEncodingUrl=QUrl();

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

    }
    void shellDesktop(bool desired){if(desired!=m_desktop)toggleDesktop();}
    void toggleDesktop(){
        if(!m_browser || !m_engine->set_desktop)return;
        bool next=!m_desktop;
        // A mode change reloads the document at a different CSS scale.
        // Retire the previous field and IME lease before changing geometry.
        endTouchGesture("display-mode");
        hidePointer();
        resetPadEditor();
        dismissEditorPaste();
        fccHide(false);
        m_fccResumeIme=false;
        m_editorCacheValid=false;
        m_lastEditorTapDownAt=0;
        if(!m_engine->set_desktop(m_browser,next?1:0))return;
        m_desktop=next;if(m_shell)m_shell->setDesktopMode(m_desktop);else if(m_mode)m_mode->setText(m_desktop?tr("Mobile Version"):tr("Desktop Version"));
        if(m_engine->has_reloadable_uri && m_engine->has_reloadable_uri(m_browser))m_engine->reload(m_browser);
    }
    void back(){endTouchGesture("back");if(m_browser)m_engine->back(m_browser);}
    void forward(){endTouchGesture("forward");if(m_browser)m_engine->forward(m_browser);}
    void reload(){endTouchGesture("reload");if(m_browser)m_engine->reload(m_browser);}

    void touched(bb::cascades::TouchEvent* event){
        if(!m_browser || !event)return;unsigned phase;
        if(event->isDown()){
            m_padMotion.motionSource=0;
            m_padSource=0;
            m_screenSwitch=false;
            m_lastScreenPad=0;
            resetPadEditor();
            hidePointer();
        }
        if(!m_nativeContacts.isEmpty() && !m_deliveringNativeTouch)return;

        if(m_pinchActive)return;

        if(!webInteractionAllowed()){

            return;
        }
        const QPointF raw(event->localX(),event->localY());
        /* The system TextSelectionMenu is a separate dialog window. Leave its
         * own taps alone; cancelling it here on Down prevented the paste
         * button from ever being reported by dialogservice. */
        if(event->isDown() && m_editPasteMenuSerial && m_editPasteMenuHit.contains(raw)){

            return;
        }
        const long long contactNow=monotonicMilliseconds();

        const QPointF point=raw;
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

            if(m_fccSerial && m_fccField.contains(raw)){
                fccNoteNativeContact();

                // The stock editor owns the entire contact, including its menu.
                m_nativeFieldContact=true;
                dismissEditorPaste();
                return;
            }
            if(m_contact){

                endTouchGesture("missed-up");
            }
            if(m_engine->fcc_snapshot){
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

            m_contactLastSample=sample;
            m_engine->timedTouch(m_browser,phase,m_sequence,x,y,(unsigned)sample);
        }else m_engine->touch(m_browser,phase,m_sequence,x,y);
        if(phase==2){
            m_touchLastX=x;m_touchLastY=y;
            finishFccPageTouch(!m_touchMoved);
        }
        if(phase==2){
            /* Cascades can deliver a tiny Move even for a stationary tap.
             * Use the actual down/up distance for the editor snapshot; the
             * separate m_touchMoved flag still governs page scrolling. */
            const double tapDx=point.x()-m_touchDownX,tapDy=point.y()-m_touchDownY;
            if(tapDx*tapDx+tapDy*tapDy<=double(m_touchSlop)*m_touchSlop){
                m_fccPending=m_fccTapSerial;
                m_fccRequestAt=monotonicMilliseconds()+95;
                m_fccFocusDeadline=m_fccRequestAt+550;

            }
        }
        if(phase>=2 && m_pageFocusAfterTouch){
            m_pageFocusAfterTouch=false;
            if(phase==2 && m_owner==OwnerWeb && !m_control->isFocused())m_control->requestFocus();
        }
        if(phase==2 && m_shell)m_shell->collapseAddressBar();
        if(phase>=2 && !m_pageWordTracking && m_shell){
            if(phase==2 && !m_touchMoved && m_seenPad && m_engine->padEditor){
                m_padEditCommit=m_engine->commit_serial(m_browser);
                m_padInspectAt=monotonicMilliseconds()+100;
            }
            QTimer::singleShot(0,this,SLOT(restorePointerRoute()));
        }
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
        if(!event || (m_shell && m_shell->toolbarFocused()))return;
        // Stock WebView can bubble an unaccepted key while its IMF is editing.
        // Never promote the underlying WPE editor on that key (or key-up).
        if(m_fccSerial && m_owner==OwnerNativeEditor)return;

        /* Single delivery point: keys reach the page only while the page owns
         * input. The page-level listener exists for keys that bubbled up from
         * another control, so it must not act while the address bar, a dialog
         * or a menu owns input: one keystroke must never edit two targets. */
        if(m_browser && webInteractionAllowed() && m_owner!=OwnerWeb &&
           (m_control->isFocused() || (m_keyFromPage && m_address && !m_address->isFocused())))
            setInputOwner(OwnerWeb,"key-autopromote");
        if(!m_browser || !webInteractionAllowed() || m_owner!=OwnerWeb){

            return;
        }
        restoreFccIme();

        if(!m_control->isFocused() && !(m_keyFromPage && m_shell && !m_address->isFocused()))return;
        /* Remember what is held, so a focus change can release it. */
        const bool down=event->isPressed();
        unsigned cap=(unsigned)event->keycap();
        unsigned symbol=(unsigned)event->key();
        if(!cap && (symbol==KEYCODE_LEFT_ALT || symbol==KEYCODE_RIGHT_ALT))cap=symbol;
        const bool altKey=cap==KEYCODE_LEFT_ALT || cap==KEYCODE_RIGHT_ALT;
        const BB10ChordAction chord=bb10_ime_chord_key(&m_imeChord,cap,altKey,
            cap==KEYCODE_RETURN,down,event->isAltPressed());
        if(chord==BB10ChordRepeat){event->accept();return;}
        if(down)m_downKeys.insert(cap);else m_downKeys.remove(cap);

        const bool switchReturn=chord==BB10ChordReturn;
        const bool translatedAlt=!event->isCtrlPressed() && bb10_ime_translated_alt(cap,symbol);
        const bool alt=altKey ? down : (switchReturn || m_imeChord.altCap || event->isAltPressed() || translatedAlt);
        if(altKey || switchReturn)symbol=cap;
        unsigned modifiers=(event->isCtrlPressed()?1u:0u)|(event->isShiftPressed()?2u:0u)|(alt?4u:0u);
        /* The IME owns physical keys whenever it is running. This listener is
         * the fallback for keys that never reach the view's own Screen queue
         * (the poll path goes quiet whenever Screen focus moves), and it used
         * to hand those keys straight to WebKit, skipping the input service
         * entirely: that is the "only Latin letters, candidate bar stuck"
         * state, and it is also how a stray Return could still submit a form.
         * Hand them to the same physical-key sender first; only fall through
         * to WebKit when there is no IMF session or the service refuses. */
        const bool altText=!altKey && !switchReturn && alt && !event->isCtrlPressed();
        if(altText && (!symbol || symbol==cap ||
           ((cap|32u)>='a' && (cap|32u)<='z' && (symbol|32u)==(cap|32u)))){
            // Cascades exposes the active Alt layer as a boolean. Let the
            // system's current keyboard layout resolve an untranslated keycap.
            const QString translated=event->toUnicode(bb::cascades::KeyModifier::Alt);
            if(translated.size()==1 && bb10_ime_alt_glyph(cap,translated.at(0).unicode()))
                symbol=translated.at(0).unicode();
        }
        {
            unsigned qnxModifiers=(event->isShiftPressed()?KEYMOD_SHIFT:0u)|(event->isCtrlPressed()?KEYMOD_CTRL:0u)|(alt?KEYMOD_ALT:0u);
            qnxModifiers=bb10_ime_alt_modifiers(translatedAlt,m_imeChord.altCap!=0,qnxModifiers);
            int sent=m_engine->physical_key && m_engine->physical_key(m_browser,down,cap,symbol,qnxModifiers,modifiers);
            // A rejected language switch must never submit a web form.
            if(sent || switchReturn){event->accept();return;}
        }
        // The fallback must deliver the resolved glyph as text. Keeping Alt
        // here makes WebKit interpret it as a shortcut when IMF is absent.
        if(altText && bb10_ime_alt_glyph(cap,symbol))modifiers&=~4u;
        int handled=m_engine->qnx_key(m_browser,down,cap,symbol,modifiers);

        if(handled)event->accept();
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

    }
    void optionMenuChosen(unsigned serial,int index){
        if(!m_browser || !m_engine->option_respond)return;
        bool ok=m_engine->option_respond(m_browser,serial,index)!=0;
        /* The engine rejects disabled rows and group headers; close the popup
         * instead of leaving the page waiting for an answer. */
        if(!ok && index!=-1)ok=m_engine->option_respond(m_browser,serial,-1)!=0;

    }
    /* A <select> popup keeps the page focused: the element stays the
     * focused control while the native list is open, as with other ports'
     * pickers. Removing web focus here would blur the page. */
    void optionMenuActive(bool active){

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
    void suspendWebFocus(){setInputOwner(OwnerBackground,"lifecycle-suspend");if(m_browser && m_engine->focus){m_engine->focus(m_browser,0);}}
    void resumeWebFocus(){
        if(!m_browser)return;
        if(!applicationIsForeground())return;
        if(m_shell && (m_shell->homeVisible() || m_shell->menuOpen()))return;
        if(m_dialogs->active() || (m_downloads && m_downloads->active()))return;
        setInputOwner(OwnerWeb,"lifecycle-resume");
        if(m_engine->focus && m_control->isFocused())m_engine->focus(m_browser,1);

    }

private:
    bool m_seenPad=false,m_screenSwitch=false,m_padField=false,m_padSelecting=false,m_editSwitch=false;
    bool m_padHeld=false,m_padPending=false,m_verticalIssued=false,m_padGrips=false;
    int m_padSource=0,m_padDirection=0;
    double m_padDistance=0;
    bool m_hasTrackpad=false;
    BB10PadMotion m_padMotion={};
    long long m_lastScreenPad=0,m_padInspectAt=0,m_padDeadline=0,m_editPressedAt=0;
    unsigned m_padEditCommit=0;
    quint64 m_padGeometry=0;
    ActionSet* m_padMenu=0;
    ContextMenuHandler* m_padMenuHandler=0;
    BB10Trackpad m_pad={};
    BB10PadPagePress m_padPagePress={};
    bool m_padWordHeld=false,m_pageWordViaPad=false;
    ImageView* m_cursor=0;
    bool m_pointerVisible=false;
    int m_cursorShape=0;
    QByteArray m_cursorImages[3];
    Engine* m_engine;
    BB10ScriptDialogPresenter* m_dialogs;
    BB10OptionMenuPresenter* m_options;
    ForeignWindowControl* m_control;
    TextField* m_address;
    Button* m_mode;
    BB10BrowserShell* m_shell;
    QByteArray m_pendingUri,m_pendingHtml,m_searchTemplate;
    unsigned m_failureSerial=0,m_recordedCommit=0;
    bool m_errorPageShown=false;
    BB10LibraryController* m_library=0;
    BB10TabList* m_tabs=bb10_tab_list_new();
    bool m_activeTabHasPage=false,m_restoreLoad=false;
    unsigned m_newWindowSerial=0;
    unsigned m_blockedSeen=0;
    QString m_blockedNotice;
    unsigned m_unwrapSeen=0;
    bool m_keyFromPage=false;
    bool m_touchMoved=false;
    float m_touchDownX=0,m_touchDownY=0;
    bool m_wasLoading=false;

    unsigned m_shellCapabilities=0;
    void* m_browser;
    QTimer* m_timer;
    QRectF m_frame;
    bool m_desktop;
    bool m_attached;
    bool m_failed;
    bool m_contact;
    unsigned m_sequence;
    InputOwner m_owner;

    long long m_contactStart;

    float m_touchLastX,m_touchLastY;
    QSet<unsigned> m_downKeys;
    BB10IMEChord m_imeChord={};

    BB10BrowserDownloads* m_downloads=0;

    BB10TabList* m_normalTabs=0;
    unsigned m_sessionGeneration=0;
    bool m_switchingSession=false;
    bool m_restoreAfterAttach=false;
    screen_window_t m_sessionWindow=0;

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

    int m_pageGripSide=-1;
    bool m_pageGripDirect=false,m_pageGripWaiting=false,m_pageGripDirty=false,m_pageGripReleased=false;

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

    bool m_frameWakeEnabled=false,m_frameWakeRegistered=false;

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

    long long m_contactClockAnchor=0;
    long long m_contactLastSample=0;

    unsigned m_touchSlop=16;
    unsigned m_pinchSnapshotSerial=0,m_nextPinchSnapshot=0;
    double m_pinchDistance=0,m_pinchScale=1,m_pinchTarget=1;
    QPoint m_pinchAnchor;
    QRect m_pinchBackingRect;
    long long m_contactLastActivity=0;
    long long m_pinchReleased=0;
    bool m_pinchActive=false,m_pinchPreview=false,m_pinchPreviewAttempted=false;
    bool m_pinchBackingRequested=false;
    int m_pageZoomPercent=defaultPageZoomPercent;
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

    /* UI language: zh_CN translation or English source strings. The
     * bootstrap passes the packaged directory; fall back to the standard
     * relative asset path of a BB10 app. */
    QByteArray translationDir=qgetenv("BB10_BROWSER_TRANSLATIONS");
    BB10BrowserTranslations* translations=new BB10BrowserTranslations(translationDir.isEmpty()?QString::fromLatin1("app/native/assets/translations"):QString::fromLocal8Bit(translationDir),&application);
    Engine engine;if(!engine.open(library)){puts("FAIL research engine symbols");return 2;}

    ForeignWindowControl* view=ForeignWindowControl::create().windowId("bb10-modern-research-view");
    view->setFocusPolicy(FocusPolicy::KeyAndTouch);
    // A scroll inside the document must not detach its trackpad handler.
    view->setFocusRetentionPolicyFlags(FocusRetentionPolicy::LoseToFocusable);
    // The foreign window covers the whole document. Its navigation target
    // is the pointer, so a system focus rectangle must not tint the page.
    view->navigation()->setDefaultHighlightEnabled(false);
    view->navigation()->setFocusPolicy(NavigationFocusPolicy::Focusable);
    view->setHorizontalAlignment(HorizontalAlignment::Fill);view->setVerticalAlignment(VerticalAlignment::Fill);
    view->setLayoutProperties(StackLayoutProperties::create().spaceQuota(1));

    if((!engine.loading || !engine.failed || !engine.uri)){puts("FAIL research shell engine status symbols");return 4;}
    BB10BrowserShell* shell=new BB10BrowserShell(view,&application);
    if(shell && !shell->isValid()){puts("FAIL experimental browser shell construction");return 5;}
    if(shell && !QObject::connect(translations,SIGNAL(languageChanged()),shell,SLOT(retranslate()))){puts("FAIL language change connection");return 5;}

    ResearchHost* host=new ResearchHost(&engine,view,shell->addressField(),&application);
    TextField* address=shell->addressField();
    if(shell){host->configureBrowserShell(shell);host->configureDownloads(shell);}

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

    link(QObject::connect(keys,SIGNAL(keyEvent(bb::cascades::KeyEvent*)),host,SLOT(keyed(bb::cascades::KeyEvent*))),"view keys");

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
            link(QObject::connect(shell,SIGNAL(libraryBackRequested()),library,SLOT(back())),"library back");
            link(QObject::connect(library,SIGNAL(returnToDrawer(bool)),shell,SLOT(returnToLibraryDrawer(bool))),"library drawer");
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
        host->installTrackpad();
        host->configurePageWordNative();
        host->applyInitialShellState();
    }

    Page* page=shell->page();
    if(shell){
        KeyListener* shellPageKeys=new KeyListener();page->addKeyListener(shellPageKeys);
        link(QObject::connect(shellPageKeys,SIGNAL(keyEvent(bb::cascades::KeyEvent*)),host,SLOT(keyedOnPage(bb::cascades::KeyEvent*))),"page keys");
    }

    if(!ok){puts("FAIL research host signal binding");return 3;}
    // Cascades enables the top-edge menu gesture even when no Menu is installed.
    if(shell)application.setMenuEnabled(false);
    application.setScene(page);

    int result=Application::exec();delete host;return result;
}
#include "modern-cascades-host.moc"
