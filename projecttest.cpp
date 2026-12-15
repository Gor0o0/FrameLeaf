#include "projects.hpp"
#include <cassert>
#include <iostream>
struct Demo {
    struct Snap { Tick time;bool picked=false,removed=false; };
    Options opts;
    vector<Snap> frames;
};
int main(){
    assert(shortTime(0)==L"00:00");assert(shortTime(70*sec)==L"01:10");
    assert(shortTime(7200*sec+5000000)==L"02:00:00.500");
    for(int count:{1,3,16,255,256}){
        Demo d;d.opts.path=L"C:\\Комната 2\\Example 1.mp4";d.opts.count=count;d.opts.fingerprint=L"128-72";
        Folders f;f.reset(count);f.names={L"Пусто",L"Ключевые позы"};
        for(int i=0;i<count;++i){d.frames.push_back({i*sec,i%3==0,false});f.ids[i]=i%2?1:-1;}
        Removals bin;bin.remove(d.frames);
        if(count>1)d.frames[1].picked=true;
        Project first;first.capture(d,f,bin,1,0);std::wstringstream out;first.save(out);
        Project loaded;assert(loaded.load(out));assert(loaded.groups.names==f.names&&loaded.groups.ids==f.ids&&loaded.location==1);
        Demo reopen=d;for(auto& x:reopen.frames)x.picked=x.removed=false;
        assert(loaded.apply(reopen));assert(reopen.frames.front().removed);
        assert(count==1||reopen.frames[1].picked);
        assert(loaded.trash.undo(reopen.frames)>0&&!reopen.frames[0].removed);
        reopen.frames.back().time+=1;assert(!loaded.apply(reopen));reopen.frames.back().time-=1;
        reopen.opts.fingerprint=L"changed";assert(!loaded.apply(reopen));
        std::wistringstream partial(out.str().substr(0,out.str().size()-3));assert(!loaded.load(partial));
        assert(loaded.opts.path==d.opts.path);
    }
    std::cout<<"Project round trips, selection, deletion, undo and rejection checks passed.\n";
}
