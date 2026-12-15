#pragma once
#include <vector>
#include <cstdlib>

struct Gesture {
    int index=-1,x=0,y=0,target=-2;
    bool moving=false;
    void start(int at,int a,int b){*this={at,a,b,-2,false};}
    void track(int a,int b,int folder){
        if(index<0)return;
        if(std::abs(a-x)>=6||std::abs(b-y)>=6)moving=true;
        target=moving?folder:-2;
    }
    void cancel(){*this=Gesture{};}
};
template<class Frames>
std::vector<int> payload(const Frames& frames,int origin=-1){
    if(origin>=0 && !frames.at(origin).picked)
        return frames[origin].removed?std::vector<int>{}:std::vector<int>{origin};
    std::vector<int> out;
    for(int i=0;i<int(frames.size());++i)
        if(frames[i].picked&&!frames[i].removed)out.push_back(i);
    return out;
}
template<class Frames>
void moveFrames(Frames& frames,std::vector<int>& ids,const std::vector<int>& list,int dest){
    for(auto i:list)if(!frames.at(i).removed){
        ids.at(i)=dest;
        frames[i].picked=false;
    }
}
struct Removals {
    std::vector<std::vector<int>> batches;
    template<class Frames>
    int remove(Frames& frames){
        auto list=payload(frames);
        if(list.empty())return 0;
        batches.push_back(list);
        for(auto i:list){frames[i].picked=false;frames[i].removed=true;}
        return int(list.size());
    }
    template<class Frames>
    int undo(Frames& frames){
        if(batches.empty())return 0;
        int n=int(batches.back().size());
        for(auto i:batches.back())frames.at(i).removed=false;
        batches.pop_back();
        return n;
    }
};
template<class F> bool included(const F& f,bool only){return !f.removed&&(!only||f.picked);}

