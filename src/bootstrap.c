#define _QNX_SOURCE 1
#include <dlfcn.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int set_path(const char* name,const char* root,const char* suffix)
{
    char path[4096];int n=snprintf(path,sizeof(path),"%s/%s",root,suffix);
    return n>0 && n<(int)sizeof(path) && setenv(name,path,1)==0;
}
int main(void)
{
    char native[4096],host[4096],engine[4096],config[4096],cache[4096];
    FILE* exe=fopen("/proc/self/exefile","rb");if(!exe)return 1;
    size_t count=fread(native,1,sizeof(native)-1,exe);int error=ferror(exe);fclose(exe);
    if(!count || count>=sizeof(native)-1 || error)return 1;
    native[count]=0;char* slash=strrchr(native,'/');if(!slash)return 1;*slash=0;
    const char* sandbox=getenv("SANDBOX");if(!sandbox || !*sandbox || strpbrk(sandbox,"<>&\"'"))return 2;
    if(snprintf(config,sizeof(config),"%s/data/fontconfig.xml",sandbox)>=(int)sizeof(config) ||
       snprintf(cache,sizeof(cache),"%s/data/fontcache",sandbox)>=(int)sizeof(cache) ||
       snprintf(host,sizeof(host),"%s/lib/modern-cascades-host.so",native)>=(int)sizeof(host) ||
       snprintf(engine,sizeof(engine),"%s/lib/libWPEWebKit-2.0.so.1",native)>=(int)sizeof(engine))return 2;
    /* Prefer the graphics configuration supplied by the OS. If unset,
     * use the installed driver directory only when there is a single choice. */
    const char* graphics=getenv("GRAPHICS_ROOT");
    if(!graphics || !*graphics){
        DIR* drivers=opendir("/usr/lib/graphics");
        if(drivers){
            char candidate[4096], path[4096];
            struct dirent* entry;
            int matches=0;
            while((entry=readdir(drivers))){
                if(entry->d_name[0]=='.')continue;
                int n=snprintf(path,sizeof(path),"/usr/lib/graphics/%s",entry->d_name);
                struct stat info;
                if(n>0 && n<(int)sizeof(path) && !stat(path,&info) && S_ISDIR(info.st_mode)){
                    if(++matches>1)break;
                    memcpy(candidate,path,n+1);
                }
            }
            closedir(drivers);
            if(matches==1 && setenv("GRAPHICS_ROOT",candidate,1))return 4;
        }
    }
    if(setenv("BB10_GPU_OUTPUT","1",1) ||
       setenv("BB10_RESEARCH_BROWSER_SHELL","1",1) ||
       setenv("BB10_RESEARCH_IME","1",1) ||
       /* Required by the stock .206 engine when running the shell-only build. */
#ifdef BB10_REFERENCE_ENGINE
       /* Only the archived .206 runtime switches these paths at startup. */
       setenv("BB10_RESEARCH_SYSTEM_IME","1",1) ||
       setenv("BB10_RESEARCH_SNAPSHOT_EDITOR_PROBE","1",1) ||
#endif
       setenv("BB10_RESEARCH_IMF_PHYSICAL_KEYS","1",1))return 4;
    if(mkdir(cache,0700) && access(cache,F_OK))return 3;
    FILE* font=fopen(config,"w");if(!font)return 3;
    const char* aliases="";
    /* Browser builds: map generic families and font names commonly requested
     * by websites to fonts installed on BB10 10.3.3 (family names read from
     * the Fontconfig cache generated on Q10 hardware). Without a mapping the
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
    int wrote=fprintf(font,"<?xml version=\"1.0\"?><!DOCTYPE fontconfig SYSTEM \"urn:fontconfig:fonts.dtd\"><fontconfig><dir>/usr/fonts/font_repository</dir><cachedir>%s</cachedir>%s</fontconfig>",cache,aliases);
    if(wrote<0 || fclose(font))return 3;
    const char* trust_asset="assets/test-ca.pem";
    if(setenv("FONTCONFIG_FILE",config,1) ||
       !set_path("HOME",sandbox,"data") || !set_path("XDG_CACHE_HOME",sandbox,"data") ||
       !set_path("XDG_DATA_HOME",sandbox,"data") || !set_path("WEBKIT_EXEC_PATH",native,"bin") ||
       !set_path("WEBKIT_INJECTED_BUNDLE_PATH",native,"lib") ||
       !set_path("BB10_RESEARCH_PKCS11_MODULE",native,"lib/p11-kit-trust-qnx.so") ||
       !set_path("BB10_RESEARCH_PKCS11_TRUST_PATH",native,trust_asset) ||
       !set_path("BB10_BROWSER_TRANSLATIONS",native,"assets/translations"))return 4;
    void* module=dlopen(host,RTLD_NOW|RTLD_LOCAL);if(!module){printf("FAIL host load: %s\n",dlerror());return 5;}
    int (*run)(int,char**,const char*)=(int(*)(int,char**,const char*))dlsym(module,"bb10_modern_research_gui_run");
    if(!run){puts("FAIL host entry");return 6;}
    char* args[]={(char*)"uniends-browser",NULL};int result=run(1,args,engine);
    return result;
}
