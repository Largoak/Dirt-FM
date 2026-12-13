// Deterministic worker failure injection. No real API, network or output device.
#include "core.hpp"
#include <thread>
namespace radio {
static std::atomic<int> calls=0;
static std::atomic<unsigned> opens=0,closes=0;
static std::array<ULONGLONG,5> when{};
static Dial expected;
struct Player::State {bool open=false;};
Player::Player():state(std::make_unique<State>()){}
Player::~Player(){close();}
bool Player::open(Control&,int station){
    if(station!=0||state->open)abort();
    ++opens;state->open=true;return true;
}
void Player::close(){if(state->open){state->open=false;++closes;}}
bool Player::push(const float*,unsigned,const Run& run){return run();}
bool localFile(const fs::path&,const Run&,const Sink&){abort();}
void live(const std::string& url,const Run& run,const Sink& sink,const Text& song,Stats& stats){
    int i=calls.load();
    if(i>4||url!=expected[0].urls[i%2])abort();
    when[i]=GetTickCount64();
    ++calls;
    if(i==0){song("Test artist");stats.frames=rate*21;stats.reason="Simulated connection drop";return;}
    if(i==1||i==2){stats.reason="Simulated outage";return;}
    // Hold the recovered stream open until cancellation.
    float silence[4]{};
    if(!sink(silence,2))return;
    song("Recovered stream");
    while(run())Sleep(5);
}
}
using namespace radio;
int main(){
    expected=config("stations.toml");
    Control c;Mail box;Notice note;unsigned serial=0;
    c.heartbeat=GetTickCount64();
    std::thread worker([&]{work(c,box,nullptr);});
    Sleep(150);if(calls)abort();
    c.target=0;
    auto start=GetTickCount64();
    bool recovered=false;
    while(GetTickCount64()-start<5000){
        c.heartbeat=GetTickCount64();
        if(box.poll(serial,note)&&std::string(note.info)=="Recovered stream"){recovered=true;break;}
        Sleep(5);
    }
    c.stop=true;worker.join();
    if(!recovered||calls!=4||when[2]-when[1]<1850||opens!=4||closes!=4)return 1;
    puts("PASS injected mid-song drop, dual outage, retry backoff, recovered audio path and clean cancellation");
}
