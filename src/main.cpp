#include "core.hpp"
#include "modloader.h"
#include <charconv>
#include <cstring>
using namespace radio;
static_assert(ML_API_VERSION==5 && sizeof(void*)==8);
namespace {
constexpr char id[]="cab_radio";
constexpr const char* keys[]={"toggle_radio","previous_station","next_station","volume_down","volume_up"};
constexpr const char* bands[]={"Country","Classic Rock","Pop","Rap / Hip-Hop","Reggae","Custom Music"};
const MLApi* ml{};
Control ctrl;
Mail mail;
HANDLE worker{};
std::atomic<bool> ready=false;
// Dirt Town simulates a real truck on the title screen. Only the gameplay HUD
// supplies ML_FRAME for a playable site. Never tune from a background tick.
std::atomic<uintptr_t> hudSite{0};
std::atomic<ULONGLONG> hudWhen{0};
static void onFrame(uintptr_t site){
    __try {
        hudSite=site;
        hudWhen=GetTickCount64();
    } __except(EXCEPTION_EXECUTE_HANDLER) {hudSite=0;}
}
struct Dashboard {
    bool configured=false,enabled=true,outside=false,entered=false;
    int selection=0,base=35,duration=4,previous=-1;
    unsigned serial=0;
    uintptr_t site=0;
    ULONGLONG pollAt=0,until=0,lastTick=0;
    Notice note{};
    char names[5][16]{};
    bool tapReady[5]{};
    unsigned bound[5]{};
} ui;

static int number(const char* name,int fallback,int low,int high){
    char text[32]{};
    int n=ml->Setting(id,name,text,sizeof text);
    if(n<=0||n>=int(sizeof text))return fallback;
    int value;
    auto r=std::from_chars(text,text+n,value);
    return r.ec==std::errc{}&&r.ptr==text+n?std::clamp(value,low,high):fallback;
}
static bool flag(const char* name,bool fallback){
    char text[16]{};
    ml->Setting(id,name,text,sizeof text);
    if(!_stricmp(text,"true")||!strcmp(text,"1"))return true;
    if(!_stricmp(text,"false")||!strcmp(text,"0"))return false;
    return fallback;
}
static void settings(ULONGLONG now){
    auto level=number("default_volume",35,0,100);
    if(!ui.configured||ui.base!=level)ctrl.volume=level;
    ui.base=level;
    ui.duration=number("hud_seconds",4,0,15);
    ui.outside=flag("play_outside_cab",false);
    if(!ui.configured){
        ui.selection=number("start_station",1,1,6)-1;
        ui.enabled=flag("start_enabled",true);
        ui.configured=true;
    }
    for(int i=0;i<5;++i){
        ml->KeyName(id,keys[i],ui.names[i],sizeof ui.names[i]);
        if(!ui.names[i][0])strcpy_s(ui.names[i],"--");
    }
    ui.pollAt=now+700;
}
// The SDK detects the edge of a held binding. A very fast press and release
// between two simulation ticks can be missed. Also accept a completed tap
// for the five simple shortcuts while this game is focused. Let the loader
// handle chords and alternatives. No keyboard hook or input history.
static int shortcut(const char* name){
    if(!name[0]||name[1])return 0;
    char c=name[0];
    if(c>='0'&&c<='9')return c;
    if(c>='A'&&c<='Z')return c;
    return c=='['?VK_OEM_4:c==']'?VK_OEM_6:0;
}
static void controls(bool allowed,bool (&pressed)[5]){
    DWORD owner=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&owner);
    bool focused=allowed&&owner==GetCurrentProcessId();
    bool plain=focused&&!(GetAsyncKeyState(VK_CONTROL)&0x8000)
        &&!(GetAsyncKeyState(VK_SHIFT)&0x8000)&&!(GetAsyncKeyState(VK_MENU)&0x8000);
    for(int i=0;i<5;++i){
        unsigned vk=shortcut(ui.names[i]);
        SHORT bits=focused&&vk?GetAsyncKeyState(vk):0;
        bool releasedTap=bits==1&&plain&&ui.tapReady[i]&&ui.bound[i]==vk;
        pressed[i]=ml->KeyPressed(id,keys[i])!=0||releasedTap;
        ui.bound[i]=vk;
        ui.tapReady[i]=plain&&!(bits&0x8000);
    }
}
static void card(bool allowed){
    auto index=ui.selection;
    bool known=ui.note.channel==index;
    const char* name=known?ui.note.name:bands[index];
    char status[112],tune[16],volume[16];
    snprintf(status,sizeof status,"%s  |  %d%%",name,ctrl.volume.load());
    snprintf(tune,sizeof tune,"%.6s / %.6s",ui.names[1],ui.names[2]);
    snprintf(volume,sizeof volume,"%.6s / %.6s",ui.names[3],ui.names[4]);
    MLCard c{};
    c.title="Dirt FM"; c.state=status; c.keys=3;
    c.key[0]=ui.names[0];c.what[0]=ui.enabled?"Off":"On";
    c.key[1]=tune;c.what[1]="Station";
    c.key[2]=volume;c.what[2]="Volume";
    c.hint=!ui.enabled?"Radio off":!allowed?"Paused on foot":
           known?ui.note.info:"Tuning...";
    ml->Card(&c);
}
static void update(uintptr_t site){
    if(!ready||ctrl.stop)return;
    auto now=GetTickCount64();
    if(!site||hudSite.load()!=site||now-hudWhen.load()>750){
        ctrl.target=-1;ui.site=0;ui.entered=false;ui.previous=-1;ui.until=0;
        return;
    }
    if(!ui.configured||now>=ui.pollAt)settings(now);
    if(ui.site!=site||now-ui.lastTick>2200){
        ui.site=site;ui.entered=false;ui.previous=-1;ui.until=0;ui.note={};
        for(bool& armed:ui.tapReady)armed=false;
    }
    ui.lastTick=now;
    uintptr_t obj=ml->Controlled(site);
    char machine[208]{};
    bool named=obj&&ml->MachineName(obj,machine,sizeof machine)>0&&machine[0];
    bool seated=named&&_strnicmp(machine,"walker",6)!=0;
    if(seated)ui.entered=true;
    bool allowed=seated||(named&&ui.outside&&ui.entered);
    bool pressed[5];
    controls(allowed,pressed);
    bool show=false;
    if(allowed){
        if(pressed[0]){ui.enabled=!ui.enabled;show=true;}
        if(pressed[1]!=pressed[2]){
            ui.selection=(ui.selection+(pressed[1]?5:1))%6;
            ui.note={};show=true;
        }
        if(pressed[3]!=pressed[4]){
            ctrl.volume=std::clamp(ctrl.volume.load()+(pressed[3]?-5:5),0,100);show=true;
        }
    }
    int wanted=(allowed&&ui.enabled)?ui.selection:-1;
    if(wanted!=ui.previous){
        if(wanted>=0)show=true;
        else if(!allowed)ui.until=0;
        ui.previous=wanted;
    }
    ctrl.choice=ui.selection;ctrl.target=wanted;ctrl.heartbeat=now;
    Notice notice;
    if(mail.poll(ui.serial,notice)&&notice.channel==ui.selection){
        ui.note=notice;
        if(wanted>=0)show=true;
    }
    if(show)ui.until=now+ui.duration*1000ULL;
    if(ui.duration&&now<ui.until)card(allowed);
}
static void tick(uintptr_t site){
    __try {update(site);}
    __except(EXCEPTION_EXECUTE_HANDLER){ctrl.target=-1;ui.previous=-1;}
}
static DWORD WINAPI runThread(void* p){
    try {work(ctrl,mail,static_cast<HMODULE>(p));}
    catch(...){mail.post(ctrl.choice,"Dirt FM","Startup failed. Check your install.");}
    return 0;
}
static void attach(HINSTANCE h){
    ml=MLBind();
    if(!ml||ml->version<5||!ml->loader_version||ml->loader_version[0]<'4'||!ml->engine)return;
    if(!ml->Subscribe||!ml->KeyPressed||!ml->KeyName||!ml->Setting||!ml->Controlled||
       !ml->MachineName||!ml->Card||!ml->Log)return;
    if(!ml->Subscribe(id,ML_FRAME,reinterpret_cast<void*>(&onFrame))){
        ml->Log(id,"Gameplay frame unavailable. Dirt FM inactive.");return;
    }
    if(!ml->Subscribe(id,ML_TICK,reinterpret_cast<void*>(&tick))){
        ml->Log(id,"Tick unavailable. Dirt FM inactive.");return;
    }
    // No waits, audio initialization or file reads under DLL loader lock.
    worker=CreateThread(nullptr,0,runThread,h,0,nullptr);
    if(!worker){ml->Log(id,"Dirt FM worker unavailable.");return;}
    ready=true;
    ml->Log(id,"Dirt FM 1.0.1 ready (SDK 5). Default keys: 7 previous, 8 on/off, 9 next.");
}
}
extern "C" __declspec(dllexport) void MLUnload(void){
    ready=false;ctrl.stop=true;ctrl.target=-1;
    if(worker){
        WaitForSingleObject(worker,INFINITE);
        CloseHandle(worker);worker=nullptr;
    }
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){
        __try{attach(h);}
        __except(EXCEPTION_EXECUTE_HANDLER){ready=false;ctrl.stop=true;}
    } else if(reason==DLL_PROCESS_DETACH){
        // Hot reload joins in MLUnload. Windows terminates threads on process exit.
        ready=false;ctrl.stop=true;
    }
    return TRUE;
}
