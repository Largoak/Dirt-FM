#include "core.hpp"
#include <future>
#include <set>
using namespace radio;
int wmain(int argc,wchar_t** argv){
    if(argc!=2){puts("Usage: stream_test.exe stations.toml");return 2;}
    try{
        auto lineup=config(argv[1]);
        std::set<std::string> tested;
        std::vector<std::future<Stats>> jobs;
        for(int i=0;i<local;i++)for(auto address:lineup[i].urls){
            if(!tested.insert(address).second)throw std::runtime_error("Duplicate default stream");
            jobs.push_back(std::async(std::launch::async,[address](){
                Stats s;
                ULONGLONG begin=GetTickCount64();
                live(address,[&](){return GetTickCount64()-begin<20000;},
                  [&](const float*,unsigned){return s.frames<rate*4;},[](auto&){},s);
                return s;
            }));
        }
        int index=0,fail=0;
        for(auto& j:jobs){
            auto s=j.get();
            bool pass=s.http==200 && s.frames>=rate*4 && std::isfinite(s.peak) && s.peak>0.0001f;
            if(!pass)++fail;
            const auto& row=lineup[index/2];
            printf("%s %s %s | HTTP %u, %u bytes, %.2fs PCM, peak %.4f, ICY %u (%u title updates) %s\n",
                pass?"PASS":"FAIL",row.name.c_str(),row.urls[index%2].c_str(),s.http,s.bytes,
                double(s.frames)/rate,s.peak,s.meta,s.changes,s.reason.c_str());
            ++index;
        }
        printf("%d/%d direct MP3 endpoints passed.\n",index-fail,index);
        return fail?1:0;
    }catch(const std::exception& e){fprintf(stderr,"%s\n",e.what());return 2;}
}
