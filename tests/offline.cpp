#include "mixer.hpp"
#include <cstdio>
#include <set>
using namespace radio;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);return 1;}}while(false)
int wmain(int argc,wchar_t** argv){
    CHECK(argc==2);
    fs::path dir(argv[1]);
    auto dial=config("mod/stations.toml");
    CHECK(dial[local].name=="Custom Music");
    for(const char* fail:{"http://insecure/","https://user:pass@host/song","file:///test","https://host/path\r\nheader:","https://host/name#frag"}){
        bool rejected=false;try{parse(fail);}catch(...){rejected=true;}CHECK(rejected);
    }
    CHECK(parse("https://example.test:8443/radio?x=1").path==L"/radio?x=1");
    bool rejected=false;try{config(dir/"bad.toml");}catch(...){rejected=true;}CHECK(rejected);
    std::string block="StreamTitle='The Band - It's Alive';StreamUrl='ignored';";
    block.resize((block.size()+15)/16*16,'\0');
    std::string raw="abcde"+std::string(1,char(block.size()/16))+block+"fghij"+std::string(1,0)+"klmno";
    for(unsigned step=1;step<=raw.size();++step){
        std::string pcm,title;Icy icy(5);
        for(unsigned i=0;i<raw.size();i+=step)icy.feed((const uint8_t*)raw.data()+i,
            std::min(step,unsigned(raw.size()-i)),[&](auto p,unsigned n){pcm.append((const char*)p,n);},
            [&](const std::string& s){title=s;});
        CHECK(pcm=="abcdefghijklmno" && title=="The Band - It's Alive");
    }
    CHECK(titleFrom("StreamTitle='';").empty());
    CHECK(titleFrom("StreamTitle='no end").empty());
    CHECK(titleFrom("StreamTitle='Jos\xe9';")=="Jos\xc3\xa9");
    CHECK(display(std::string(50,'x'),32).size()==32);
    puts("PASS URL policy, malformed config, every ICY fragment size, apostrophes, empty metadata and legacy encoding");
    auto files=music(dir/"songs",dir/"empty");
    CHECK(files.size()==4);
    for(auto& f:files){
        float peak=0;
        unsigned frames=0;
        bool ok=localFile(f,[]{return true;},[&](const float* p,unsigned n){
            frames+=n;
            for(unsigned i=0;i<n*2;i++)peak=std::max(std::abs(p[i]),peak);
            return true;
        });
        printf("%s -> %u frames, peak %.4f\n",utf8(f.extension().wstring()).c_str(),frames,peak);
        CHECK(ok&&frames>45000&&frames<51500&&peak>0.04f&&peak<0.75f);
    }
    CHECK(!localFile(dir/"broken.mp3",[]{return true;},[](auto,unsigned){return true;}));
    Control c;c.target=0;c.heartbeat=GetTickCount64();CHECK(c.desired()==0);
    c.heartbeat=GetTickCount64()-2300;CHECK(c.desired()==-1);
    auto bus=std::make_unique<Mixer>();
    c.heartbeat=GetTickCount64();c.volume=35;c.target=local;bus->reset(c,local);
    std::fill(bus->pcm.begin(),bus->pcm.end(),1.f);
    bus->read=UINT_MAX-12000u;bus->write=bus->read.load()+60000u;
    std::vector<float> captured(2*rate);
    bus->render(captured.data(),rate/2);
    CHECK(captured[0]>0&&captured[0]<0.001f&&std::abs(captured[40000]-.35f)<.001f);
    for(unsigned i=1;i<rate;++i)CHECK(captured[i]>=captured[i-1]-.0001f);
    c.target=-1;bus->render(captured.data(),rate/3);
    CHECK(captured[0]>.34f&&captured[20000]==0&&bus->silent);
    auto cursor=bus->read.load();
    bus->render(captured.data(),rate/4);CHECK(bus->read==cursor);
    c.target=local;c.volume=100;std::fill(bus->pcm.begin(),bus->pcm.end(),1.8f);
    bus->render(captured.data(),rate/2);
    CHECK(captured[0]<.001f&&captured[40000]==1&&bus->read!=cursor);
    c.target=0;bus->reset(c,0);bus->write=rate-1;
    bus->render(captured.data(),128);CHECK(bus->read==0&&bus->silent);
    bus->write=rate;bus->render(captured.data(),128);CHECK(bus->read==128);
    puts("PASS PCM fade, local pause cursor, resume, gain limits, wraparound and radio prebuffer");
    Mail box;Notice note;unsigned count=0;
    box.post(2,"Pop","Artist - Song");
    CHECK(box.poll(count,note)&&note.channel==2&&!box.poll(count,note));
    puts("PASS all local formats, mono/stereo resampling, corrupt media, stale tick cutoff, event deduplication");
}
