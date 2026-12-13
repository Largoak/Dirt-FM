#pragma once
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>
#include <cstdio>
#include <cmath>

namespace radio {
namespace fs = std::filesystem;
constexpr int local = 5;
constexpr unsigned rate = 48000;
struct Station { std::string name; std::array<std::string,2> urls; };
using Dial = std::array<Station,6>;
Dial config(const fs::path& file);
struct URL { std::wstring host, path; unsigned short port; };
URL parse(const std::string&);
std::string utf8(std::wstring_view);
std::string display(std::string, size_t limit=86);
std::string titleFrom(const std::string&);
struct Icy {
    unsigned interval, left, remaining=0;
    std::string block;
    explicit Icy(unsigned n):interval(n),left(n) {}
    template<class Bytes,class Title>
    void feed(const uint8_t* p, unsigned n, Bytes audio, Title title) {
        if(!interval){audio(p,n); return;}
        while(n){
            if(left){
                unsigned k=std::min(left,n); audio(p,k); left-=k; n-=k; p+=k;
            } else if(!remaining){
                remaining=unsigned(*p++)*16; --n; block.clear();
                if(!remaining) left=interval;
            } else {
                unsigned k=std::min(remaining,n);
                block.append(reinterpret_cast<const char*>(p),k);
                remaining-=k; n-=k; p+=k;
                if(!remaining){left=interval; auto t=titleFrom(block); if(!t.empty()) title(t);}
            }
        }
    }
};
struct Stats {
    unsigned http=0, meta=0, bytes=0, frames=0, changes=0;
    float peak=0;
    std::string title, reason;
};
using Run = std::function<bool()>;
using Sink = std::function<bool(const float*,unsigned)>;
using Text = std::function<void(const std::string&)>;
void live(const std::string& url,const Run& run,const Sink& send,const Text& onTitle,Stats& stats);
bool localFile(const fs::path& file,const Run& run,const Sink& send);
struct Mp3 {
    struct State;
    std::unique_ptr<State> state;
    Mp3();
    ~Mp3();
    bool feed(const uint8_t*,size_t,const Sink&);
};
struct Control {
    std::atomic<bool> stop=false;
    std::atomic<int> choice=0, target=-1, volume=35;
    std::atomic<ULONGLONG> heartbeat=0;
    int desired() const {
        const auto last=heartbeat.load();
        return stop || GetTickCount64()>last+2200 ? -1 : target.load();
    }
};
struct Player {
    struct State;
    std::unique_ptr<State> state;
    Player();
    ~Player();
    bool open(Control&,int station);
    bool push(const float*,unsigned,const Run&);
    void close();
};
struct Notice { int channel=-1; char name[40]{}, info[96]{}; };
struct Mail {
    SRWLOCK lock=SRWLOCK_INIT;
    Notice value{};
    unsigned serial=0;
    void post(int channel,const std::string& name,const std::string& info) {
        Notice n{channel};
        snprintf(n.name,sizeof n.name,"%s",name.c_str());
        snprintf(n.info,sizeof n.info,"%s",info.c_str());
        AcquireSRWLockExclusive(&lock);
        value=n; ++serial;
        ReleaseSRWLockExclusive(&lock);
    }
    bool poll(unsigned& last,Notice& out) {
        if(!TryAcquireSRWLockShared(&lock))return false;
        bool fresh=last!=serial;
        if(fresh){last=serial; out=value;}
        ReleaseSRWLockShared(&lock);
        return fresh;
    }
};
std::vector<fs::path> music(const fs::path&,const fs::path&);
void work(Control&, Mail&, HMODULE);
}
