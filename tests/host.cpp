#include <windows.h>
#include "modloader.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <map>
#include <vector>
#include <set>
#include <filesystem>
#include <chrono>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s [%s / %s]\n",__LINE__,#x,state.c_str(),hint.c_str());return 1;}}while(false)
static std::map<std::string,std::string> settings{
 {"toggle_radio","8"},{"previous_station","7"},{"next_station","9"},{"volume_down","["},{"volume_up","]"},
 {"default_volume","0"},{"play_outside_cab","false"},{"hud_seconds","1"},{"start_enabled","true"},{"start_station","6"}};
static std::string press,state,hint,machine,hotkey,tuneKeys,volumeKeys;
static bool subscribe=true,fault=false,sawBackup=false,gotLive=false;
static int cards=0;
static void(*tick)(uintptr_t);
static void(*hudFrame)(uintptr_t);
static std::set<std::string> titles;
static void logger(const char*,const char*,...){}
static void frame(uintptr_t site=1){
    hudFrame(site);tick(site);press.clear();
}
static void key(const char* k){press=k;frame();}
static void pump(int ms){
    auto end=GetTickCount64()+ms;while(GetTickCount64()<end){frame();Sleep(8);}
}
static bool await(const std::string& text,int timeout){
    auto end=GetTickCount64()+timeout;
    while(GetTickCount64()<end){
        frame();
        if(hint.find(text)!=std::string::npos)return true;
        Sleep(10);
    }
    return false;
}
int wmain(int argc,wchar_t** argv){
    CHECK(argc==2);
    auto folder=std::filesystem::absolute(argv[1]);
    auto dll=folder/"cab_radio.dll";
    auto stub=LoadLibraryW((std::filesystem::current_path()/"version.dll").c_str());
    CHECK(stub);
    auto configure=(void(*)(const MLApi*))GetProcAddress(stub,"Configure");
    CHECK(configure);
    MLApi api{};
    api.version=5;api.loader_version="4.0.0";api.engine=1;
    api.Subscribe=[](const char* id,int ev,void* fn)->int{
        if(!subscribe||strcmp(id,"cab_radio")||!fn)return 0;
        if(ev==ML_FRAME)hudFrame=(void(*)(uintptr_t))fn;
        else if(ev==ML_TICK)tick=(void(*)(uintptr_t))fn;
        else return 0;
        return 1;
    };
    api.Log=logger;
    api.KeyPressed=[](const char*,const char* k){return int(press==k);};
    api.Setting=api.KeyName=[](const char*,const char* k,char* out,int n){return snprintf(out,n,"%s",settings[k].c_str());};
    api.Controlled=[](uintptr_t site)->uintptr_t{
        if(fault) RaiseException(0xe1234321,0,0,nullptr);
        return site&&!machine.empty()?55:0;
    };
    api.MachineName=[](uintptr_t,char* out,int n){return snprintf(out,n,"%s",machine.c_str());};
    api.Card=[](const MLCard* c){
        if(c->keys!=3||strcmp(c->title,"Dirt FM"))abort();
        state=c->state;hotkey=c->key[0];tuneKeys=c->key[1];volumeKeys=c->key[2];
        if(hint!=c->hint)printf("HUD %s / %s\n",c->state,c->hint);
        hint=c->hint;
        if(hint.starts_with("track"))titles.insert(hint);
        if(hint=="Tuning backup...")sawBackup=true;
        else if(sawBackup && !hint.empty() && hint!="Tuning..." && hint!="Tuning live..." && !hint.starts_with("Signal lost"))gotLive=true;
        cards++;
    };
    configure(&api);
    for(int i=0;i<3;++i){
        api.version=i==0?4:5;api.loader_version=i==1?"3.0.0":"4.0.0";subscribe=i!=2;
        auto ignore=LoadLibraryW(dll.c_str()); CHECK(ignore&&!tick);FreeLibrary(ignore);
    }
    subscribe=true;
    auto plugin=LoadLibraryW(dll.c_str());CHECK(plugin&&tick);
    auto unload=(void(*)())GetProcAddress(plugin,"MLUnload");CHECK(unload);
    CHECK(hudFrame);
    machine="truck";
    for(int i=0;i<60;++i)tick(100);
    hudFrame(0);tick(100);hudFrame(10);tick(100);CHECK(!cards);
    hudFrame(100);Sleep(830);tick(100);CHECK(!cards);
    puts("PASS simulated menu truck rejected without matching gameplay frames");
    machine="walker_0";pump(120);CHECK(!cards);
    machine="excavator";CHECK(await("track",4500)); CHECK(state.starts_with("Custom Music"));
    CHECK(hotkey=="8" && tuneKeys=="7 / 9" && volumeKeys=="[ / ]");
    int n=cards;
    machine="walker";pump(1250);CHECK(cards==n);
    machine="super_duty";frame();CHECK(cards>n&&hint.starts_with("track"));
    pump(3800);CHECK(titles.size()==4);
    key("toggle_radio");CHECK(hint=="Radio off");
    key("next_station");CHECK(state.starts_with("Country"));
    key("previous_station");CHECK(state.starts_with("Custom Music"));
    key("volume_up");CHECK(state.ends_with("5%"));
    key("volume_down");CHECK(state.ends_with("0%"));
    settings["toggle_radio"]="F7";settings["previous_station"]="F6";settings["next_station"]="F8";settings["play_outside_cab"]="true";pump(1150);
    n=cards;pump(120);CHECK(cards==n);
    machine="walker_6";key("toggle_radio");CHECK(hotkey=="F7" && tuneKeys=="F6 / F8");CHECK(await("track",1500));
    fault=true;frame();fault=false;machine.clear();frame();frame(0);
    machine="custom_dump_13";frame();CHECK(state.starts_with("Custom Music"));
    key("next_station");CHECK(state.starts_with("Country"));
    auto deadline=GetTickCount64()+19000;
    while(!gotLive&&GetTickCount64()<deadline)pump(20);
    CHECK(sawBackup&&gotLive);
    pump(1700);
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<10000;++i)frame();
    auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    printf("10000 synthetic ticks during streaming: %.3f seconds\n",elapsed);CHECK(elapsed<1.5);
    key("next_station");pump(270);
    key("previous_station");pump(80);
    auto t=GetTickCount64();unload();CHECK(GetTickCount64()-t<2500);FreeLibrary(plugin);
    printf("PASS live cancel and unload in %llu ms\n",GetTickCount64()-t);
    tick=nullptr;settings["start_enabled"]="false";settings["start_station"]="2";
    plugin=LoadLibraryW(dll.c_str());CHECK(plugin&&tick);
    n=cards;pump(160);CHECK(n==cards);
    key("toggle_radio");CHECK(state.starts_with("Classic Rock"));
    pump(60);((void(*)())GetProcAddress(plugin,"MLUnload"))();FreeLibrary(plugin);
    FreeLibrary(stub);
    puts("PASS SDK host, seat, foot, fault, volume, hotkeys, HUD expiry, shuffle, fallback, reload");
}
