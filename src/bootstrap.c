#define _QNX_SOURCE 1
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(BB10_SANDBOX_MEDIA_SESSION)
#include <mm/renderer.h>
#endif
#if defined(BB10_SANDBOX_IMF_FOCUS)
int bb10_sandbox_imf_focus_probe(void);
#endif
#if defined(BB10_SANDBOX_IMF_KEY)
int bb10_sandbox_imf_key_probe(void);
#endif
#if defined(BB10_SANDBOX_MEDIA_PLAYBACK)
int bb10_sandbox_media_playback(const char*,const char*);
#endif
#if defined(BB10_SANDBOX_IMF_PANEL_TRACE)
int bb10_panel_observer_ready(void);
#endif

static int set_path(const char* name,const char* root,const char* suffix)
{
    char path[4096];int n=snprintf(path,sizeof(path),"%s/%s",root,suffix);
    return n>0 && n<(int)sizeof(path) && setenv(name,path,1)==0;
}
int main(void)
{
    char native[4096],host[4096],engine[4096],log[4096],config[4096],cache[4096];
    FILE* exe=fopen("/proc/self/exefile","rb");if(!exe)return 1;
    size_t count=fread(native,1,sizeof(native)-1,exe);int error=ferror(exe);fclose(exe);
    if(!count || count>=sizeof(native)-1 || error)return 1;
    native[count]=0;char* slash=strrchr(native,'/');if(!slash)return 1;*slash=0;
    const char* sandbox=getenv("SANDBOX");if(!sandbox || !*sandbox || strpbrk(sandbox,"<>&\"'"))return 2;
    if(snprintf(log,sizeof(log),"%s/data/modern-sandbox-probe.log",sandbox)>=(int)sizeof(log) ||
       snprintf(config,sizeof(config),"%s/data/fontconfig-probe.xml",sandbox)>=(int)sizeof(config) ||
       snprintf(cache,sizeof(cache),"%s/data/fontcache-probe",sandbox)>=(int)sizeof(cache) ||
       snprintf(host,sizeof(host),"%s/lib/modern-cascades-host.so",native)>=(int)sizeof(host) ||
       snprintf(engine,sizeof(engine),"%s/lib/libWPEWebKit-2.0.so.1",native)>=(int)sizeof(engine))return 2;
    FILE* output=freopen(log,"w",stdout);if(output)dup2(fileno(output),STDERR_FILENO);setvbuf(stdout,NULL,_IONBF,0);
#if defined(BB10_SANDBOX_IMF_PANEL_TRACE)
    if(!bb10_panel_observer_ready()){puts("FAIL isolated panel observer");return 5;}
    puts("CASCADE_PANEL observer_linked=1");
#endif
#if defined(BB10_INTERACTIVE_PREVIEW)
    puts("BB10 modern WebKit interactive experimental preview");
#if defined(BB10_INTERACTIVE_BROWSER_SHELL)
    if(setenv("BB10_RESEARCH_BROWSER_SHELL","1",1))return 4;
    /* The BAR descriptor can opt into per-event touch and key diagnostics.
     * Keep those synchronous writes off the ordinary input path. */
    char profile_path[4096];
    int gpu_flag=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/force-shm.flag",sandbox);
    if(gpu_flag<1 || gpu_flag>=(int)sizeof(profile_path))return 4;
    if(access(profile_path,R_OK)!=0 && setenv("BB10_GPU_OUTPUT","1",1))return 4;
    int diagnostics_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/browser-trace.flag",sandbox);
    if(diagnostics_length>0 && diagnostics_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0){
        if(setenv("BB10_RESEARCH_NAV_TRACE","1",1) || setenv("BB10_RESEARCH_SYSTEM_IME_TRACE","1",1) ||
           setenv("BB10_RESEARCH_IME_TRACE","1",1))return 4;
    }
    int login_trace_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/login-metadata.flag",sandbox);
    if(login_trace_length>0 && login_trace_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0)
        if(setenv("BB10_RESEARCH_LOGIN_TRACE","1",1) || setenv("BB10_RESEARCH_TOUCH_TRACE","1",1))return 4;
    int flow_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/login-flow.flag",sandbox);
    if(flow_length>0 && flow_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0)
        if(setenv("BB10_FLOW_TRACE","1",1))return 4;
    int fixture_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/dialog-fixture.flag",sandbox);
    if(fixture_length>0 && fixture_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0)
        if(setenv("BB10_RESEARCH_DIALOG_FIXTURE","1",1))return 4;
    int profile_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/frame-profile.flag",sandbox);
    if(profile_length>0 && profile_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0)
        if(setenv("BB10_RESEARCH_FRAME_PROFILE","1",1))return 4;
    profile_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/scroll-trace.flag",sandbox);
    if(profile_length>0 && profile_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0)
        if(setenv("BB10_RESEARCH_SCROLL_TRACE","1",1))return 4;
    profile_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/pipelined-touch.flag",sandbox);
    if(profile_length>0 && profile_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0)
        if(setenv("BB10_RESEARCH_PIPELINED_TOUCH","1",1))return 4;
    profile_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/legacy-touch-motion.flag",sandbox);
    if(profile_length>0 && profile_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0)
        if(setenv("BB10_RESEARCH_LEGACY_TOUCH_MOTION","1",1))return 4;
    profile_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/cascades-touch.flag",sandbox);
    if(profile_length>0 && profile_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0)
        if(setenv("BB10_RESEARCH_CASCADES_TOUCH","1",1))return 4;
    profile_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/scroll-lab.enabled",sandbox);
    if(profile_length>0 && profile_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0)
        if(setenv("BB10_RESEARCH_FRAME_TIMELINE","1",1))return 4;
    profile_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/eager-touch-resume.flag",sandbox);
    if(profile_length>0 && profile_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0)
        if(setenv("BB10_RESEARCH_EAGER_TOUCH_RESUME","1",1))return 4;
    profile_length=snprintf(profile_path,sizeof(profile_path),"%s/data/bb10-browser/loop-profile.flag",sandbox);
    if(profile_length>0 && profile_length<(int)sizeof(profile_path) && access(profile_path,R_OK)==0)
        if(setenv("BB10_RESEARCH_LOOP_PROFILE","1",1))return 4;
#if defined(BB10_INTERACTIVE_SYSTEM_IME)
    /* Ordinary-browser input method (input-architecture.md section 6).
     *
     * Only the three switches that make WebKit's input method context take
     * part are set:
     *   BB10_RESEARCH_IME              create the context for the view
     *   BB10_RESEARCH_SYSTEM_IME       open the BB10 IMF session on focus-in
     *   BB10_RESEARCH_IMF_PHYSICAL_KEYS deliver physical keys through IMF
     * Everything else stays off by default: the virtual keyboard panel
     * (IME_PANEL_PROBE), the identity fence and all
     * fixtures belong to the research harness, not to the browser. The two
     * trace switches only report counts and session state, never text.
     *
     * $HOME/bb10-browser/ime-mode.txt selects the configuration for the next
     * launch, so the variants can be compared without repackaging: "off"
     * runs this package without IMF, "on" runs the legacy bridge without the
     * editor snapshot, and "editor" supplies the caret and surrounding text.
     * The ordinary browser defaults to the snapshot-backed editor. */
    {
        char ime_mode[4096];int ime_off=0,ime_editor=1;
        if(snprintf(ime_mode,sizeof(ime_mode),"%s/data/bb10-browser/ime-mode.txt",sandbox)<(int)sizeof(ime_mode)){
            FILE* mode=fopen(ime_mode,"r");
            if(mode){char line[32]={0};if(fgets(line,sizeof(line),mode)){ime_off=!strncmp(line,"off",3);ime_editor=strncmp(line,"on",2)!=0;}fclose(mode);}
        }
        if(ime_off)puts("INPUT_IME system=off reason=ime-mode.txt");
        else{
            if(setenv("BB10_RESEARCH_IME","1",1) || setenv("BB10_RESEARCH_SYSTEM_IME","1",1) ||
               setenv("BB10_RESEARCH_IMF_PHYSICAL_KEYS","1",1))return 4;
            /* "editor" additionally attaches the committed-text snapshot the
             * input service queries for the caret and the text around it.
             * Native fields answer those queries; without them a Pinyin
             * composition is restarted on every keystroke. Restart only. */
            if(ime_editor && setenv("BB10_RESEARCH_SNAPSHOT_EDITOR_PROBE","1",1))return 4;
            printf("INPUT_IME system=on keys=imf panel=off editor=%d\n",ime_editor);
        }
    }
#endif
#if defined(BB10_INTERACTIVE_SHELL_HISTORY_TEST)
    if(setenv("BB10_RESEARCH_SHELL_HISTORY_TEST","1",1))return 4;
#endif
#if defined(BB10_INTERACTIVE_DIALOG_TEST)
    if(setenv("BB10_RESEARCH_DIALOG_FIXTURE","1",1) || setenv("BB10_RESEARCH_SELECTION_TRACE","1",1))return 4;
#endif
    char shell_pid_path[4096];
    if(snprintf(shell_pid_path,sizeof(shell_pid_path),"%s/data/browser-shell.pid",sandbox)>=(int)sizeof(shell_pid_path))return 4;
    FILE* shell_pid=fopen(shell_pid_path,"w");if(!shell_pid)return 4;
    int shell_pid_ok=fprintf(shell_pid,"%ld\n",(long)getpid())>=0;int shell_pid_close=fclose(shell_pid);
    if(!shell_pid_ok || shell_pid_close)return 4;
#endif
#else
    puts("BB10 modern WebKit sandbox HTTPS diagnostic; not a usable browser");
#endif
#if defined(BB10_SANDBOX_MEDIA_SESSION)
    char media_name[64];snprintf(media_name,sizeof(media_name),"bb10-webkit-probe-%ld",(long)getpid());
    alarm(20);mmr_connection_t* media=mmr_connect(NULL);
    if(!media){perror("FAIL sandbox mmr_connect");return 10;}
    mmr_context_t* context=mmr_context_create(media,media_name,0,0600);
    if(!context){perror("FAIL sandbox mmr_context_create");mmr_disconnect(media);return 11;}
    if(mmr_context_destroy(context)){perror("FAIL sandbox mmr_context_destroy");mmr_disconnect(media);return 12;}
    mmr_disconnect(media);puts("PASS sandbox mm-renderer connection and context lifecycle; no media playback");puts("sandbox host result=0");return 0;
#endif
#if defined(BB10_SANDBOX_IMF_FOCUS)
    alarm(20);int focus_result=bb10_sandbox_imf_focus_probe();printf("sandbox host result=%d\n",focus_result);return focus_result;
#endif
#if defined(BB10_SANDBOX_IMF_KEY)
    alarm(20);int key_result=bb10_sandbox_imf_key_probe();printf("sandbox host result=%d\n",key_result);return key_result;
#endif
#if defined(BB10_SANDBOX_MEDIA_PLAYBACK)
    alarm(20);int media_result=bb10_sandbox_media_playback(native,sandbox);printf("sandbox host result=%d\n",media_result);return media_result;
#endif
#if defined(BB10_SANDBOX_EXPECT_REJECT)
    if(setenv("BB10_RESEARCH_EXPECT_TLS_REJECT","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IME_ASYNC)
    if(setenv("BB10_RESEARCH_IME","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_CURSOR_FIXTURE)
    if(setenv("BB10_RESEARCH_KEY_SELFTEST","1",1) || setenv("BB10_RESEARCH_IME_RELATIVE_CURSOR_FIXTURE","1",1) || setenv("BB10_RESEARCH_CURSOR_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_STYLE_FIXTURE)
    if(setenv("BB10_RESEARCH_KEY_SELFTEST","1",1) || setenv("BB10_RESEARCH_IME_STYLE_FIXTURE","1",1) || setenv("BB10_RESEARCH_CURSOR_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_SYSTEM_IME)
    if(setenv("BB10_RESEARCH_IME","1",1) || setenv("BB10_RESEARCH_SYSTEM_IME","1",1))return 4;
#if !defined(BB10_SANDBOX_KEY_SELFTEST)
    if(setenv("BB10_RESEARCH_SYSTEM_IME_TRACE","1",1))return 4;
#endif
#endif
#if defined(BB10_SANDBOX_IMF_KEY_FIXTURE)
    if(setenv("BB10_RESEARCH_IMF_KEY_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_ALT_EXPERIMENT)
    if(setenv("BB10_RESEARCH_IMF_KEY_FIXTURE","1",1) || setenv("BB10_RESEARCH_IMF_ALT_EXPERIMENT","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_PHYSICAL_KEYS)
    if(setenv("BB10_RESEARCH_IMF_PHYSICAL_KEYS","1",1) || setenv("BB10_RESEARCH_IMF_DEFAULT_TEXT_STYLE","1",1))return 4;
#if !defined(BB10_SANDBOX_KEY_SELFTEST)
    if(setenv("BB10_RESEARCH_IME_TRACE","1",1))return 4;
#endif
#endif
#if defined(BB10_SANDBOX_IMF_EMPTY_EDITOR)
    if(setenv("BB10_RESEARCH_EMPTY_EDITOR_PROBE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_SNAPSHOT_EDITOR)
    if(setenv("BB10_RESEARCH_SNAPSHOT_EDITOR_PROBE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_PREEDIT_CONTEXT)
    if(setenv("BB10_RESEARCH_IME_PREEDIT_CONTEXT","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_EMPTY_COMPARISON)
    if(setenv("BB10_RESEARCH_IME_EMPTY_COMPARISON","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_REGION_FIXTURE)
    if(setenv("BB10_RESEARCH_IME_REGION_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_REGION_NATIVE)
    if(setenv("BB10_RESEARCH_IME_REGION_NATIVE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_SEQUENCE_TRACE)
    if(setenv("BB10_RESEARCH_IME_SEQUENCE_TRACE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_SEQUENCE_PROTOCOL)
    if(setenv("BB10_RESEARCH_IME_SEQUENCED_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_COMPOSITION_PROTOCOL)
    if(setenv("BB10_RESEARCH_IME_COMPOSITION_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_ASCII_REGION)
    if(setenv("BB10_RESEARCH_IME_ASCII_REGION_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_SCALAR_REGION)
    if(setenv("BB10_RESEARCH_IME_SCALAR_REGION_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_PINYIN)
    if(setenv("BB10_RESEARCH_IME_PINYIN_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_GENERIC_SCALAR_DELETE)
    if(setenv("BB10_RESEARCH_IME_GENERIC_SCALAR_DELETE_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_GENERIC_SCALAR_REGION)
    if(setenv("BB10_RESEARCH_IME_GENERIC_SCALAR_REGION_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_COMPOSITION_RECEIPT)
    if(setenv("BB10_RESEARCH_IME_COMPOSITION_RECEIPT","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_COMBINED_FIXTURE)
    if(setenv("BB10_RESEARCH_IME_COMBINED_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_ATOMIC_SNAPSHOT)
    if(setenv("BB10_RESEARCH_IME_COMBINED_SNAPSHOT","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_TAGGED_DELIVERY)
    if(setenv("BB10_RESEARCH_IME_TAGGED_DELIVERY","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_DUPLICATE_FIXTURE)
    if(setenv("BB10_RESEARCH_IME_DUPLICATE_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_PROCESS_EXIT_FAULT)
    if(setenv("BB10_RESEARCH_IME_PROCESS_EXIT_FAULT","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_EXIT_RECOVERY)
    if(setenv("BB10_RESEARCH_IME_EXIT_RECOVERY","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_EXIT_RECOVERY_AUTODRIVER)
    if(setenv("BB10_RESEARCH_IME_EXIT_RECOVERY_AUTODRIVER","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_PROCESS_DEATH_HANDOFF)
    if(setenv("BB10_RESEARCH_IME_PROCESS_DEATH_HANDOFF","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_OPERATION_IDENTITY)
    if(setenv("BB10_RESEARCH_IME_OPERATION_IDENTITY","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_IDENTITY_MISMATCH)
    if(setenv("BB10_RESEARCH_IME_IDENTITY_MISMATCH","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_POST_KEYDOWN_GUARD)
    if(setenv("BB10_RESEARCH_IME_POST_KEYDOWN_GUARD","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_POST_KEYDOWN_FOCUS_FAULT)
    if(setenv("BB10_RESEARCH_IME_POST_KEYDOWN_FOCUS_FAULT","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_SESSION_CLAIM)
    if(setenv("BB10_RESEARCH_IME_SESSION_CLAIM","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_ORDINARY_TICKET_FAULT)
    if(setenv("BB10_RESEARCH_IME_ORDINARY_TICKET_FAULT","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_PREEDIT_BARRIER)
    if(setenv("BB10_RESEARCH_IME_PREEDIT_BARRIER","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_PREEDIT_DELAY)
    if(setenv("BB10_RESEARCH_IME_PREEDIT_DELAY","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_KEY_METADATA)
    if(setenv("BB10_RESEARCH_IME_EVENT_METADATA","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_SYNC_DELETE)
    if(setenv("BB10_RESEARCH_IME_SYNC_DELETE","1",1) || setenv("BB10_RESEARCH_IME_TRACE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_REGION_TRACE)
    if(setenv("BB10_RESEARCH_IME_REGION_TRACE","1",1) || setenv("BB10_RESEARCH_IME_TRACE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_REGION_APPLY)
    if(setenv("BB10_RESEARCH_IME_REGION_APPLY","1",1) || setenv("BB10_RESEARCH_IME_TRACE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_PANEL_PROBE)
    if(setenv("BB10_RESEARCH_IME_PANEL_PROBE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_CARET_PROBE)
    if(setenv("BB10_RESEARCH_IME_CARET_PROBE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_IDENTITY_TRACE)
    if(setenv("BB10_RESEARCH_IME_IDENTITY_TRACE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_IDENTITY_FENCE)
    if(setenv("BB10_RESEARCH_IME_IDENTITY_FENCE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_IDENTITY_REBIND)
    if(setenv("BB10_RESEARCH_IME_IDENTITY_REBIND","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_VALIDATION_IPC)
    if(setenv("BB10_RESEARCH_IME_VALIDATION_IPC","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_IDENTITY_ATOMIC)
    if(setenv("BB10_RESEARCH_IME_ATOMIC_FIXTURE","1",1) || setenv("BB10_RESEARCH_IME_ATOMIC_SELFTEST","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_IDENTITY_REENTRANT)
    if(setenv("BB10_RESEARCH_IME_ATOMIC_REENTRANT","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_IDENTITY_CAUSAL)
    if(setenv("BB10_RESEARCH_IME_CAUSAL_DELETE","1",1) || setenv("BB10_RESEARCH_IME_ATOMIC_FIXTURE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_RICH_TRACE)
    if(setenv("BB10_RESEARCH_IME_RICH_TRACE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_TOUCH_ISOLATION)
    if(setenv("BB10_RESEARCH_TOUCH_ISOLATION","1",1) || setenv("BB10_RESEARCH_TOUCH_TRACE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_SCREEN_KEY_TRACE)
    if(setenv("BB10_RESEARCH_SCREEN_KEY_TRACE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_SCREEN_KEY_ROUTE)
    if(setenv("BB10_RESEARCH_SCREEN_KEY_ROUTE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_IMF_FOCUS_REFRESH)
    if(setenv("BB10_RESEARCH_IME_FOCUS_REFRESH","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_KEY_SELFTEST)
    if(setenv("BB10_RESEARCH_KEY_SELFTEST","1",1))return 4;
    char pid_path[4096];if(snprintf(pid_path,sizeof(pid_path),"%s/data/keyboard-selftest.pid",sandbox)>=(int)sizeof(pid_path))return 4;
    FILE* pid_file=fopen(pid_path,"w");if(!pid_file)return 4;
    int pid_written=fprintf(pid_file,"%ld\n",(long)getpid()),pid_closed=fclose(pid_file);if(pid_written<0 || pid_closed)return 4;
#endif
#if defined(BB10_SANDBOX_SCROLL_PERF)
    if(setenv("BB10_RESEARCH_FRAME_PROFILE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_SCROLL_ASYNC_POST)
    if(setenv("BB10_RESEARCH_ASYNC_POST","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_SCROLL_FAST_PUMP)
    if(setenv("BB10_RESEARCH_FAST_PUMP","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_TOUCH_TRACE)
    if(setenv("BB10_RESEARCH_TOUCH_TRACE","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_REPEAT_TAP)
    if(setenv("BB10_RESEARCH_REPEAT_TAP","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_FOREGROUND_TEST)
    if(setenv("BB10_RESEARCH_FOREGROUND_TEST","1",1))return 4;
#endif
#if defined(BB10_SANDBOX_MANUAL_FOCUS) || defined(BB10_INTERACTIVE_PREVIEW) || defined(BB10_SANDBOX_FOREGROUND_TEST)
    if(setenv("BB10_RESEARCH_KEEP_AWAKE","1",1))return 4;
#endif
    if(mkdir(cache,0700) && access(cache,F_OK))return 3;
    FILE* font=fopen(config,"w");if(!font)return 3;
    const char* aliases="";
#if defined(BB10_INTERACTIVE_PREVIEW)
    /* Browser builds: map generic families and font names commonly requested
     * by websites to fonts installed on BB10 10.3.3 (family names read from
     * the Fontconfig cache generated on Q10 SQN100-5). Without a mapping the
     * default match was a font WebKit could not use (zero metrics): line
     * height 0, empty caret rectangles, invisible selection highlight.
     * Each list ends with CJK, Korean and emoji fallbacks. */
#define BB10_FONT_CJK "<family>Monotype Hei GB18030</family><family>MHei HK</family><family>HeiseiKakuGoth_JIS0213C</family><family>Malgun Gothic</family><family>Noto Color Emoji</family>"
#define BB10_FONT_ALIAS(name,list) "<alias><family>" name "</family><prefer>" list "</prefer></alias>"
    aliases=
        /* Any other requested family falls back to the sans-serif list; this
         * must precede the aliases, which Fontconfig applies in file order. */
        "<match target=\"pattern\"><edit name=\"family\" mode=\"append_last\"><string>sans-serif</string></edit></match>"
        BB10_FONT_ALIAS("sans-serif","<family>Slate Pro</family><family>Arial</family>" BB10_FONT_CJK "<family>DejaVu Sans</family>")
        BB10_FONT_ALIAS("serif","<family>Times New Roman</family><family>Georgia</family>" BB10_FONT_CJK "<family>DejaVu Serif</family>")
        BB10_FONT_ALIAS("monospace","<family>Courier New</family><family>Andale Mono</family>" BB10_FONT_CJK "<family>DejaVu Sans Mono</family>")
        BB10_FONT_ALIAS("cursive","<family>Comic Sans MS</family>" BB10_FONT_CJK)
        BB10_FONT_ALIAS("fantasy","<family>Impact</family>" BB10_FONT_CJK)
        BB10_FONT_ALIAS("system-ui","<family>Slate Pro</family><family>Arial</family>" BB10_FONT_CJK)
        BB10_FONT_ALIAS("-apple-system","<family>Slate Pro</family><family>Arial</family>" BB10_FONT_CJK)
        BB10_FONT_ALIAS("BlinkMacSystemFont","<family>Slate Pro</family><family>Arial</family>" BB10_FONT_CJK)
        BB10_FONT_ALIAS("Helvetica","<family>Arial</family>" BB10_FONT_CJK)
        BB10_FONT_ALIAS("Helvetica Neue","<family>Arial</family>" BB10_FONT_CJK)
        BB10_FONT_ALIAS("Segoe UI","<family>Slate Pro</family><family>Arial</family>" BB10_FONT_CJK)
        BB10_FONT_ALIAS("Roboto","<family>Slate Pro</family><family>Arial</family>" BB10_FONT_CJK)
        BB10_FONT_ALIAS("Times","<family>Times New Roman</family>" BB10_FONT_CJK)
        BB10_FONT_ALIAS("Courier","<family>Courier New</family>" BB10_FONT_CJK)
        BB10_FONT_ALIAS("PingFang SC","<family>Monotype Hei GB18030</family>")
        BB10_FONT_ALIAS("Microsoft YaHei","<family>Monotype Hei GB18030</family>")
        BB10_FONT_ALIAS("Hiragino Sans GB","<family>Monotype Hei GB18030</family>")
        BB10_FONT_ALIAS("Heiti SC","<family>Monotype Hei GB18030</family>")
        BB10_FONT_ALIAS("STHeiti","<family>Monotype Hei GB18030</family>")
        BB10_FONT_ALIAS("SimHei","<family>Monotype Hei GB18030</family>")
        BB10_FONT_ALIAS("SimSun","<family>Monotype Hei GB18030</family>")
        BB10_FONT_ALIAS("PingFang TC","<family>MHei HK</family>")
        BB10_FONT_ALIAS("PingFang HK","<family>MHei HK</family>")
        BB10_FONT_ALIAS("Microsoft JhengHei","<family>MHei HK</family>")
        BB10_FONT_ALIAS("Apple Color Emoji","<family>Noto Color Emoji</family>")
        BB10_FONT_ALIAS("Segoe UI Emoji","<family>Noto Color Emoji</family>");
#elif defined(BB10_SANDBOX_FONT_ALIASES_PROBE)
    /* Q10-only experiment: these installed DejaVu families were checked on
     * device. Do not make them the default for other devices or previews. */
    aliases="<alias><family>sans-serif</family><prefer><family>DejaVu Sans</family></prefer></alias>"
            "<alias><family>serif</family><prefer><family>DejaVu Serif</family></prefer></alias>"
            "<alias><family>monospace</family><prefer><family>DejaVu Sans Mono</family></prefer></alias>";
#endif
    int wrote=fprintf(font,"<?xml version=\"1.0\"?><!DOCTYPE fontconfig SYSTEM \"urn:fontconfig:fonts.dtd\"><fontconfig><dir>/usr/fonts/font_repository</dir><cachedir>%s</cachedir>%s</fontconfig>",cache,aliases);
    if(wrote<0 || fclose(font))return 3;
    const char* trust_asset="assets/test-ca.pem";
#if defined(BB10_SANDBOX_TLS_DISTRUST_BEFORE)
    trust_asset="assets/tls-test-trust";if(setenv("BB10_RESEARCH_TLS_DISTRUST_TEST","before",1))return 4;
#elif defined(BB10_SANDBOX_TLS_DISTRUST_AFTER)
    trust_asset="assets/tls-test-trust";if(setenv("BB10_RESEARCH_TLS_DISTRUST_TEST","after",1))return 4;
#elif defined(BB10_SANDBOX_TLS_MULTI_STORE)
    trust_asset="assets/tls-test-trust";if(setenv("BB10_RESEARCH_TLS_MULTI_STORE_TEST","1",1))return 4;
#endif
    if(setenv("FONTCONFIG_FILE",config,1) || setenv("GRAPHICS_ROOT","/usr/lib/graphics/msm8960",1) ||
       setenv("BB10_RESEARCH_EPHEMERAL","1",1) ||
       !set_path("HOME",sandbox,"data") || !set_path("XDG_CACHE_HOME",sandbox,"data") ||
       !set_path("XDG_DATA_HOME",sandbox,"data") || !set_path("WEBKIT_EXEC_PATH",native,"bin") ||
       !set_path("WEBKIT_INJECTED_BUNDLE_PATH",native,"lib") ||
       !set_path("BB10_RESEARCH_PKCS11_MODULE",native,"lib/p11-kit-trust-qnx.so") ||
       !set_path("BB10_RESEARCH_PKCS11_TRUST_PATH",native,trust_asset) ||
       !set_path("BB10_BROWSER_TRANSLATIONS",native,"assets/translations"))return 4;
#if !defined(BB10_INTERACTIVE_PREVIEW) && !defined(BB10_SANDBOX_KEY_SELFTEST)
    if(setenv("BB10_RESEARCH_IPC_TRACE","1",1) || setenv("BB10_RESEARCH_TLS_TRACE","1",1) || setenv("BB10_RESEARCH_HOLD_DISPLAY","1",1))return 4;
#endif
    void* module=dlopen(host,RTLD_NOW|RTLD_LOCAL);if(!module){printf("FAIL host load: %s\n",dlerror());return 5;}
    int (*run)(int,char**,const char*)=(int(*)(int,char**,const char*))dlsym(module,"bb10_modern_research_gui_run");
    if(!run){puts("FAIL host entry");return 6;}
#if defined(BB10_INTERACTIVE_PREVIEW)
    char* args[]={(char*)"modern-preview",NULL};int result=run(1,args,engine);
#elif defined(BB10_SANDBOX_MANUAL_FOCUS)
    char* args[]={(char*)"focus-sandbox-probe",(char*)"--manual-focus-test",NULL};int result=run(2,args,engine);
#elif defined(BB10_SANDBOX_UNDERLINE_API)
    char* args[]={(char*)"modern-sandbox-probe",(char*)"--self-test-underline-api",NULL};int result=run(2,args,engine);
#elif defined(BB10_SANDBOX_TLS_DISTRUST_BEFORE) || defined(BB10_SANDBOX_TLS_DISTRUST_AFTER)
    char* args[]={(char*)"modern-sandbox-probe",(char*)"--self-test-tls-distrust",NULL};int result=run(2,args,engine);
#elif defined(BB10_SANDBOX_TLS_MULTI_STORE)
    char* args[]={(char*)"modern-sandbox-probe",(char*)"--self-test-tls-multistore",NULL};int result=run(2,args,engine);
#elif defined(BB10_SANDBOX_IME_ASYNC)
    char* args[]={(char*)"modern-sandbox-probe",(char*)"--self-test-async-ime",NULL};int result=run(2,args,engine);
#elif defined(BB10_SANDBOX_DISPLAY_MODE)
    char* args[]={(char*)"modern-sandbox-probe",(char*)"--self-test-display-mode",NULL};int result=run(2,args,engine);
#elif defined(BB10_SANDBOX_SCROLL_PERF)
    char* args[]={(char*)"modern-sandbox-probe",(char*)"--self-test-scroll-perf",NULL};int result=run(2,args,engine);
#elif defined(BB10_SANDBOX_IDLE_PERF)
    char* args[]={(char*)"modern-sandbox-probe",(char*)"--self-test-idle-perf",NULL};int result=run(2,args,engine);
#elif defined(BB10_SANDBOX_PUMP_COMPARISON)
    char* args[]={(char*)"modern-sandbox-probe",(char*)"--self-test-pump-comparison",NULL};int result=run(2,args,engine);
#elif defined(BB10_SANDBOX_TAP_TEST)
    char* args[]={(char*)"modern-sandbox-probe",(char*)"--self-test-tap",NULL};int result=run(2,args,engine);
#else
    char* args[]={(char*)"modern-sandbox-probe",(char*)"--self-test-https",NULL};int result=run(2,args,engine);
#endif
    printf("sandbox host result=%d\n",result);return result;
}
