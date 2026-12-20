/* Temporary, opt-in DOM observer for the login test. The isolated world
 * sends bounded numeric metadata; it never touches credential input values. */
static const char login_widget_script[] =
    "(() => {\n"
    "    const test = location.hostname === '127.0.0.1' && location.pathname.startsWith('/__bb10_login_fixture/');\n"
    "    if (!test && location.hostname !== 'chat.deepseek.com') return;\n"
    "    const post = window.webkit.messageHandlers.bb10LoginWidget;\n"
    "    const send = (event, bits = 0) => post.postMessage(event * 65536 + bits);\n"
    "    const buttonSelector = 'button, [role=\"button\"], input[type=\"button\"], input[type=\"submit\"], a';\n"
    "    const buttonAction = node => {\n"
    "        if (!node) return 0;\n"
    "        const label = (node.textContent || node.getAttribute('aria-label') || node.getAttribute('value') || '').trim();\n"
    "        if (/^(?:re)?send(?:\\s+(?:the|a))?(?:\\s+verification)?\\s+code(?:\\s*\\([^)]*\\))?$/i.test(label) ||\n"
    "            /^(?:重新发送|发送|获取)(?:短信|邮箱)?验证码/.test(label)) return 1;\n"
    "        if (/^(?:log\\s*in|sign\\s*in|登录|登入)$/i.test(label)) return 2;\n"
    "        return 0;\n"
    "    };\n"
    "    const provider = value => {\n"
    "        try {\n"
    "            const url = new URL(value, location.href);\n"
    "            const host = url.hostname.toLowerCase();\n"
    "            if (host === 'challenges.cloudflare.com') return 1;\n"
    "            if (host === 'hcaptcha.com' || host.endsWith('.hcaptcha.com')) return 2;\n"
    "            if (host === 'awswaf.com' || host.endsWith('.awswaf.com')) return 4;\n"
    "            if (host === 'ishumei.com' || host.endsWith('.ishumei.com') ||\n"
    "                (host === location.hostname && url.pathname === '/static/fp.min.js')) return 8;\n"
    "            if (test && url.pathname === '/__bb10_login_fixture/widget') return 16;\n"
    "        } catch {}\n"
    "        return 0;\n"
    "    };\n"
    "    const widgetState = () => {\n"
    "        let scripts = 0, frames = 0, visible = 0;\n"
    "        for (const script of document.querySelectorAll('script[src]'))\n"
    "            scripts |= provider(script.getAttribute('src'));\n"
    "        for (const frame of document.querySelectorAll('iframe[src]')) {\n"
    "            const bit = provider(frame.getAttribute('src'));\n"
    "            if (!bit) continue;\n"
    "            frames |= bit;\n"
    "            const rect = frame.getBoundingClientRect();\n"
    "            const style = getComputedStyle(frame);\n"
    "            if (rect.width > 2 && rect.height > 2 && rect.bottom > 0 && rect.right > 0 &&\n"
    "                rect.top < innerHeight && rect.left < innerWidth &&\n"
    "                style.display !== 'none' && style.visibility !== 'hidden' && style.opacity !== '0')\n"
    "                visible |= bit;\n"
    "        }\n"
    "        send(7, scripts | (frames << 5) | (visible << 10));\n"
    "    };\n"
    "    const matches = event => {\n"
    "        const target = event.target instanceof Element ? event.target.closest(buttonSelector) : null;\n"
    "        let action = buttonAction(target);\n"
    "        let button = action ? target : null;\n"
    "        const direct = !!button;\n"
    "        const point = event.changedTouches ? event.changedTouches[0] : event;\n"
    "        if (!button && point && Number.isFinite(point.clientX) && Number.isFinite(point.clientY)) {\n"
    "            for (const candidate of document.querySelectorAll(buttonSelector)) {\n"
    "                const candidateAction = buttonAction(candidate);\n"
    "                if (!candidateAction) continue;\n"
    "                const box = candidate.getBoundingClientRect();\n"
    "                if (box.width > 0 && box.height > 0 && point.clientX >= box.left &&\n"
    "                    point.clientX < box.right && point.clientY >= box.top && point.clientY < box.bottom) {\n"
    "                    button = candidate;\n"
    "                    action = candidateAction;\n"
    "                    break;\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "        if (!button) return -1;\n"
    "        return (direct ? 1 : 0) | (event.isTrusted ? 2 : 0) |\n"
    "            (button.matches(':disabled') || button.getAttribute('aria-disabled') === 'true' ? 4 : 0) |\n"
    "            (getComputedStyle(button).pointerEvents === 'none' ? 8 : 0) |\n"
    "            (event.defaultPrevented ? 16 : 0) | (action === 2 ? 32 : 0);\n"
    "    };\n"
    "    let last = 0;\n"
    "    let sequence = 0;\n"
    "    let releasedAction = -1;\n"
    "    let releasedAt = 0;\n"
    "    const listen = (type, id, capture) => document.addEventListener(type, event => {\n"
    "        const bits = matches(event);\n"
    "        if (id === 3) releasedAction = -1;\n"
    "        if (id === 6 && bits >= 0) {\n"
    "            releasedAction = bits & 32;\n"
    "            releasedAt = performance.now();\n"
    "        }\n"
    "        if (bits < 0) {\n"
    "            if (releasedAction >= 0 && performance.now() - releasedAt < 1000 &&\n"
    "                (id === 4 || id === 12 || id === 13))\n"
    "                send(id, releasedAction | 64 | (event.isTrusted ? 2 : 0));\n"
    "            return;\n"
    "        }\n"
    "        send(id, bits);\n"
    "        if (id !== 4 && id !== 6) return;\n"
    "        const current = ++sequence;\n"
    "        last = performance.now();\n"
    "        for (const delay of [0, 200, 1200, 3500])\n"
    "            setTimeout(() => { if (current === sequence) widgetState(); }, delay);\n"
    "    }, {capture, passive: true});\n"
    "    listen('touchstart', 2, true);\n"
    "    listen('pointerdown', 3, true);\n"
    "    listen('click', 4, true);\n"
    "    listen('click', 5, false);\n"
    "    listen('pointerup', 6, true);\n"
    "    listen('touchend', 10, true);\n"
    "    listen('touchend', 11, false);\n"
    "    listen('mousedown', 12, true);\n"
    "    listen('mouseup', 13, true);\n"
    "    listen('pointerdown', 14, false);\n"
    "    listen('touchstart', 15, false);\n"
    "    listen('pointercancel', 16, true);\n"
    "    listen('touchcancel', 17, true);\n"
    "    for (const [name, id] of [['load', 8], ['error', 9]])\n"
    "        document.addEventListener(name, event => {\n"
    "            if (!last || performance.now() - last > 12000) return;\n"
    "            const node = event.target;\n"
    "            if (!(node instanceof HTMLIFrameElement) && !(node instanceof HTMLScriptElement)) return;\n"
    "            const bit = provider(node.getAttribute('src'));\n"
    "            if (bit) send(id, bit);\n"
    "        }, true);\n"
    "    send(1);\n"
    "})();\n";

static void login_widget_message(WebKitUserContentManager* manager,JSCValue* value,gpointer data)
{
    (void)manager;(void)data;
    if(!jsc_value_is_number(value))return;
    double raw=jsc_value_to_double(value);
    static const char* const events[]={"","armed","touch-start","pointer-down","click-capture",
        "click-bubble","pointer-up","widget-state","asset-load","asset-error","touch-end-capture",
        "touch-end-bubble","mouse-down","mouse-up","pointer-down-bubble","touch-start-bubble",
        "pointer-cancel","touch-cancel"};
    if(!isfinite(raw)||raw<65536.0||raw>=65536.0*(sizeof(events)/sizeof(events[0]))||floor(raw)!=raw)return;
    unsigned packed=(unsigned)raw;
    unsigned event=packed>>16;
    unsigned bits=packed&65535u;
    if(event==7){
        g_printerr("LOGIN_WIDGET t=%lld event=widget-state scripts=%u frames=%u visible=%u\n",
            (long long)(g_get_monotonic_time()/1000),bits&31u,(bits>>5)&31u,(bits>>10)&31u);
    }else if((event>=2&&event<=6)||event>=10){
        g_printerr("LOGIN_WIDGET t=%lld event=%s action=%s direct=%u trusted=%u disabled=%u pointer_none=%u prevented=%u retargeted=%u\n",
            (long long)(g_get_monotonic_time()/1000),events[event],bits&32u?"login":"send-code",bits&1u,(bits>>1)&1u,
            (bits>>2)&1u,(bits>>3)&1u,(bits>>4)&1u,(bits>>6)&1u);
    }else{
        g_printerr("LOGIN_WIDGET t=%lld event=%s provider=%u\n",
            (long long)(g_get_monotonic_time()/1000),events[event],bits&31u);
    }
}

static void install_login_widget_observer(WebKitWebView* view)
{
    if(!g_getenv("BB10_RESEARCH_LOGIN_TRACE"))return;
    WebKitUserContentManager* manager=webkit_web_view_get_user_content_manager(view);
    const char* world="bb10-login-widget-diagnostics";
    if(!webkit_user_content_manager_register_script_message_handler(manager,"bb10LoginWidget",world))return;
    g_signal_connect(manager,"script-message-received::bb10LoginWidget",G_CALLBACK(login_widget_message),NULL);
    const char* allow[]={"https://chat.deepseek.com/*","http://127.0.0.1/*",NULL};
    WebKitUserScript* script=webkit_user_script_new_for_world(login_widget_script,
        WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,world,allow,NULL);
    webkit_user_content_manager_add_script(manager,script);
    webkit_user_script_unref(script);
}
