#pragma once
#include "media.hpp"
#include "folders.hpp"
#include <sstream>
#include <fstream>
#include <filesystem>
#include <codecvt>
#include <locale>

inline wstring folder(REFKNOWNFOLDERID id){
    PWSTR p=nullptr;
    if(FAILED(SHGetKnownFolderPath(id,KF_FLAG_DEFAULT,nullptr,&p))) return {};
    wstring r(p); CoTaskMemFree(p); return r;
}
inline wstring leaf(const wstring &path){
    return path.substr(path.find_last_of(L"/\\")+1);
}
struct History {
    bool enabled=true;
    vector<Options> recent;
    vector<Folders> albums;
    wstring file;
    void read() {
        auto base=folder(FOLDERID_LocalAppData); if(base.empty())return;
        auto dir=join(base,L"FrameLeaf");
        CreateDirectoryW(dir.c_str(),nullptr);
        file=join(dir,L"recent.txt");
        std::wifstream in{std::filesystem::path(file)};
        in.imbue(std::locale(std::locale::classic(),new std::codecvt_utf8_utf16<wchar_t>));
        wstring s;
        if(!std::getline(in,s)) return;
        enabled=s==L"on";
        if(!enabled)return;
        for(int i=0;i<5;i++){
            Options o;
            if(!std::getline(in,o.path) || !std::getline(in,s))break;
            if(o.path.size()<3 || o.path[1]!=L':' || o.path[2]!=L'\\')continue;
            std::wistringstream line(s);
            if(!(line>>o.count>>o.from>>o.to>>o.fingerprint) || o.count<1 || o.count>limit ||
               o.from<0 || (o.to && o.to<=o.from))continue;
            Tick t;
            while(o.chosen.size()<size_t(o.count) && line>>t)o.chosen.push_back(t);
            Folders f;
            line.clear(); wchar_t marker=0;line>>marker;
            if(marker!=L'F'||!f.load(line)||f.ids.size()>size_t(o.count)) f.reset(0);
            recent.push_back(o);
            albums.push_back(f);
        }
    }
    bool write(){
        if(file.empty()) return false;
        if(!enabled){recent.clear();albums.clear();}
        std::wofstream out{std::filesystem::path(file+L".tmp"),std::ios::trunc};
        out.imbue(std::locale(std::locale::classic(),new std::codecvt_utf8_utf16<wchar_t>));
        out<<(enabled?L"on":L"off")<<L'\n';
        for(size_t i=0;i<recent.size();i++){
            const auto& o=recent[i];
            out<<o.path<<L'\n'<<o.count<<L' '<<o.from<<L' '<<o.to<<L' '<<o.fingerprint;
            for(auto t:o.chosen) out<<L' '<<t;
            out<<L" F ";albums[i].save(out);out<<L'\n';
        }
        out.close();return bool(out)&&MoveFileExW((file+L".tmp").c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    }
    bool remember(const Gallery& g,const Folders& f){
        if(!enabled||g.frames.empty())return true;
        auto o=g.opts;
        o.chosen.clear();
        for(auto& f:g.frames)if(f.picked)o.chosen.push_back(f.time);
        for(int i=int(recent.size())-1;i>=0;--i){
            auto& a=recent[i];
            if(a.path==o.path && a.from==o.from && a.to==o.to && a.count==o.count){
                recent.erase(recent.begin()+i);albums.erase(albums.begin()+i);
            }
        }
        recent.insert(recent.begin(),o);albums.insert(albums.begin(),f);
        if(recent.size()>5){recent.resize(5);albums.resize(5);}
        return write();
    }
};
