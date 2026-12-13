#include "core.hpp"
#include <winhttp.h>
#include <fstream>
#include "toml.hpp"

namespace radio {
std::string utf8(std::wstring_view w){
    if(w.empty()) return {};
    int n=WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),nullptr,0,nullptr,nullptr);
    std::string text(n,0);
    if(n) WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),text.data(),n,nullptr,nullptr);
    return text;
}
std::string display(std::string s,size_t limit){
    if(s.empty())return {};
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0)){
        std::wstring w(s.size(),0);
        int n=MultiByteToWideChar(1252,0,s.data(),int(s.size()),w.data(),int(w.size()));
        w.resize(n);s=utf8(w);
    }
    for(char& c:s) if((unsigned char)c<32||c==127)c=' ';
    while(!s.empty()&&s.back()==' ')s.pop_back();
    if(s.size()>limit){
        size_t n=limit-3;
        while(n && (s[n]&0xc0)==0x80)--n;
        s.resize(n);s+="...";
    }
    return s;
}
std::string titleFrom(const std::string& block) {
    std::string folded=block;
    for(char& c:folded) if(c>='A'&&c<='Z') c+=32;
    auto i=folded.find("streamtitle=");
    if(i==std::string::npos)return {};
    i+=12;
    if(i>=block.size()||(block[i]!='\'' && block[i]!='"'))return {};
    auto end=block.find(std::string(1,block[i])+";",i+1);
    if(end==std::string::npos) return {};
    return display(block.substr(i+1,end-i-1));
}
URL parse(const std::string& s){
    if(!s.starts_with("https://") || s.size()>2048 || s.find_first_of("#\\")!=s.npos ||
        std::any_of(s.begin(),s.end(),[](uint8_t c){return c<33||c>126;}))
        throw std::runtime_error("Expected a direct HTTPS stream");
    std::wstring w(s.begin(),s.end());
    URL_COMPONENTS c{};c.dwStructSize=sizeof c;
    c.dwHostNameLength=c.dwUserNameLength=c.dwPasswordLength=c.dwUrlPathLength=c.dwExtraInfoLength=DWORD(-1);
    if(!WinHttpCrackUrl(w.c_str(),0,0,&c)||c.nScheme!=INTERNET_SCHEME_HTTPS||!c.dwHostNameLength||
       c.dwUserNameLength||c.dwPasswordLength||!c.dwUrlPathLength||c.lpszUrlPath[0]!='/')
        throw std::runtime_error("Invalid stream URL");
    return {{c.lpszHostName,c.dwHostNameLength},std::wstring(c.lpszUrlPath),c.nPort};
}
Dial config(const fs::path& p){
    std::error_code ec;
    if(fs::file_size(p,ec)>65536||ec)throw std::runtime_error("Missing or oversized stations.toml");
    std::ifstream f(p,std::ios::binary);std::string text((std::istreambuf_iterator<char>(f)),{});
    auto cfg=toml::parse(text);
    auto rows=cfg["station"].as_array();
    if(!rows||rows->size()!=6||cfg.size()!=1)throw std::runtime_error("Need six station entries");
    Dial dial{};
    for(int i=0;i<=local;++i){
        auto row=rows->get_as<toml::table>(i);
        if(!row)throw std::runtime_error("Expected station table");
        auto& item=dial[i];
        item.name=display((*row)["name"].value_or(std::string{}),32);
        if(item.name.empty())throw std::runtime_error("Missing station name");
        if(i==local){
            if(!(*row)["local"].value_or(false)||row->size()!=2)throw std::runtime_error("Station six must be local");
        } else {
            item.urls[0]=(*row)["url"].value_or(std::string{});
            item.urls[1]=(*row)["fallback"].value_or(std::string{});
            if(row->size()!=3 || item.urls[0]==item.urls[1])throw std::runtime_error("Need two different stream URLs");
            for(auto& url:item.urls)parse(url);
        }
    }
    return dial;
}
}
