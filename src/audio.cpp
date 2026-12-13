#include "mixer.hpp"
#include <cstring>
#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"
#define MA_NO_ENGINE
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_GENERATION
#define MA_NO_ENCODING
#define MA_ENABLE_ONLY_SPECIFIC_BACKENDS
#define MA_ENABLE_WASAPI
#define MA_ENABLE_WINMM
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#undef STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

namespace radio {
struct Mp3::State {
    ma_dr_mp3dec mp3{};
    ma_data_converter converter{};
    int hz{},ch{};
    std::vector<uint8_t> buffer;
    State(){ma_dr_mp3dec_init(&mp3);buffer.reserve(20480);}
    void clear(){if(hz)ma_data_converter_uninit(&converter,nullptr);hz=0;}
    ~State(){clear();}
    void change(int count,int frequency) {
        if(hz==frequency && ch==count)return;
        clear();
        auto config=ma_data_converter_config_init(ma_format_s16,ma_format_f32,count,2,frequency,rate);
        if(ma_data_converter_init(&config,nullptr,&converter)!=MA_SUCCESS)
            throw std::runtime_error("Unsupported stream format");
        ch=count;hz=frequency;
    }
};
Mp3::Mp3():state(std::make_unique<State>()){}
Mp3::~Mp3()=default;
bool Mp3::feed(const uint8_t* bytes,size_t n,const Sink& send){
    auto& s=*state;
    auto& buf=s.buffer;
    buf.insert(buf.end(),bytes,bytes+n);
    size_t pos=0;
    while(buf.size()-pos>=8192){
        ma_dr_mp3dec_frame_info info{};
        ma_int16 decoded[MA_DR_MP3_MAX_SAMPLES_PER_FRAME]{};
        int frames=ma_dr_mp3dec_decode_frame(&s.mp3,buf.data()+pos,int(buf.size()-pos),decoded,&info);
        if(info.frame_bytes<=0){++pos; continue;}
        pos+=size_t(info.frame_bytes);
        if(frames<=0||info.layer!=3||info.channels<1||info.channels>2||info.sample_rate<8000)continue;
        s.change(info.channels,info.sample_rate);
        float out[2*7168];
        ma_uint64 input=frames,output=7168;
        if(ma_data_converter_process_pcm_frames(&s.converter,decoded,&input,out,&output)!=MA_SUCCESS || input!=frames)
            throw std::runtime_error("Stream resampling failed");
        if(output&&!send(out,unsigned(output)))return false;
    }
    buf.erase(buf.begin(),buf.begin()+pos);
    return true;
}
bool localFile(const fs::path& file,const Run& run,const Sink& send){
    auto conf=ma_decoder_config_init(ma_format_f32,2,rate);
    ma_decoder d{};
    if(ma_decoder_init_file_w(file.c_str(),&conf,&d)!=MA_SUCCESS)return false;
    struct Done {ma_decoder* d; ~Done(){ma_decoder_uninit(d);}} done{&d};
    bool heard=false;
    float pcm[2048*2];
    while(run()){
        ma_uint64 n=0;
        auto result=ma_decoder_read_pcm_frames(&d,pcm,2048,&n);
        if(n){
            heard=true;
            if(!send(pcm,unsigned(n)))break;
        }
        if(!n||result!=MA_SUCCESS)break;
    }
    return heard;
}

struct Player::State : Mixer {
    ma_device device{};
    bool opened{};
    static void callback(ma_device* d,void* out,const void*,ma_uint32 frames) noexcept {
        __try {static_cast<State*>(d->pUserData)->render(static_cast<float*>(out),frames);}
        __except(EXCEPTION_EXECUTE_HANDLER){memset(out,0,frames*2*sizeof(float));}
    }
};
Player::Player():state(std::make_unique<State>()){}
Player::~Player(){close();}
bool Player::open(Control& ctrl,int station){
    close();
    auto& s=*state;
    s.reset(ctrl,station);
    auto cfg=ma_device_config_init(ma_device_type_playback);
    cfg.playback.format=ma_format_f32;cfg.playback.channels=2;cfg.sampleRate=rate;
    cfg.dataCallback=State::callback;cfg.pUserData=&s;
    cfg.periodSizeInMilliseconds=15;
    cfg.wasapi.noAutoConvertSRC=MA_FALSE;
    if(ma_device_init(nullptr,&cfg,&s.device)!=MA_SUCCESS)return false;
    s.opened=true;s.lastRender=GetTickCount64();
    if(ma_device_start(&s.device)!=MA_SUCCESS){close();return false;}
    return true;
}
bool Player::push(const float* in,unsigned frames,const Run& run){
    auto& s=*state;
    while(frames&&run()){
        unsigned w=s.write.load(std::memory_order_relaxed);
        unsigned used=w-s.read.load(std::memory_order_acquire);
        if(GetTickCount64()-s.lastRender.load()>3000)throw std::runtime_error("Audio output stalled");
        // Reserve a full second for radio jitter and a shorter queue for local titles.
        if(used>=(s.channel==local?rate/3:rate*2)){Sleep(8);continue;}
        unsigned count=std::min({frames,State::cap-used,State::cap-(w&State::mask)});
        memcpy(s.pcm.data()+2*(w&State::mask),in,count*2*sizeof(float));
        s.write.store(w+count,std::memory_order_release);
        in+=count*2;frames-=count;
    }
    return frames==0;
}
void Player::close(){
    auto& s=*state;
    if(!s.opened)return;
    s.fading=true;
    for(int i=0;i<44&&!s.silent;++i)Sleep(5);
    ma_device_uninit(&s.device);s.opened=false;
}
}
