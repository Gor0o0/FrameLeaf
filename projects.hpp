#pragma once
#include "folders.hpp"
#include "selection.hpp"
struct Options {
    wstring path;
    int count=16;
    Tick from=0,to=0;
    vector<Tick> chosen;
    wstring fingerprint;
};
inline wstring shortTime(Tick t){
    auto s=stamp(t);
    if(s.substr(0,3)==L"00:")s.erase(0,3);
    if(s.size()>4&&s.substr(s.size()-4)==L".000")s.resize(s.size()-4);
    return s;
}
struct Project {
    Options opts;
    Folders groups;
    vector<Tick> times;
    Removals trash;
    int location=-2, first=0;
    wstring id,date;
    template<class G>
    void capture(const G& g,const Folders& f,const Removals& b,int at,int frame){
        opts=g.opts;opts.chosen.clear();groups=f;times.clear();trash=b;location=at;first=frame;
        for(auto& x:g.frames){
            times.push_back(x.time);
            if(x.picked&&!x.removed)opts.chosen.push_back(x.time);
        }
    }
    template<class G>
    bool apply(G& g)const{
        if(g.opts.fingerprint!=opts.fingerprint||g.frames.size()!=times.size()||groups.ids.size()!=times.size())return false;
        for(size_t i=0;i<times.size();++i)if(g.frames[i].time!=times[i])return false;
        for(auto& x:g.frames){
            x.picked=std::binary_search(opts.chosen.begin(),opts.chosen.end(),x.time);x.removed=false;
        }
        for(const auto& batch:trash.batches)for(auto i:batch)g.frames.at(i).removed=true;
        return true;
    }
    void save(std::wostream& o)const{
        o<<L"FL32 "<<std::quoted(opts.path)<<L' '<<opts.count<<L' '<<opts.from<<L' '<<opts.to<<L' '<<opts.fingerprint<<L' '<<location<<L' '<<first<<L' ';
        groups.save(o);
        for(auto t:times)o<<L' '<<t<<L' '<<int(std::binary_search(opts.chosen.begin(),opts.chosen.end(),t));
        o<<L' '<<trash.batches.size();
        for(auto& batch:trash.batches){o<<L' '<<batch.size();for(int i:batch)o<<L' '<<i;}
        o<<L" END\n";
    }
    bool load(std::wistream& in){
        Project p;auto& a=p.opts;wstring tag;
        if(!(in>>tag>>std::quoted(a.path)>>a.count>>a.from>>a.to>>a.fingerprint>>p.location>>p.first)||tag!=L"FL32"||
            a.path.empty()||a.path.size()>32768||a.count<1||a.count>limit||a.from<0||(a.to&&a.to<=a.from)||
            !p.groups.load(in)||p.location< -2||p.location>=int(p.groups.names.size()))return false;
        int n=int(p.groups.ids.size());
        if(!n||n>a.count||p.first<0||p.first>=n)return false;
        vector<bool> seen(n);
        for(int i=0;i<n;++i){
            Tick t;int picked;
            if(!(in>>t>>picked)||t<a.from||(a.to&&t>=a.to)||(i&&t<=p.times.back())||(picked!=0&&picked!=1))return false;
            p.times.push_back(t);if(picked){a.chosen.push_back(t);seen[i]=true;}
        }
        int count;
        if(!(in>>count)||count<0||count>n)return false;
        while(count--){
            int size;
            if(!(in>>size)||size<1||size>n)return false;
            vector<int> batch;
            while(size--){int i;if(!(in>>i)||i<0||i>=n||seen[i])return false;batch.push_back(i);seen[i]=true;}
            p.trash.batches.push_back(std::move(batch));
        }
        if(!(in>>tag)||tag!=L"END")return false;
        *this=std::move(p);return true;
    }
    int remaining()const{
        int n=int(times.size());for(auto& batch:trash.batches)n-=int(batch.size());return n;
    }
};
