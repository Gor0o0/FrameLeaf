#include "timeline.hpp"
#include <cassert>
#include <iostream>
#include <fstream>
#include <random>
int main(int argc,char** argv){
    assert(parseTime(L"1:02,350")==623500000);
    assert(parseTime(L"01:02:03.4")==37234*sec/10);
    for(auto raw:{L"",L"1:60",L"-1",L"1:2:3:4",L"0.0009",L"2.",L":23",L"1.0.1",L"2:5x"}) assert(parseTime(raw)==-1);
    assert(stamp(37234*sec/10)==L"01:02:03.400");
    assert(frameName(1,63*sec)==L"002_00-01-03.000.png");
    assert(columns(16)==4 && columns(17)==5);
    std::mt19937 rng(37);
    for(int n=0;n<600;n++){
        vector<Tick> t; Tick time=0;
        for(int i=0;i<n;i++) t.push_back(time+=1+rng()%1000000);
        for(int count:{1,2,3,7,16,63,128,256}){
            auto a=sample(t,0,time+1,count);
            assert(int(a.size())==std::min(n,count));
            assert(std::adjacent_find(a.begin(),a.end(),std::greater_equal<Tick>())==a.end());
            if(a.size()>1) assert(a.front()==t.front() && a.back()==t.back());
            for(auto x:a) assert(std::binary_search(t.begin(),t.end(),x));
        }
    }
    if(argc==3){
        vector<Tick> t;
        std::ifstream input(argv[1]);
        std::string line;
        while(std::getline(input,line))if(!line.empty())t.push_back(std::llround(std::stod(line)*sec));
        assert(t.size()==438);
        auto a=sample(t,0,73*sec,16);
        assert(a.size()==16 && minute(a.back())==1 && a.front()==0 && a.back()==t.back());
        auto b=sample(t,60*sec,62*sec,16);
        assert(b.size()==12 && b.front()==60*sec && b.back()<62*sec);
        assert(sample(t,80*sec,90*sec,16).empty());
        assert(sample(t,0,73*sec,1).size()==1);
        std::ifstream shortVideo(argv[2]); t.clear();
        while(std::getline(shortVideo,line))if(!line.empty())t.push_back(std::llround(std::stod(line)*sec));
        assert(t.size()==3 && sample(t,0,10*sec,16)==t);
        std::cout<<"Both MP4 timestamp tests passed.\n";
    }
    std::cout<<"4800 timeline cases and basic tests passed.\n";
}
