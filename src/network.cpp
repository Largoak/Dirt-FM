#include "core.hpp"
#include <winhttp.h>
#include <charconv>
#include <cstring>

namespace radio {
namespace {
struct Http {
    HINTERNET handle;
    explicit Http(HINTERNET h):handle(h){if(!h)throw std::runtime_error("WinHTTP error "+std::to_string(GetLastError()));}
    ~Http(){close();}
    void close(){if(handle)WinHttpCloseHandle(handle);handle=nullptr;}
    Http(const Http&)=delete;
};
struct Event {
    HANDLE h=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    Event(){if(!h) throw std::runtime_error("Event creation failed");}
    ~Event(){CloseHandle(h);}
};
// Each request has one outstanding operation. Keep its buffers alive through
// HANDLE_CLOSING, including when a new station cancels an incomplete read.
struct Pending {
    Event ready, closed;
    DWORD count{},error{};
    uint8_t bytes[8192]{};
    static void CALLBACK status(HINTERNET,DWORD_PTR ctx,DWORD kind,void* data,DWORD size) noexcept {
        if(!ctx)return;
        auto* p=reinterpret_cast<Pending*>(ctx);
        switch(kind){
        case WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING:SetEvent(p->closed.h);return;
        case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR:
            p->error=static_cast<WINHTTP_ASYNC_RESULT*>(data)->dwError;break;
        case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:p->count=size;break;
        case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE:
        case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE:break;
        default:return;
        }
        SetEvent(p->ready.h);
    }
    void wait(BOOL started,const Run& run) {
        if(!started)throw std::runtime_error("WinHTTP error "+std::to_string(GetLastError()));
        const auto deadline=GetTickCount64()+9500;
        while(WaitForSingleObject(ready.h,25)!=WAIT_OBJECT_0){
            if(!run())throw std::runtime_error("Cancelled");
            if(GetTickCount64()>=deadline)throw std::runtime_error("Stream timeout");
        }
        if(error)throw std::runtime_error("Network error "+std::to_string(error));
    }
};
struct Drain {
    Http& req;
    Pending& signal;
    ~Drain(){
        req.close();
        WaitForSingleObject(signal.closed.h,INFINITE);
    }
};
std::wstring header(HINTERNET req,DWORD kind,const wchar_t* name=nullptr){
    wchar_t text[384]={}; DWORD size=sizeof text;
    if(!WinHttpQueryHeaders(req,kind,name,text,&size,WINHTTP_NO_HEADER_INDEX))return {};
    return text;
}
}
void live(const std::string& address,const Run& run,const Sink& send,const Text& onTitle,Stats& stats){
    try{
        URL url=parse(address);
        if(!run())return;
        Http session(WinHttpOpen(L"DirtFM/1.0",WINHTTP_ACCESS_TYPE_NO_PROXY,
                     WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,WINHTTP_FLAG_ASYNC));
        if(!WinHttpSetTimeouts(session.handle,4000,5000,5000,7000))throw std::runtime_error("Network timeouts unavailable");
        Http host(WinHttpConnect(session.handle,url.host.c_str(),url.port,0));
        Pending pending;
        Http req(WinHttpOpenRequest(host.handle,L"GET",url.path.c_str(),nullptr,
                 WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE));
        auto h=req.handle;
        DWORD disable=WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_REDIRECTS;
        DWORD_PTR context=reinterpret_cast<DWORD_PTR>(&pending);
        if(!WinHttpSetOption(h,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof disable)||
           !WinHttpSetOption(h,WINHTTP_OPTION_CONTEXT_VALUE,&context,sizeof context)||
           WinHttpSetStatusCallback(h,Pending::status,WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS |
                WINHTTP_CALLBACK_FLAG_HANDLES,0)==WINHTTP_INVALID_STATUS_CALLBACK)
            throw std::runtime_error("Could not secure request");
        Drain close{req,pending};
        pending.wait(WinHttpSendRequest(h,L"Icy-MetaData: 1\r\nAccept: audio/mpeg\r\n",DWORD(-1),
                     WINHTTP_NO_REQUEST_DATA,0,0,context),run);
        pending.wait(WinHttpReceiveResponse(h,nullptr),run);
        stats.http=wcstoul(header(h,WINHTTP_QUERY_STATUS_CODE).c_str(),nullptr,10);
        if(stats.http!=200)throw std::runtime_error("HTTP "+std::to_string(stats.http));
        auto type=header(h,WINHTTP_QUERY_CONTENT_TYPE);
        if(_wcsnicmp(type.c_str(),L"audio/mpeg",10)&&_wcsnicmp(type.c_str(),L"audio/mp3",9))
            throw std::runtime_error("Expected MP3 audio");
        stats.meta=wcstoul(header(h,WINHTTP_QUERY_CUSTOM,L"icy-metaint").c_str(),nullptr,10);
        if(stats.meta>16*1024*1024)throw std::runtime_error("Invalid ICY interval");
        Icy icy(stats.meta);
        Mp3 decoder;
        unsigned withoutAudio=0;
        bool more=true;
        while(more&&run()){
            pending.count=0;
            pending.wait(WinHttpReadData(h,pending.bytes,sizeof pending.bytes,nullptr),run);
            if(!pending.count)throw std::runtime_error("End of stream");
            if(!run())break;
            stats.bytes+=pending.count;
            withoutAudio+=pending.count;
            icy.feed(pending.bytes,pending.count,[&](const uint8_t* data,unsigned n){
                if(!more)return;
                more=decoder.feed(data,n,[&](const float* pcm,unsigned frames){
                    withoutAudio=0;
                    stats.frames+=frames;
                    for(unsigned k=0;k<2*frames;++k)stats.peak=std::max(stats.peak,std::abs(pcm[k]));
                    return send(pcm,frames);
                });
            },[&](const std::string& title){
                if(stats.title!=title){stats.title=title;++stats.changes;onTitle(title);}
            });
            if(withoutAudio>128*1024)throw std::runtime_error("No decodable MP3 frames");
        }
    }catch(const std::exception& e){stats.reason=e.what();}
}
}
