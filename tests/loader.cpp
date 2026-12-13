// Real v4 package discovery, manifest parser and key parser. No game executable.
#include <windows.h>
#include "mod_dirs.h"
#include "kit.h"
#include "mod_config.h"
#include "ml_api.h"
#include <cstdio>
#include <cstdarg>
#include <map>
namespace fs=std::filesystem;
static bool tick=false;
namespace ml {
void Declare(const std::string& id,const std::vector<std::string>& events) {
    if(id=="cab_radio" && events==std::vector<std::string>{"tick","frame"})tick=true;
}
}
static void logger(const char* msg,...){
    va_list v;va_start(v,msg);vprintf(msg,v);va_end(v);puts("");
}
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 1;
    auto game=fs::absolute(argv[1]);
    if(!fs::exists(game/"fixture-only")||!fs::exists(game/"mods/cab_radio.zip"))return 2;
    auto profile=game/"appdata";
    fs::create_directories(profile);
    SetEnvironmentVariableW(L"APPDATA",profile.c_str());
    cfg::ReadOptions(game);
    mods::Prepare(game,"4.0.0",logger);
    if(mods::Dirs().size()!=1 || mods::Dirs()[0].filename()!="cab_radio")return 3;
    std::map<std::string,std::string> files;
    kit::LoadMods(game,files,logger);
    cfg::Init(game.c_str(),logger);
    if(!tick || !fs::exists(game/"mod_configs/cab_radio.ini"))return 4;
    for(auto [name,vk]:std::map<std::string,int>{{"toggle_radio",'8'},{"previous_station",'7'},
      {"next_station",'9'},{"volume_down",VK_OEM_4},{"volume_up",VK_OEM_6}}){
        auto key=cfg::Key("cab_radio",name.c_str());
        if(key.n!=1||key.k[0].vk!=vk||key.k[0].mods)return 5;
    }
    puts("PASS v4.0.0 archive discovery, manifest, ML_TICK and ML_FRAME declarations, INI generation and five key mappings");
}
