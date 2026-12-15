#pragma once
#include "motion.hpp"

struct Surface {
    HDC dc=nullptr;
    HBITMAP image=nullptr;
    HGDIOBJ old=nullptr;
    int width=0,height=0;
    Surface()=default;
    Surface(const Surface&)=delete;
    Surface& operator=(const Surface&)=delete;
    void reset(){
        if(dc&&old)SelectObject(dc,old);
        if(image)DeleteObject(image);
        if(dc)DeleteDC(dc);
        dc=nullptr;old=nullptr;image=nullptr;
    }
    ~Surface(){reset();}
    HDC get(HDC target,int w,int h){
        if(dc&&width>=w&&height>=h&&width<=max(220,w*2)&&height<=max(44,h*2))return dc;
        reset();
        width=(w+63)&~63;height=(h+31)&~31;
        dc=CreateCompatibleDC(target);image=CreateCompatibleBitmap(target,width,height);
        if(dc&&image&&(old=SelectObject(dc,image)))return dc;
        reset();return target;
    }
};
Surface canvas,buttons;
COLORREF blend(COLORREF a,COLORREF b,double t){
    auto ch=[&](int x,int y){return int(x+(y-x)*t+.5);};
    return RGB(ch(GetRValue(a),GetRValue(b)),ch(GetGValue(a),GetGValue(b)),ch(GetBValue(a),GetBValue(b)));
}
bool keyboard=false,animations=false,running=false;
constexpr UINT_PTR motionId=2;
Tween hover[Last],zoom[256],folderMark;
void dirty(RECT r){InvalidateRect(win,&r,FALSE);}
void bar(){dirty({0,height-90,width,height-58});}
void dirtyCard(int i){
    for(auto& hit:targets)if(hit.second==i){dirty(hit.first);break;}
}
void tick(){
    auto now=GetTickCount64();
    bool active=false;
    for(int id=Open;id<Last;++id)if(hover[id].duration){
        active|=hover[id].advance(now,animations);
        InvalidateRect(control[id],nullptr,FALSE);
    }
    for(int i=0;i<256;++i)if(zoom[i].duration){
        active|=zoom[i].advance(now,animations);
        dirtyCard(i);
    }
    if(folderMark.duration){
        active|=folderMark.advance(now,animations);
        for(auto& hit:places)if(hit.second==current)dirty(hit.first);
    }
    if(!active&&running){KillTimer(win,motionId);running=false;}
}
void motionPreference(){
    BOOL ok=FALSE;
    animations=SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&ok,0)&&ok;
    if(!animations)tick();
}
void wake(){
    if(animations&&!running){
        running=SetTimer(win,motionId,16,nullptr)!=0;
        if(!running){animations=false;tick();}
    }
}
void keyboardMode(bool value){
    if(value==keyboard)return;
    keyboard=value;
    HWND h=GetFocus();
    if(h&&GetParent(h)==win)InvalidateRect(h,nullptr,FALSE);
}
LRESULT CALLBACK buttonProc(HWND h,UINT m,WPARAM wp,LPARAM lp,UINT_PTR key,DWORD_PTR){
    auto& anim=hover[key];
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_LBUTTONDOWN)keyboardMode(false);
    if(m==WM_MOUSEMOVE&&IsWindowEnabled(h)){
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        RECT r{};GetClientRect(h,&r);
        if(PtInRect(&r,p)&&anim.to==0){
            TRACKMOUSEEVENT event{sizeof(event),TME_LEAVE,h,0};
            TrackMouseEvent(&event);
            anim.aim(1,GetTickCount64(),animations?90:0);wake();
            InvalidateRect(h,nullptr,FALSE);
        }
    }
    if(m==WM_MOUSELEAVE||(m==WM_ENABLE&&!wp)||(m==WM_SHOWWINDOW&&!wp)){
        anim.aim(0,GetTickCount64(),animations&&m==WM_MOUSELEAVE?120:0);
        if(anim.duration)wake();
        InvalidateRect(h,nullptr,FALSE);
    }
    if(m==WM_NCDESTROY)RemoveWindowSubclass(h,buttonProc,key);
    return DefSubclassProc(h,m,wp,lp);
}
void paintButton(const DRAWITEMSTRUCT& d){
    int id=d.CtlID;
    bool primary=id==Start||id==Open||id==Archive||id==Accept,disabled=d.itemState&ODS_DISABLED;
    bool pressed=!disabled&&(d.itemState&ODS_SELECTED);
    bool focus=!disabled&&keyboard&&(d.itemState&ODS_FOCUS);
    bool dark=id==Home||(home&&id==Scan)||id==Open||id==Recent||id==Undo;
    bool soft=id==Home||id==Scan||id==Minute||id==Save||id==MoveTo;
    bool red=(id>=Forget&&id<Start)||id==RemoveFrames||id==DropDir;
    auto accent=red?(night?RGB(255,158,150):RGB(170,50,45)):teal;
    auto base=primary?teal:soft?mint:white;
    auto hot=primary?blend(teal,night?navy:ink,.16):blend(base,accent,soft?.16:.11);
    auto t=disabled?0:hover[id].value(GetTickCount64());
    auto fill=disabled?(night?RGB(37,44,52):RGB(229,234,236)):pressed?blend(base,primary?(night?navy:ink):accent,primary?.27:.22):blend(base,hot,t);
    auto text=disabled?muted:primary?(night?navy:white):red?accent:ink;
    auto edge=pressed?accent:primary||disabled?fill:blend(soft?mint:border,accent,t*.72);
    auto r=d.rcItem;
    HDC dc=buttons.get(d.hDC,r.right,r.bottom);
    box(dc,r,dark?navy:id==Commit||id==Scan||id==Minute||(id>=NewDir&&id<=Newer)?white:paper);
    box(dc,r,edge,12);
    InflateRect(&r,-1,-1);box(dc,r,fill,10);
    if(focus){
        RECT ring=r;InflateRect(&ring,-1,-1);box(dc,ring,primary?(night?navy:mint):accent,9);
        InflateRect(&ring,-2,-2);box(dc,ring,fill,6);
    }
    if(pressed)OffsetRect(&r,0,1);
    if(id>=Card&&id<Forget)paintProject(dc,id,r,text);else label(dc,str(id),r,id==Prev||id==Next?title:id==RenameDir?small:bold,text,DT_CENTER);
    if(dc!=d.hDC)BitBlt(d.hDC,0,0,d.rcItem.right,d.rcItem.bottom,dc,0,0,SRCCOPY);
}
