#pragma once
#include "timeline.hpp"
#include <iomanip>
#include <map>
#include <sstream>

struct Folders {
    vector<wstring> names;
    vector<int> ids;
    // Nonnegative keys are legacy minute groups. Negative keys identify the
    // selected subdivision (including its mode) without changing the format.
    std::map<Tick,int> minutes;
    void reset(int n){names.clear(); ids.assign(std::max(0,n),-1); minutes.clear();}
    static wstring fold(wstring s){
        for(auto& c:s){
            if((c>=L'A'&&c<=L'Z')||(c>=L'А'&&c<=L'Я'))c+=32;
            else if(c==L'Ё')c=L'ё';
        }
        return s;
    }
    bool valid(const wstring& name,int except=-1)const{
        if(name.empty()||name.size()>64||name.front()==L' '||name.back()==L' '||name.back()==L'.')return false;
        for(auto c:name)if(c<32||c==127||wstring(L"\\/:*?\"<>|").find(c)!=wstring::npos)return false;
        const auto key=fold(name);
        auto base=key.substr(0,key.find(L'.'));
        while(!base.empty()&&base.back()==L' ')base.pop_back();
        if(key==L"без папки"||key==L"все кадры"||base==L"con"||base==L"prn"||base==L"aux"||
           base==L"nul"||base==L"conin$"||base==L"conout$")return false;
        if(base.size()==4&&(base.substr(0,3)==L"com"||base.substr(0,3)==L"lpt")&&
           wstring(L"0123456789¹²³").find(base.back())!=wstring::npos)return false;
        for(int i=0;i<int(names.size());i++)if(i!=except&&fold(names[i])==key)return false;
        return true;
    }
    void sortMinutes(const vector<Tick>& times){
        if(times.size()!=ids.size()) return;
        for(size_t i=0;i<ids.size();++i){
            if(ids[i]!=-1||times[i]<0)continue;
            const int m=minute(times[i]);
            auto found=minutes.find(m);
            if(found!=minutes.end()&&found->second>=0&&found->second<int(names.size())){ids[i]=found->second;continue;}
            const auto n=to_wstring(m+1);
            wstring base=wstring(L"Минута ")+(n.size()<2?L"0":L"")+n;
            auto name=base;
            for(int suffix=2;!valid(name);suffix++)name=base+L" ("+to_wstring(suffix)+L")";
            ids[i]=int(names.size());
            minutes[m]=ids[i];
            names.push_back(name);
        }
    }
    bool sortGroups(const vector<Tick>& times,int mode,bool english){
        if(times.size()!=ids.size())return false;
        const int tag=mode==10?0:mode==30?1:mode==60?2:mode==300?3:-1;
        if(tag<0&&mode!=-4&&mode!=-8)return false;
        vector<size_t> frames;
        for(size_t i=0;i<ids.size();++i)
            if(ids[i]==-1&&times[i]>=0)frames.push_back(i);
        std::stable_sort(frames.begin(),frames.end(),[&](size_t a,size_t b){return times[a]<times[b];});
        if(frames.empty())return true;
        const size_t parts=mode<0?std::min(frames.size(),size_t(-mode)):0;
        auto two=[](Tick n){
            auto s=to_wstring(n);
            return s.size()<2?L"0"+s:s;
        };
        auto clockName=[&](Tick seconds){
            return two(seconds/3600)+L"-"+two(seconds/60%60)+L"-"+two(seconds%60);
        };
        vector<std::pair<Tick,wstring>> groups;
        vector<size_t> destinations;
        size_t part=0, partEnd=parts?frames.size()/parts+(frames.size()%parts!=0):0;
        for(size_t i=0;i<frames.size();++i){
            Tick key;
            wstring label;
            if(tag>=0){
                const Tick bucket=times[frames[i]]/sec/mode;
                key=-16-4*bucket-tag;
                if(groups.empty()||groups.back().first!=key)
                    label=clockName(bucket*mode)+L" - "+clockName((bucket+1)*mode);
            }else{
                if(i==partEnd){
                    ++part;
                    partEnd+=frames.size()/parts+(part<frames.size()%parts);
                }
                key=-1-Tick(part)-(mode==-8?4:0);
                if(groups.empty()||groups.back().first!=key)
                    label=wstring(english?L"Part ":L"Часть ")+to_wstring(part+1)+
                          (english?L" of ":L" из ")+to_wstring(-mode);
            }
            if(groups.empty()||groups.back().first!=key)groups.emplace_back(key,std::move(label));
            destinations.push_back(groups.size()-1);
        }
        size_t needed=0;
        for(const auto& group:groups)if(!minutes.count(group.first))++needed;
        if(names.size()+needed>4096)return false;
        vector<int> folderIds;
        for(const auto& [key,base]:groups){
            auto found=minutes.find(key);
            if(found!=minutes.end()){
                folderIds.push_back(found->second);
                continue;
            }
            auto name=base;
            for(int suffix=2;!valid(name);++suffix)name=base+L" ("+to_wstring(suffix)+L")";
            const int id=int(names.size());
            minutes.emplace(key,id);
            names.push_back(std::move(name));
            folderIds.push_back(id);
        }
        for(size_t i=0;i<frames.size();++i)ids[frames[i]]=folderIds[destinations[i]];
        return true;
    }
    vector<wstring> paths()const{
        vector<wstring> out;
        for(auto id:ids)out.push_back(id>=0&&id<int(names.size())?names[id]:L"");
        return out;
    }
    void save(std::wostream& out)const{
        out<<L"1 "<<names.size();
        for(auto& n:names)out<<L' '<<std::quoted(n);
        out<<L' '<<ids.size();
        for(auto i:ids)out<<L' '<<i;
        out<<L' '<<minutes.size();
        for(auto [m,i]:minutes)out<<L' '<<m<<L' '<<i;
    }
    bool load(std::wistream& in){
        Folders next;
        int version,count;
        if(!(in>>version>>count)||version!=1||count<0||count>4096)return false;
        for(int i=0;i<count;i++){
            wstring n;
            if(!(in>>std::quoted(n))||!next.valid(n))return false;
            next.names.push_back(n);
        }
        if(!(in>>count)||count<0||count>limit)return false;
        for(int i=0;i<count;i++){
            int id;
            if(!(in>>id)||id<-1||id>=int(next.names.size()))return false;
            next.ids.push_back(id);
        }
        if(!(in>>count)||count<0||count>int(next.names.size()))return false;
        for(int i=0;i<count;i++){
            Tick minuteId;
            int folderId;
            if(!(in>>minuteId>>folderId)||(minuteId<-12&&minuteId>-16)||folderId<0||folderId>=int(next.names.size())||
               !next.minutes.emplace(minuteId,folderId).second)return false;
        }
        *this=std::move(next);return true;
    }
};
