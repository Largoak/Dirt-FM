#include "core.hpp"
#include <random>
#include <cwctype>

namespace radio {
static fs::path pathOf(HMODULE module) {
    std::wstring path(32768,L'\0');
    DWORD len=GetModuleFileNameW(module,path.data(),DWORD(path.size()));
    if(!len||len==path.size())throw std::runtime_error("Cannot find module");
    path.resize(len);
    return fs::path(path).parent_path();
}
static bool plain(const fs::path& path,bool directory) {
    DWORD a=GetFileAttributesW(path.c_str());
    return a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_REPARSE_POINT) &&
           bool(a&FILE_ATTRIBUTE_DIRECTORY)==directory;
}
static fs::path installed(HMODULE mod,const fs::path& game){
    auto self=pathOf(mod);
    if(plain(self/"stations.toml",false))return self;
    // Developer hot reload can relocate the DLL to mods/.cache/hot.
    auto loose=game/"mods"/"cab_radio";
    if(plain(loose/"stations.toml",false))return loose;
    return game/"mods"/".unpacked"/"cab_radio"/"mods"/"cab_radio";
}
std::vector<fs::path> music(const fs::path& packaged,const fs::path& user){
    std::vector<fs::path> list;
    for(auto& dir:{packaged,user}){
        if(!plain(dir,true))continue;
        std::error_code ec;
        for(fs::directory_iterator it(dir,fs::directory_options::skip_permission_denied,ec),end;
            !ec&&it!=end&&list.size()<20000;it.increment(ec)){
            auto file=it->path();
            auto ext=file.extension().wstring();
            for(auto& c:ext)c=std::towlower(c);
            if((ext==L".mp3"||ext==L".wav"||ext==L".ogg"||ext==L".flac")&&plain(file,false))list.push_back(file);
        }
    }
    return list;
}
static bool waitFor(unsigned ms,const Run& run){
    while(ms&&run()){
        auto amount=std::min(ms,25u);
        Sleep(amount);ms-=amount;
    }
    return run();
}
static void shuffle(Control& c,Player& p,const fs::path& root,const fs::path& user,const Text& notify){
    std::mt19937 rng(unsigned(GetTickCount64() ^ GetCurrentProcessId()));
    fs::path previous;
    auto current=[&]{return !c.stop&&c.choice==local&&c.heartbeat.load()+2200>=GetTickCount64();};
    // Keep the decoder cursor and queued PCM intact while walking or switched off.
    auto playing=[&]{
        while(current() && c.desired()!=local)Sleep(20);
        return current();
    };
    while(playing()){
        auto files=music(root/"custom_music",user/"custom_music");
        std::shuffle(files.begin(),files.end(),rng);
        if(files.size()>1&&files.front()==previous)std::swap(files.front(),files.back());
        bool any=false;
        for(auto& file:files){
            if(!playing())return;
            bool started=false;
            bool ok=localFile(file,playing,[&](const float* pcm,unsigned n){
                if(!started){started=true;previous=file;notify(display(utf8(file.stem().wstring())));}
                return p.push(pcm,n,playing);
            });
            any=any||ok;
        }
        if(!any){
            notify(files.empty()?"Add songs to custom_music":"No playable files in custom_music");
            if(!waitFor(4000,current))return;
        }
    }
}
void work(Control& c,Mail& mail,HMODULE self){
    auto game=pathOf(nullptr);
    auto root=installed(self,game);
    auto user=game/"mod_configs"/"cab_radio";
    std::error_code ec;
    fs::create_directories(user/"custom_music",ec);
    auto copyReadme=user/"custom_music"/"README.txt";
    if(!fs::exists(copyReadme,ec))fs::copy_file(root/"custom_music"/"README.txt",copyReadme,ec);
    Player output;
    while(!c.stop){
        int station=c.desired();
        if(station<0){Sleep(24);continue;}
        auto run=[&]{return c.desired()==station;};
        Dial dial;
        try{
            auto custom=user/"stations.toml";
            dial=config(plain(custom,false)?custom:root/"stations.toml");
        }catch(...){
            mail.post(station,"Radio setup","Check stations.toml and try again");
            waitFor(5000,run);continue;
        }
        const auto& name=dial[station].name;
        std::string last;
        auto notify=[&](const std::string& text){
            if(!c.stop&&c.choice==station&&text!=last){
                last=text;
                mail.post(station,name,text);
            }
        };
        unsigned attempt=0;
        while(run()){
            if(!output.open(c,station)){
                notify("No playback device. Retrying...");
                waitFor(4000,run);continue;
            }
            if(station==local){
                try{shuffle(c,output,root,user,notify);}
                catch(...){notify("Check audio output and custom_music");waitFor(3000,run);}
                output.close();break;
            }
            unsigned mirror=attempt%2;
            if(attempt<2)notify(mirror?"Tuning backup...":"Tuning live...");
            Stats stats;
            bool started=false;
            live(dial[station].urls[mirror],run,[&](const float* samples,unsigned frames){
                if(!started){
                    started=true;
                    if(stats.title.empty())notify(mirror?"Live  /  Backup":"Live radio");
                }
                return output.push(samples,frames,run);
            },notify,stats);
            output.close();
            if(!run())break;
            if(stats.frames>=rate*20)attempt=mirror;
            ++attempt;
            if(attempt%2==0){
                notify("Signal lost. Retrying...");
                unsigned backoff=std::min(30u,2u<<std::min(attempt/2-1,4u));
                if(!waitFor(backoff*1000,run))break;
            }
        }
    }
}
}
