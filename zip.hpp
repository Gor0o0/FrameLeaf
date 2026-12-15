#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

// ZIP32/store with UTF-8 paths, CRC-32, and no data descriptors.
class StoreZip {
    struct Entry {std::string name; uint32_t size, crc, offset;};
    std::function<void(const void*, size_t)> write;
    std::vector<Entry> entries;
    uint64_t pos=0;
    bool finished=false;
    void put(const void* bytes,size_t count){
        if(count>UINT32_MAX-pos || pos+count==UINT32_MAX)throw std::runtime_error("ZIP32 size limit");
        if(count)write(bytes,count);
        pos+=count;
    }
    void u16(uint16_t n){const unsigned char b[]{static_cast<unsigned char>(n),static_cast<unsigned char>(n>>8)};put(b,2);}
    void u32(uint32_t n){u16(uint16_t(n));u16(uint16_t(n>>16));}
    void metadata(const Entry& e){
        u16(20);u16(0x800);u16(0);u16(0);u16(33); // 1980-01-01
        u32(e.crc);u32(e.size);u32(e.size);u16(uint16_t(e.name.size()));u16(0);
    }
public:
    explicit StoreZip(std::function<void(const void*,size_t)> sink):write(sink){}
    StoreZip(const StoreZip&)=delete;
    StoreZip& operator=(const StoreZip&)=delete;
    static uint32_t crc32(const unsigned char *bytes,size_t count){
        static const auto table=[]{
            std::array<uint32_t,256> result{};
            for(uint32_t i=0;i<256;++i){
                auto n=i;for(int k=0;k<8;++k)n=(n>>1)^((n&1)?0xedb88320u:0);
                result[i]=n;
            }
            return result;
        }();
        uint32_t crc=UINT32_MAX;
        for(size_t i=0;i<count;++i)crc=(crc>>8)^table[(crc^bytes[i])&255];
        return crc^UINT32_MAX;
    }
    void add(std::string name,const unsigned char* bytes,size_t count){
        if(finished || name.empty() || name.size()>UINT16_MAX || entries.size()>=UINT16_MAX-1 || count>=UINT32_MAX)
            throw std::runtime_error("Invalid ZIP entry");
        Entry e{name,uint32_t(count),crc32(bytes,count),uint32_t(pos)};
        u32(0x04034b50);metadata(e);put(name.data(),name.size());put(bytes,count);entries.push_back(e);
    }
    void finish(){
        if(finished)throw std::runtime_error("ZIP already finished");
        const auto offset=uint32_t(pos);
        for(const auto& e:entries){
            u32(0x02014b50);u16(20);metadata(e);u16(0);u16(0);u16(0);u32(0);u32(e.offset);
            put(e.name.data(),e.name.size());
        }
        const auto size=uint32_t(pos-offset);
        u32(0x06054b50);u16(0);u16(0);u16(uint16_t(entries.size()));u16(uint16_t(entries.size()));
        u32(size);u32(offset);u16(0);finished=true;
    }
};

#ifdef _WIN32
#include "media.hpp"
inline std::string zipUtf8(const wstring& name){
    int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,name.data(),int(name.size()),nullptr,0,nullptr,nullptr);
    if(!size) throw wstring(T(L"Имя папки содержит недопустимый символ.",L"The folder name contains an invalid character."));
    std::string result(size,0);
    if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,name.data(),int(name.size()),result.data(),size,nullptr,nullptr))
        throw wstring(T(L"Не удалось записать имя папки.",L"Could not write the folder name."));
    return result;
}
inline void exportZip(const Gallery& gallery,const wstring& dir,Task& task,const vector<wstring>& folders,bool only){
    if(folders.size()!=gallery.frames.size())throw wstring(T(L"Не удалось прочитать структуру папок.",L"Could not read the folder structure."));
    vector<Tick> times;
    vector<std::string> names;
    for(size_t i=0;i<folders.size();++i){
        const auto& f=gallery.frames[i];
        if(!included(f,only)||(!only&&folders[i].empty()))continue;
        auto name=folders[i].empty()?wstring(L"Без папки"):folders[i];
        if(name==L"."||name==L".."||name.back()==L'.'||name.back()==L' '||
           name.find_first_of(L"/\\:*?\"<>|")!=wstring::npos||
           std::any_of(name.begin(),name.end(),[](wchar_t ch){return ch<32;}))
            throw wstring(T(L"Недопустимое имя папки: ",L"Invalid folder name: "))+name;
        times.push_back(f.time);
        names.push_back(zipUtf8(name+L"/"+frameName(int(i),f.time)));
    }
    if(names.empty())throw wstring(T(L"Нет кадров для архива.",L"No frames to archive."));
    const auto path=join(dir,L"Frames.zip");
    const auto file=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)throw wstring(T(L"Не удалось создать ZIP-файл.",L"Could not create the ZIP file."));
    try{
        StoreZip zip([&](const void* ptr,size_t bytes){
            DWORD actual=0;
            if(!WriteFile(file,ptr,DWORD(bytes),&actual,nullptr)||actual!=bytes)
                throw wstring(T(L"ZIP не сохранён. Проверьте свободное место.",L"The ZIP was not saved. Check available disk space."));
        });
        visit(gallery.opts,times,task,0,[&](int i,Bitmap& b){
            pngBytes(b,[&](const unsigned char* data,size_t size){zip.add(names[i],data,size);});
        });
        task.check();zip.finish();
        if(!FlushFileBuffers(file))throw wstring(T(L"Не удалось завершить запись ZIP.",L"Could not finish writing the ZIP."));
    }catch(const std::runtime_error&){
        CloseHandle(file);DeleteFileW(path.c_str());throw wstring(T(L"Архив слишком большой для ZIP. Выберите меньше кадров.",L"The archive is too large for ZIP. Select fewer frames."));
    }catch(...){
        CloseHandle(file);DeleteFileW(path.c_str());throw;
    }
    CloseHandle(file);
}
#endif
