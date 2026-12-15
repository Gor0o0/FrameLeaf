#pragma once
struct Choice {
    wstring name;
    bool enabled=true;
    wstring detail={};
    int toggle=-1;
};
struct Panel {
    wstring titleText,hint;
    vector<Choice> choices;
    int index=0,first=0,result=0,pressed=-1;
    bool finished=false;
    int hot=-1;
    Surface buffer{};
    Tween intro{};
    static constexpr int w=492,row=44,start=85;
    int count()const{return int(choices.size());}
    int lines()const{return min(7,count());}
    int bottom()const{return start+row*lines();}
    int heightPx()const{return bottom()+46;}
    int hit(int x,int y)const{
        if(x>=w-52&&x<w-12&&y>=10&&y<50)return -3;
        if(y>=bottom()&&y<heightPx()&&count()>lines()&&x>w-110&&x<w-12)return x<w-62?-4:-5;
        if(y<start||y>=bottom()||x<14||x>w-14)return -1;
        int n=(y-start)/row+first;
        return choices[n].enabled?n:-1;
    }
    void focus(int v){
        index=std::clamp(v,0,count()-1);
        first=std::clamp(first,max(0,index-lines()+1),min(index,count()-lines()));
    }
    void activate(int v){
        if(v==-3)finished=true;
        if(v==-4||v==-5)focus(index+(v==-4?-lines():lines()));
        if(v>=0&&choices[v].enabled){result=v+1;finished=true;}
    }
    void paint(HDC dc){
        box(dc,{0,0,w,heightPx()},border);
        box(dc,{1,1,w-1,heightPx()-1},white);
        double amount=intro.value(GetTickCount64());
        box(dc,{21,41-int(9+14*amount),26,41},teal,5);
        auto action=[&](int code,RECT rect){
            if(hot==code)box(dc,rect,pressed==code?blend(mint,teal,.18):mint,10);
        };
        action(-3,{w-48,13,w-16,47});
        label(dc,titleText,{37,9,w-54,50},title,ink);
        label(dc,L"×",{w-52,10,w-12,50},title,muted,DT_CENTER);
        label(dc,hint,{21,45,w-12,77},small,muted);
        for(int i=first;i<first+lines();++i){
            auto& o=choices[i];int y=start+row*(i-first);
            bool active=i==index&&o.enabled;
            bool down=pressed==i&&hot==i;
            auto color=active?blend(paper,mint,.45+.55*amount):paper;
            box(dc,{14,y,w-14,y+row-4},down?blend(color,teal,.18):color,12);
            if(down)++y;
            label(dc,o.name,{28,y,w-(o.detail.empty()?45:168),y+row-4},bold,!o.enabled?muted:active?teal:ink);
            if(o.toggle>=0){
                box(dc,{w-72,y+9,w-30,y+31},o.toggle?teal:muted,22);
                int x=o.toggle?w-49:w-69;
                box(dc,{x,y+12,x+16,y+28},night&&o.toggle?navy:RGB(255,255,255),16);
            }else label(dc,o.detail.empty()?(o.enabled?L"›":L""):o.detail,{w-164,y,w-29,y+row-4},o.detail.empty()?title:small,o.enabled?teal:muted,DT_RIGHT);
        }
        int y=bottom();
        label(dc,T(L"Esc  ·  Закрыть     ↑ ↓  ·  Выбор     Enter  ·  ОК",L"Esc  ·  Close      ↑ ↓  ·  Select      Enter  ·  OK"),{21,y,count()>lines()?300:440,y+40},small,muted);
        if(count()>lines()){
            label(dc,to_wstring(first+1)+L"–"+to_wstring(first+lines())+L"/"+to_wstring(count()),{288,y,w-105,y+40},small,muted,DT_RIGHT);
            action(-4,{w-108,y+2,w-64,y+38});
            action(-5,{w-60,y+2,w-14,y+38});
            label(dc,L"↑",{w-110,y,w-62,y+40},bold,teal,DT_CENTER);
            label(dc,L"↓",{w-62,y,w-12,y+40},bold,teal,DT_CENTER);
        }
    }
    static LRESULT CALLBACK handle(HWND h,UINT m,WPARAM wp,LPARAM lp){
        if(m==WM_NCCREATE)SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams);
        auto p=(Panel*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(!p)return DefWindowProcW(h,m,wp,lp);
        switch(m){
        case WM_CLOSE:p->finished=true;return 0;
        case WM_ACTIVATE:if(LOWORD(wp)==WA_INACTIVE)p->finished=true;return 0;
        case WM_ERASEBKGND:return 1;
        case WM_TIMER:
            if(!p->intro.advance(GetTickCount64(),animations))KillTimer(h,1);
            break;
        case WM_MOUSELEAVE:p->hot=-1;break;
        case WM_CAPTURECHANGED:p->pressed=-1;break;
        case WM_KEYDOWN:
            p->hot=-1;
            if(wp==VK_ESCAPE)p->finished=true;
            else if(wp==VK_RETURN||wp==VK_SPACE)p->activate(p->index);
            else if(wp==VK_HOME)p->focus(0);
            else if(wp==VK_END)p->focus(p->count()-1);
            else if(wp==VK_NEXT||wp==VK_PRIOR)p->activate(wp==VK_NEXT?-5:-4);
            else if(wp==VK_DOWN||wp==VK_UP||wp==VK_TAB){
                int d=wp==VK_UP||(wp==VK_TAB&&GetKeyState(VK_SHIFT)<0)?-1:1;
                for(int n=0;n<p->count();++n){
                    p->focus((p->index+d+p->count())%p->count());
                    if(p->choices[p->index].enabled)break;
                }
            }
            break;
        case WM_MOUSEWHEEL:{
            int d=GET_WHEEL_DELTA_WPARAM(wp)>0?-1:1;
            p->first=std::clamp(p->first+d,0,p->count()-p->lines());
            p->index=std::clamp(p->index+d,p->first,p->first+p->lines()-1);
            break;
        }
        case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:{
            int v=p->hit(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
            SetCursor(LoadCursorW(nullptr,v==-1?IDC_ARROW:IDC_HAND));
            int previous=p->hot;p->hot=v;
            if(m==WM_MOUSEMOVE&&previous!=v){
                TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);
            }
            if(m==WM_LBUTTONDOWN){p->pressed=v;SetCapture(h);}
            if(m==WM_LBUTTONUP){bool hit=p->pressed==v;p->pressed=-1;if(GetCapture()==h)ReleaseCapture();if(hit)p->activate(v);}
            if(m==WM_MOUSEMOVE&&previous==v&&(v<0||p->index==v))return 0;
            if(v>=0)p->focus(v);
            break;
        }
        case WM_PAINT:{
            PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps),buf=p->buffer.get(dc,w,p->heightPx());
            p->paint(buf);
            if(dc!=buf)BitBlt(dc,0,0,w,p->heightPx(),buf,0,0,SRCCOPY);
            EndPaint(h,&ps);return 0;
        }
        default:return DefWindowProcW(h,m,wp,lp);
        }
        InvalidateRect(h,nullptr,FALSE);return 0;
    }
    int show(int focusRow){
        focus(focusRow);
        auto inst=GetModuleHandleW(nullptr);
        WNDCLASSW cls{};cls.hInstance=inst;cls.lpfnWndProc=handle;cls.style=CS_DROPSHADOW;
        cls.lpszClassName=L"FrameLeaf.Panel";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        RegisterClassW(&cls);
        RECT r;GetWindowRect(win,&r);auto old=GetFocus();
        HWND h=CreateWindowExW(WS_EX_TOOLWINDOW,cls.lpszClassName,titleText.c_str(),WS_POPUP,
            (r.left+r.right-w)/2,(r.top+r.bottom-heightPx())/2,w,heightPx(),win,nullptr,inst,this);
        if(!h)return 0;
        intro.run(0,1,GetTickCount64(),animations?115:0);
        if(intro.duration&&!SetTimer(h,1,16,nullptr))intro.duration=0;
        EnableWindow(win,FALSE);ShowWindow(h,SW_SHOW);SetFocus(h);
        MSG msg{};
        while(!finished&&GetMessageW(&msg,nullptr,0,0)>0){
            if(msg.hwnd==win&&(msg.message==WM_COMMAND||msg.message==WM_CLOSE||msg.message==WM_DROPFILES)){
                if(msg.message==WM_DROPFILES)DragFinish((HDROP)msg.wParam);
                if(msg.message==WM_CLOSE)finished=true;
                continue;
            }
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        EnableWindow(win,TRUE);DestroyWindow(h);SetActiveWindow(win);SetFocus(old);
        if(msg.message==WM_QUIT)PostQuitMessage(int(msg.wParam));
        return result;
    }
};
int menu(wstring head,wstring hint,vector<Choice> rows,int initial=0){
    if(rows.empty())return 0;
    return Panel{head,hint,std::move(rows)}.show(initial);
}
bool confirm(wstring head,wstring hint,wstring action){
    return menu(head,hint,{{T(L"Отмена",L"Cancel")},{action}})==2;
}

