#include "folders.hpp"
#include <cassert>
int main(){
    Folders f;f.reset(4);
    for(auto s:{L"",L"..",L"../root",L" lead",L"space ",L"all.",L"com1.log",L"LPT²",L"aux .png",L"без ПаПки",L"ВСЕ КАДРЫ",L"folder:name"})assert(!f.valid(s));
    assert(f.valid(L"Ручная подборка"));
    f.names.push_back(L"Ручная подборка"); f.ids[0]=0;
    assert(!f.valid(L"ручная подборка")); assert(f.valid(L"ручная подборка",0));
    const vector<Tick> times{0,60*sec-1,60*sec,125*sec};
    f.sortMinutes(times);
    assert((f.ids==vector<int>{0,1,2,3}));
    assert(f.names[1]==L"Минута 01" && f.names[2]==L"Минута 02");
    f.ids[2]=-1;f.names[2]=L"Переименовано";
    f.sortMinutes(times);
    assert(f.names.size()==4 && f.ids[2]==2);
    std::wstringstream ss; f.save(ss);
    Folders copy; assert(copy.load(ss)); assert(copy.paths()==f.paths()); assert(copy.minutes==f.minutes);
    std::wistringstream invalid(L"1 1 \"../unsafe\" 1 0 0");
    assert(!copy.load(invalid)&&copy.paths()==f.paths());
    f.reset(1);f.names={L"Минута 01"};
    f.sortMinutes({0}); assert(f.ids[0]==1&&f.names[1]==L"Минута 01 (2)");

    f.reset(8);
    f.names={L"Manual"}; f.ids[3]=0;
    const vector<Tick> buckets{20*sec,9*sec,10*sec,60*sec,-1,19*sec,0,10*sec-1};
    assert(f.sortGroups(buckets,10,true));
    assert((f.ids==vector<int>{3,1,2,0,-1,2,1,1}));
    assert(f.names[1]==L"00-00-00 - 00-00-10");
    f.names[2]=L"Renamed"; f.ids[2]=-1;
    assert(f.sortGroups(buckets,10,false)&&f.ids[2]==2&&f.names.size()==4);
    f.ids[2]=-1;
    assert(f.sortGroups(buckets,30,true)&&f.ids[2]==4);
    f.ids[2]=-1;
    f.sortMinutes(buckets);
    assert(f.ids[2]==5);
    std::wstringstream grouped;
    f.save(grouped);
    assert(copy.load(grouped)&&copy.paths()==f.paths()&&copy.minutes==f.minutes);
    copy.ids[2]=-1;
    assert(copy.sortGroups(buckets,10,true)&&copy.ids[2]==2);
    assert(!copy.sortGroups(buckets,42,true));
    assert(!copy.sortGroups({0},10,true));

    f.reset(10);
    const vector<Tick> shuffled{9,7,5,-1,3,1,8,6,4,2};
    assert(f.sortGroups(shuffled,-4,true));
    assert((f.ids==vector<int>{3,2,1,-1,0,0,3,2,1,0}));
    assert(f.names.front()==L"Part 1 of 4");
    f.reset(3);
    assert(f.sortGroups({2,-1,2},-8,false));
    assert((f.ids==vector<int>{0,-1,1}));
    assert(f.names.front()==L"Часть 1 из 8");

    f.reset(2);
    for(int i=0;i<4095;++i)f.names.push_back(L"folder"+to_wstring(i));
    assert(!f.sortGroups({0,60*sec},60,true));
    assert(f.names.size()==4095&&f.minutes.empty()&&(f.ids==vector<int>{-1,-1}));
    assert(f.sortGroups({0,5*sec},60,true)&&f.names.size()==4096);
    f.ids[0]=-1;
    assert(f.sortGroups({0,5*sec},60,true)&&f.ids[0]==f.ids[1]&&f.names.size()==4096);
}
