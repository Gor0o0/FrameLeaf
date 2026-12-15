#pragma once
namespace fs=std::filesystem;
struct Library {
    wstring root;
    vector<Project> items;
    bool warning=false;
    static std::locale utf(){return std::locale(std::locale::classic(),new std::codecvt_utf8_utf16<wchar_t>);}
    void read(){
        items.clear();warning=false;
        if(root.empty()){warning=true;return;}
        std::error_code ec;
        fs::create_directories(root,ec);
        if(ec){warning=true;return;}
        vector<std::pair<fs::file_time_type,Project>> entries;
        for(fs::directory_iterator it(root,ec),end;!ec&&it!=end;it.increment(ec)){
            auto path=it->path();
            if(path.extension()!=L".flp")continue;
            try{
                std::wifstream in(path);in.imbue(utf());Project p;
                if(!p.load(in)){warning=true;continue;}
                p.id=path.filename().wstring();
                WIN32_FILE_ATTRIBUTE_DATA attr{};FILETIME local{};SYSTEMTIME t{};
                if(GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&attr)&&FileTimeToLocalFileTime(&attr.ftLastWriteTime,&local)&&FileTimeToSystemTime(&local,&t)){
                    wchar_t buf[40];std::swprintf(buf,40,L"%02d.%02d.%04d   %02d:%02d",int(t.wDay),int(t.wMonth),int(t.wYear),int(t.wHour),int(t.wMinute));p.date=buf;
                }
                entries.emplace_back(it->last_write_time(),std::move(p));
            }catch(...){warning=true;}
        }
        if(ec)warning=true;
        std::sort(entries.begin(),entries.end(),[](auto& a,auto& b){return a.first>b.first;});
        for(auto& pair:entries)items.push_back(std::move(pair.second));
    }
    bool put(Project& p){
        if(root.empty())return false;
        bool fresh=p.id.empty();
        FILETIME ft;GetSystemTimeAsFileTime(&ft);
        static unsigned sequence=0;
        auto key=to_wstring(ft.dwHighDateTime)+L"-"+to_wstring(ft.dwLowDateTime)+L"-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(++sequence);
        auto id=fresh?key+L".flp":p.id;
        auto temp=join(root,key+L".tmp");
        try{
            std::wofstream out{fs::path(temp),std::ios::trunc};out.imbue(utf());p.save(out);out.close();
            std::wifstream in{fs::path(temp)};in.imbue(utf());Project verify;
            if(out&&verify.load(in)){
                in.close();
                if(MoveFileExW(temp.c_str(),join(root,id).c_str(),MOVEFILE_WRITE_THROUGH|(fresh?0:MOVEFILE_REPLACE_EXISTING))){
                    p.id=id;return true;
                }
            }
        }catch(...){}
        DeleteFileW(temp.c_str());return false;
    }
};
