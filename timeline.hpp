#pragma once
#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <vector>
#include <string>
#include <limits>
#include <cmath>

using Tick = int64_t;
constexpr Tick sec = 10000000;
constexpr int limit = 256;
using std::wstring;
using std::vector;
using std::to_wstring;

inline Tick parseTime(wstring s) {
    if (s.empty()) return -1;
    std::replace(s.begin(), s.end(), L',', L'.');
    auto dot = s.find(L'.');
    Tick part = 0;
    if (dot != wstring::npos) {
        auto fraction = s.substr(dot + 1);
        if (fraction.empty() || fraction.size() > 3 || fraction.find_first_not_of(L"0123456789") != wstring::npos) return -1;
        while (fraction.size() < 3) fraction += L"0";
        part = std::stoi(fraction) * 10000;
        s.resize(dot);
    }
    Tick total = 0;
    for (int i = 0; i < 3; i++) {
        auto colon = s.find(L':');
        auto field = s.substr(0,colon);
        if (field.empty() || field.size()>7 || field.find_first_not_of(L"0123456789") != wstring::npos) return -1;
        int n = std::stoi(field);
        if (i && n >= 60) return -1;
        total = total * 60 + n;
        if (total > 9999999) return -1;
        if (colon == wstring::npos) return total*sec + part;
        s.erase(0,colon + 1);
    }
    return -1;
}
inline wstring stamp(Tick t, wchar_t sep=L':') {
    wchar_t b[48];
    auto ms = t/10000;
    std::swprintf(b,48,L"%02lld%lc%02lld%lc%02lld.%03lld",(long long)ms/3600000,sep,
                  (long long)ms/60000%60,sep,(long long)ms/1000%60,(long long)ms%1000);
    return b;
}
inline int minute(Tick t) { return int(t/(60*sec)); }
inline vector<Tick> sample(const vector<Tick>& times, Tick start, Tick end, int wanted) {
    auto lo=std::lower_bound(times.begin(),times.end(),start);
    auto hi=std::lower_bound(times.begin(),times.end(),end);
    if (wanted<1 || wanted>limit || hi<=lo) return {};
    int n = std::min(wanted,int(hi-lo));
    vector<Tick> result;
    for(int i=0;i<n;++i) {
        Tick target = *lo + (hi[-1]-*lo)*(n==1 ? 1 : i)/(n==1 ? 2 : n-1);
        auto first = i ? std::upper_bound(lo,hi,result.back()) : lo;
        auto last = hi-(n-i);
        auto pos = std::lower_bound(first,last,target);
        if (pos>first && target-pos[-1] <= *pos-target) --pos;
        result.push_back(*pos);
    }
    return result;
}
inline int columns(int count) {return std::max(1,(int)std::ceil(std::sqrt(count)));}
inline wstring frameName(int i, Tick time) {
    wchar_t s[24]; std::swprintf(s,24,L"%03d_",i+1);
    return s + stamp(time,L'-') + L".png";
}
