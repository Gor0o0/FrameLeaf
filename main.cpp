bool english=false,night=false;
const wchar_t* T(const wchar_t* ru,const wchar_t* en){return english?en:ru;}
#include "history.hpp"
Gesture drag;
Removals bin;
#include "zip.hpp"
#include <windowsx.h>
#include <commctrl.h>
#include <thread>


COLORREF paper=RGB(242,245,247), white=RGB(255,255,255), ink=RGB(20,37,48),
    muted=RGB(78,99,111), teal=RGB(0,104,89), mint=RGB(206,242,230), border=RGB(213,223,227);
enum {Open=101, Recent, RemoveFrames, Undo, Count, From, Until, Scan, Minute, All, MoveTo, Up, NewDir, RenameDir, DropDir, DirName, Accept, Back, Older, Newer, Archive, Prev, Next, Destination, Save, Sheet, Card, Forget=Card+7, Start=Forget+7, Home, Commit, Last};
enum Job {Idle, Preview, Images, Contact, ZipJob};
constexpr UINT done=WM_APP+8;
HWND win, control[Last]{};
HFONT normal,bold,title,small;
HBRUSH bg,editBg;
int width=1100,height=660,page=0,per=8;
vector<int> visible;
vector<std::pair<RECT,int>> targets;
History history;
Gallery gallery, pending;
Folders albums, restore;
int current=-2,offset=0,editing=-2;
constexpr int side=235, top=180;
COLORREF navy=RGB(22,38,51), pale=RGB(218,237,238);
vector<std::pair<RECT,int>> places;
int rows(){return max(1,(height-175-268)/36);}
int lastOffset(){return max(0,int(albums.names.size())-rows());}
int cols(){return max(2,(width-side-10)/194);}
wstring dirTitle(int id){return id==-2?T(L"Все кадры",L"All frames"):id==-1?T(L"Без папки",L"Unfiled"):albums.names.at(id);}
int countIn(int id){
    int n=0;
    for(size_t i=0;i<albums.ids.size();++i)
        if(!gallery.frames[i].removed&&(id==-2||albums.ids[i]==id))++n;
    return n;
}
bool full(){return !visible.empty()&&std::all_of(visible.begin(),visible.end(),[](int i){return gallery.frames[i].picked;});}


wstring baseDir,status=T(L"Выберите видео. Кадры появятся здесь до сохранения.",L"Choose a video. Frames will appear here before you save them."),output,error;
Job job=Idle;
Task task;
std::thread worker;
bool exiting=false;
wstring str(int id) {
    wchar_t text[128]{}; GetWindowTextW(control[id],text,128);return text;
}
void set(int id,const wstring& s){if(str(id)!=s)SetWindowTextW(control[id],s.c_str());}
void refresh(){ InvalidateRect(win,nullptr,FALSE); }
void box(HDC dc,RECT r,COLORREF color,int corner=0){
    auto b=CreateSolidBrush(color);
    if(!corner){FillRect(dc,&r,b);DeleteObject(b);return;}
    auto old=SelectObject(dc,b);
    auto oldPen=SelectObject(dc,GetStockObject(NULL_PEN));
    RoundRect(dc,r.left,r.top,r.right+1,r.bottom+1,corner,corner);
    SelectObject(dc,oldPen); SelectObject(dc,old);DeleteObject(b);
}
void label(HDC dc,const wstring& s,RECT r,HFONT font,COLORREF color,UINT align=DT_LEFT){
    auto old=SelectObject(dc,font); SetBkMode(dc,TRANSPARENT); SetTextColor(dc,color);
    DrawTextW(dc,s.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|align);
    SelectObject(dc,old);
}
#include "library.hpp"
#include "home.hpp"
#include "render.hpp"
void move(int id,int x,int y,int w,int h=34){
    RECT r{};GetWindowRect(control[id],&r);MapWindowPoints(nullptr,win,(POINT*)&r,2);
    if(r.left!=x||r.top!=y||r.right!=x+w||r.bottom!=y+h)
        SetWindowPos(control[id],nullptr,x,y,w,h,SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOREDRAW);
}
int selected(){return int(std::count_if(gallery.frames.begin(),gallery.frames.end(),[](auto& f){return f.picked;}));}
int pages(){return max(1,(int(visible.size())+per-1)/per);}
void update(bool repaint=true){
    bool busy=job!=Idle, edit=editing!=-2, ready=!gallery.frames.empty()&&!busy&&!edit;
    int picks=selected();
    bool enabled[Last]{},shown[Last]{};
    for(int id=Open;id<Last;++id){enabled[id]=!busy&&!edit;shown[id]=true;}
    for(int id:{DirName,Accept,Back})enabled[id]=shown[id]=edit;
    for(int id:{NewDir,RenameDir,DropDir})shown[id]=!edit;
    shown[Undo]=!bin.batches.empty();
    enabled[Recent]=!busy&&!edit;
    enabled[RemoveFrames]=ready&&picks;
    enabled[Undo]=ready&&!bin.batches.empty();
    enabled[Scan]=busy||ready;
    enabled[NewDir]=ready&&albums.names.size()<256;
    enabled[RenameDir]=ready&&current>=0;
    enabled[DropDir]=ready&&current>=0;
    enabled[Older]=ready&&offset>0;
    enabled[Newer]=ready&&offset<lastOffset();
    enabled[Up]=ready&&current!=-2;
    enabled[Minute]=ready&&countIn(-1)>0;
    enabled[All]=ready&&!visible.empty();
    enabled[MoveTo]=ready&&picks;
    enabled[Save]=ready&&picks;
    enabled[Sheet]=ready&&countIn(-2)>0;
    enabled[Archive]=ready&&(picks||countIn(-2)>countIn(-1));
    enabled[Prev]=ready&&page>0;
    enabled[Next]=ready&&page+1<pages();

    homeControls(shown,enabled,busy,edit);
    set(Scan,busy?T(L"Остановить",L"Stop"):T(L"Собрать кадры",L"Collect frames"));
    set(All,full()?T(L"Снять всё",L"Deselect all"):T(L"Выделить всё",L"Select all"));
    set(Save,L"PNG   ·   "+to_wstring(picks));
    for(int id=Open;id<Last;++id){
        auto h=control[id];
        if(!shown[id]&&(GetWindowLongPtrW(h,GWL_STYLE)&WS_VISIBLE))ShowWindow(h,SW_HIDE);
    }
    for(int id=Open;id<Last;++id){
        auto h=control[id];
        bool visible=(GetWindowLongPtrW(h,GWL_STYLE)&WS_VISIBLE)!=0;
        if(bool(IsWindowEnabled(h))!=enabled[id])EnableWindow(h,enabled[id]);
        if(shown[id]&&!visible)ShowWindow(h,SW_SHOWNA);
    }
    if(repaint)refresh();else bar();
}
void filter(int id=-2){
    bool changed=current!=id;
    for(auto& anim:zoom)anim={};
    folderMark.run(changed?0.:1.,1.,GetTickCount64(),animations?145:0);
    if(folderMark.duration)wake();
    current=id;visible.clear();targets.clear();places.clear();
    for(int i=0;i<int(gallery.frames.size());i++)
        if(!gallery.frames[i].removed&&(id==-2 || albums.ids.at(i)==id))visible.push_back(i);
    if(id>=0)offset=std::clamp(offset,max(0,id-rows()+1),id);
    offset=min(offset,lastOffset());page=0;update(false);dirty({0,114,width,height-90});
}
void layout(){
    shelf=min(shelf,shelfPages()-1);
    int left=startX(),end=width-left;
    move(Start,end-204,82,204,46);
    for(int i=0;i<7;++i){
        move(Card+i,left,145+72*i,end-left-48,62);
        move(Forget+i,end-38,157+72*i,38,38);
    }
    move(Home,174,13,138);move(Open,320,13,132);move(Undo,width-298,13,145);move(Recent,width-144,13,128);
    move(Commit,width-198,69,182,36);
    move(Count,90,77,52,20);move(From,204,77,120,20);move(Until,383,77,120,20);
    if(home)move(Scan,174,13,152,34);else move(Scan,529,69,151,36);
    move(Minute,21,129,191,34);
    move(Older,149,238,31,24);move(Newer,184,238,29,24);
    move(NewDir,21,height-166,191,31);move(RenameDir,21,height-131,114,30);move(DropDir,140,height-131,72,30);
    move(DirName,29,height-161,175,20);move(Accept,21,height-131,102,30);move(Back,128,height-131,84,30);
    move(Up,side,129,32,34);
    move(All,width-516,129,117);move(MoveTo,width-393,129,128);move(RemoveFrames,width-259,129,81);
    move(Prev,width-172,129,34);move(Next,width-50,129,34);
    move(Destination,16,height-52,123);move(Sheet,width-460,height-54,176,38);
    move(Save,width-276,height-54,112,38);move(Archive,width-156,height-54,140,38);
    if(home){move(Prev,end-166,height-52,34);move(Next,end-34,height-52,34);}
    int old=page*per;
    per=cols()*max(1,(height-94-top)/141);
    page=min(old/per,pages()-1);offset=min(offset,lastOffset());update(false);
    RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_NOERASE);
}
void field(HDC dc,int id,RECT r){
    box(dc,r,GetFocus()==control[id]?teal:border,12);InflateRect(&r,-2,-2);box(dc,r,white,10);
}
void draw(HDC dc,bool barOnly){
    if(!barOnly||home){
    box(dc,{0,0,width,height},paper);
    box(dc,{0,0,width,60},navy);
    box(dc,{16,16,44,44},mint,10);
    for(int k=0;k<3;k++)box(dc,{22+k*6,23,26+k*6,37},teal,2);
    label(dc,L"FrameLeaf",{54,6,171,54},title,RGB(244,251,255));
    if(home){drawHome(dc);return;}
    label(dc,leaf(gallery.opts.path),{468,6,width-305,54},normal,pale);
    box(dc,{0,60,width,114},white);
    label(dc,T(L"Кадры",L"Frames"),{18,65,80,109},bold,ink);
    label(dc,T(L"От",L"From"),{155,65,193,109},bold,ink);
    label(dc,T(L"До",L"To"),{347,65,374,109},bold,ink);
    field(dc,Count,{80,69,152,105});field(dc,From,{194,69,334,105});field(dc,Until,{373,69,513,105});
    if(width>=1060)label(dc,T(L"1–256 кадров   ·   мм:сс",L"1–256 frames   ·   mm:ss"),{695,65,width-205,109},small,muted);
    box(dc,{12,121,223,height-92},white,16);
    places.clear();
    auto entry=[&](int id,int y){
        RECT r{19,y,215,y+34};places.emplace_back(r,id);
        bool hover=drag.moving&&drag.target==id&&id>=-1;
        bool active=hover||id==current;
        if(!RectVisible(dc,&r))return;
        if(active){
            auto a=folderMark.value(GetTickCount64());
            box(dc,r,blend(white,mint,.45+.55*a),10);
            if(id==current){
                int half=4+int(7*a);
                box(dc,{20,y+17-half,23,y+17+half},teal,3);
            }
        }
        if(hover){
            box(dc,r,teal,10);InflateRect(&r,-2,-2);box(dc,r,mint,8);
        }
        COLORREF icon=active?teal:id>=0?RGB(228,161,56):muted;
        if(id==-2){
            for(int k=0;k<4;k++)box(dc,{29+9*(k%2),y+9+9*(k/2),36+9*(k%2),y+16+9*(k/2)},icon,3);
        }else{
            box(dc,{28,y+9,37,y+14},icon,3);box(dc,{28,y+12,46,y+25},icon,4);
        }
        auto caption=dirTitle(id);
        if(caption.size()==19&&caption.substr(8,3)==L" - "&&caption[2]==L'-'&&caption[5]==L'-'){
            for(int pos:{2,5,13,16})if(caption[pos]==L'-')caption[pos]=L':';
            if(caption.substr(0,3)==L"00:"&&caption.substr(11,3)==L"00:")caption=caption.substr(3,5)+L" – "+caption.substr(14);
        }
        label(dc,caption,{54,y,177,y+34},active?bold:normal,active?teal:ink);
        label(dc,to_wstring(countIn(id)),{178,y,207,y+34},small,muted,DT_RIGHT);
    };
    entry(-2,167);entry(-1,202);
    label(dc,T(L"ПАПКИ   ",L"FOLDERS   ")+to_wstring(albums.names.size()),{26,235,143,265},small,muted);
    for(int i=0;i<rows()&&offset+i<int(albums.names.size());++i)entry(offset+i,268+i*36);
    if(albums.names.empty())label(dc,T(L"Нет папок",L"No folders"),{27,265,207,299},small,muted);
    if(editing!=-2)field(dc,DirName,{20,height-168,213,height-135});
    label(dc,current==-2?T(L"Все кадры",L"All frames"):L"/   "+dirTitle(current),{side+42,123,width-522,149},bold,ink);
    label(dc,to_wstring(visible.size())+T(L" из ",L" of ")+to_wstring(countIn(-2)),{side+42,147,width-522,169},small,muted);
    label(dc,to_wstring(page+1)+L" / "+to_wstring(pages()),{width-138,128,width-50,163},normal,ink,DT_CENTER);
    int bot=height-94;
    targets.clear();
    if(visible.empty()){
        int cx=(width+side)/2,cy=(top+bot)/2;
        box(dc,{side,top,width-16,bot},white,18);
        for(int i=0;i<3;i++) {
            int x=cx-63+39*i;
            box(dc,{x,cy-57-i*4,x+53,cy-14-i*4},i==2?teal:(i?RGB(114,197,173):mint),10);
        }
        bool empty=gallery.frames.empty();
        label(dc,job==Preview?T(L"Читаю видео…",L"Reading video…"):empty?T(L"Откройте или перетащите видео",L"Open or drop a video"):!countIn(-2)?T(L"Кадры убраны",L"Frames removed"):T(L"Папка пуста",L"This folder is empty"),{side,cy-4,width-16,cy+30},title,ink,DT_CENTER);
        label(dc,empty?T(L"Если поле «До» пустое, берём видео до конца.",L"Leave “To” blank to use the rest of the video."):!countIn(-2)?T(L"Нажмите «Собрать кадры», чтобы вернуть все кадры.",L"Collect frames again to restore all frames."):T(L"Перетащите сюда кадры из раздела «Все кадры».",L"Drag frames onto this folder from All frames."),
              {side,cy+30,width-16,cy+60},normal,muted,DT_CENTER);
    }else{
        int n=cols(),lines=per/n;
        for(int k=0;k<per && page*per+k<int(visible.size());k++){
            int i=visible[page*per+k],col=k%n,row=k/n;
            auto& f=gallery.frames[i];
            int x=side+(width-side-6)*col/n, y=top+(bot-top+10)*row/lines;
            int r=side-10+(width-side-6)*(col+1)/n, b=top-10+(bot-top+10)*(row+1)/lines;
            RECT rect{x,y,r,b}; targets.emplace_back(rect,i);
            if(!RectVisible(dc,&rect))continue;
            double amount=zoom[i].duration?zoom[i].value(GetTickCount64()):double(f.picked);
            int pad=inset(amount);
            box(dc,rect,drag.moving&&drag.index==i?RGB(229,161,53):blend(border,teal,amount),12);
            box(dc,{x+2,y+2,r-2,b-2},blend(white,mint,amount),10);
            box(dc,{x+5,y+5,r-5,b-31},navy);
            { Graphics g(dc);fit(g,*f.pic,x+5+pad,y+5+pad,r-x-10-2*pad,b-y-36-2*pad); }
            label(dc,L"#"+to_wstring(i+1),{x+9,b-31,x+49,b-2},small,muted);
            label(dc,stamp(f.time),{x+47,b-31,r-30,b-2},small,f.picked?teal:ink,DT_CENTER);
            box(dc,{r-26,b-25,r-8,b-7},f.picked?teal:border,6);
            if(f.picked) label(dc,L"✓",{r-27,b-28,r-7,b-4},bold,night?navy:white,DT_CENTER);
            if(current==-2&&albums.ids[i]>=0){
                box(dc,{x+9,y+10,r-9,y+32},navy,7);
                label(dc,dirTitle(albums.ids[i]),{x+15,y+10,r-14,y+32},small,pale);
            }
        }
    }
    }else box(dc,{0,height-90,width,height-58},paper);
    wstring note=status;
    if(drag.moving){
        note=T(L"Перенос: ",L"Moving: ")+to_wstring(payload(gallery.frames,drag.index).size())+
            (drag.target>=-1?L"   →   "+dirTitle(drag.target):wstring(T(L"   ·   Наведите на папку слева",L"   ·   Drop onto a folder on the left")))+T(L"   ·   Esc — отмена",L"   ·   Esc to cancel");
    }
    if(job!=Idle){
        int p=task.progress;
        note=task.cancel?T(L"Останавливаю…",L"Stopping…"):(job==Preview?(p<50?T(L"Читаю таймкоды",L"Reading timestamps"):T(L"Готовлю миниатюры",L"Preparing thumbnails")):
             job==Images?T(L"Сохраняю выбранные кадры",L"Saving selected frames"):job==ZipJob?T(L"Собираю ZIP",L"Creating ZIP"):T(L"Собираю лист",L"Creating contact sheet"))+wstring(L"   ·   ")+to_wstring(p)+L"%";
        box(dc,{20,height-88,width-20,height-85},border);
        box(dc,{20,height-88,20+(width-40)*p/100,height-85},teal);
    }
    label(dc,note,{20,height-85,width-20,height-59},small,muted);
    label(dc,baseDir.empty()?T(L"Выберите папку",L"Choose a folder"):baseDir,{155,height-55,width-470,height-20},normal,ink);
}
void fields(const Options &o){
    set(Count,to_wstring(o.count));set(From,shortTime(o.from));set(Until,o.to?shortTime(o.to):L"");
}
bool readFields(Options &o){
    auto n=str(Count);o.count=n.empty()||n.size()>3 || n.find_first_not_of(L"0123456789")!=wstring::npos?0:std::stoi(n);
    o.from=parseTime(str(From));o.to=str(Until).empty()?0:parseTime(str(Until));
    if(o.count<1 || o.count>limit) status=T(L"Укажите от 1 до 256 кадров.",L"Enter a frame count between 1 and 256.");
    else if(o.from<0 || (!str(Until).empty() && o.to<=o.from))status=T(L"Проверьте время: например, 0:12.500 и 1:05. Конец можно оставить пустым.",L"Check the times, e.g. 0:12.500 and 1:05. You can leave the end blank.");
    else return true;
    refresh();return false;
}
bool fingerprintSafe(const Options& o){try{return fingerprint(o.path)==o.fingerprint;}catch(...){return false;}}
#include "panel.hpp"
bool saveProject(){
    if(home||gallery.frames.empty())return true;
    Project p;p.id=activeId;
    p.capture(gallery,albums,bin,current,page*per);
    if(!library.put(p)){
        status=T(L"Проект не записан. Проверьте место на диске и права записи.",L"Project not saved. Check free space and write permissions.");
        refresh();return false;
    }
    activeId=p.id;
    status=T(L"Проект сохранён на этом компьютере.",L"Project saved on this computer.");
    bar();return true;
}
bool leaveEditor(){
    if(home||gallery.frames.empty())return true;
    if(history.enabled)return saveProject();
    int answer=menu(T(L"Сохранить проект?",L"Save project?"),
        T(L"Автосохранение отключено. Видео не копируется.",L"Autosave is off. Video is not copied."),{
        {T(L"Сохранить на компьютере",L"Save on this computer")},
        {T(L"Выйти без сохранения",L"Leave without saving")},{T(L"Отмена",L"Cancel")}});
    return answer==2||(answer==1&&saveProject());
}
void goHome(){
    if(!leaveEditor())return;
    home=true;gallery={};activeId.clear();bin.batches.clear();albums.reset(0);offset=0;
    library.read();shelf=0;status.clear();filter();layout();SetFocus(control[Start]);
}
void begin(Job type,Options opts={},bool only=false,const Project* project=nullptr,const Folders* legacy=nullptr){
    if(job!=Idle||editing!=-2)return;
    if(type!=Preview && baseDir.empty()){status=T(L"Выберите папку для сохранения.",L"Choose a folder to save to.");refresh();return;}
    if(type==Preview){
        loadingProject=project!=nullptr;oldSession=legacy!=nullptr;
        resume=project?*project:Project{};
        restore=legacy?*legacy:Folders{};
        sameSet=only;
        if(sameSet){
            resume.capture(gallery,albums,Removals{},-2,0);
            opts=resume.opts;
        }
    }
    job=type;error.clear();output.clear();task.cancel=false;task.progress=0;
    update();SetTimer(win,1,200,nullptr);
    try {
        worker=std::thread([type,opts,only]{
            HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            try {
                ok(hr);
                if(type==Preview)pending=preview(opts,task);
                else {
                    output=nextDir(baseDir);
                    if(type==ZipJob)exportZip(gallery,output,task,albums.paths(),only);
                    else if(type==Images)exportFrames(gallery,output,task);
                    else {
                        vector<Frame> list;
                        for(auto& f:gallery.frames) if(included(f,only))list.push_back(f);
                        sheet(list,join(output,L"Sheet.png"),task);
                    }
                }
            }catch(const wstring &msg){error=msg;}
            catch(...){error=T(L"Недостаточно памяти. Попробуйте меньший интервал.",L"Not enough memory. Try a shorter range.");}
            if(SUCCEEDED(hr))CoUninitialize();
            PostMessageW(win,done,0,0);
        });
    }catch(...){KillTimer(win,1);job=Idle;status=T(L"Не удалось начать обработку.",L"Could not start processing.");update();}
}
void finish(){
    worker.join();KillTimer(win,1);
    auto prev=job;job=Idle;
    if(prev==Preview&&error.empty()){
        if(((loadingProject||sameSet)&&!resume.apply(pending))||
           (oldSession&&!restore.ids.empty()&&restore.ids.size()!=pending.frames.size())||
           !fingerprintSafe(pending.opts)){
            error=T(L"Видео или таймкоды изменились. Проект не перезаписан.",L"Video or timestamps changed. Project not overwritten.");
        }
    }
    if(!error.empty()){
        if(!output.empty() && !RemoveDirectoryW(output.c_str()))error+=T(L" Уже сохранённые файлы: ",L" Files already saved: ")+output;
        status=error;pending={};
        if(prev==Preview && !gallery.frames.empty())fields(gallery.opts);
    }else if(prev==Preview){
        home=false;
        if(!sameSet)activeId=resume.id;
        bin=resume.trash;gallery=std::move(pending);albums=loadingProject||sameSet?resume.groups:restore;offset=0;
        if(albums.ids.size()!=gallery.frames.size())albums.reset(int(gallery.frames.size()));
        fields(gallery.opts);
        status=int(gallery.frames.size())<gallery.opts.count?
            T(L"В интервале только ",L"Only ")+to_wstring(gallery.frames.size())+T(L" кадров. Все показаны без повторов.",L" frames in this range. All are shown without duplicates."):
            T(L"Клик — выделить. Перетащите кадр или выделение в папку слева. Delete — убрать, Ctrl+Z — вернуть.",L"Click to select. Drag one frame or the selection to a folder. Delete to remove, Ctrl+Z to restore.");
        filter(resume.location);layout();page=min(resume.first/per,pages()-1);
        update();SetFocus(control[All]);
    }else{
        status=T(L"Сохранено: ",L"Saved: ")+output;
        if(!exiting) ShellExecuteW(win,L"open",output.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    }
    if(exiting){exiting=false;PostMessageW(win,WM_CLOSE,0,0);}else update();
}
void openNew(const wstring &path,bool rebuild=false){
    Options o;o.path=path;
    if(rebuild&&!readFields(o))return;
    bool same=rebuild&&gallery.opts.path==path&&gallery.opts.from==o.from&&gallery.opts.to==o.to&&gallery.opts.count==o.count&&fingerprintSafe(gallery.opts);
    if(!same&&!leaveEditor())return;
    begin(Preview,o,same);
}
void choose(){
    wchar_t path[32768]{};
    OPENFILENAMEW p{};p.lStructSize=sizeof p;p.hwndOwner=win;p.lpstrFile=path;p.nMaxFile=32768;
    p.lpstrFilter=english?L"Video\0*.mp4;*.m4v;*.mov;*.wmv;*.avi;*.mkv\0All files\0*.*\0":L"Видео\0*.mp4;*.m4v;*.mov;*.wmv;*.avi;*.mkv\0Все файлы\0*.*\0";
    p.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT|OFN_PATHMUSTEXIST;
    if(GetOpenFileNameW(&p))openNew(path);
}
void destination(){
    ComPtr<IFileOpenDialog> p;
    if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&p))))return;
    p->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT|FOS_PATHMUSTEXIST);
    p->SetTitle(T(L"Куда сохранить результат?",L"Where should the output be saved?"));
    ComPtr<IShellItem> dir;
    PWSTR path=nullptr;
    if(SUCCEEDED(p->Show(win))&&SUCCEEDED(p->GetResult(&dir))&&SUCCEEDED(dir->GetDisplayName(SIGDN_FILESYSPATH,&path))){
        baseDir=path;CoTaskMemFree(path);refresh();
    }
}
void changePage(int n){
    int next=std::clamp(page+n,0,pages()-1);
    if(page==next)return;
    page=next;targets.clear();update(false);dirty({side,119,width,height-92});
}
void mark(bool repaint=true){
    status=T(L"Выбрано во всех папках: ",L"Selected across all folders: ")+to_wstring(selected())+T(L". «Выделить всё» и «Снять всё» работают внутри открытой папки.",L". “Select all” and “Deselect all” apply only to the open folder.");
    update(repaint);
}
void editFolder(int id,bool moving=false){
    editing=id;
    set(DirName,id>=0?dirTitle(id):L"");
    set(Accept,moving?T(L"Перенести",L"Move"):id>=0?T(L"Сохранить",L"Save"):T(L"Создать",L"Create"));
    status=moving?T(L"Введите имя новой папки для выделенных кадров.",L"Enter a new folder name for the selected frames."):T(L"Введите имя папки и нажмите Enter.",L"Enter a folder name and press Enter.");
    update(false);dirty({12,height-170,223,height-92});SetFocus(control[DirName]);SendMessageW(control[DirName],EM_SETSEL,0,-1);
}
void transfer(int id){
    int n=selected();
    moveFrames(gallery.frames,albums.ids,payload(gallery.frames),id);
    status=T(L"Перемещено: ",L"Moved: ")+to_wstring(n)+L"   →   "+dirTitle(id)+T(L". Выделение снято.",L". Selection cleared.");
    filter(id);update(false);
}
void applyPreferences(){
    paper=night?RGB(14,18,23):RGB(242,245,247);
    white=night?RGB(27,34,41):RGB(255,255,255);
    ink=night?RGB(232,241,245):RGB(20,37,48);
    muted=night?RGB(159,180,191):RGB(78,99,111);
    teal=night?RGB(92,220,181):RGB(0,104,89);
    mint=night?RGB(28,66,61):RGB(206,242,230);
    border=night?RGB(59,73,83):RGB(213,223,227);
    navy=night?RGB(6,12,17):RGB(22,38,51);
    DeleteObject(bg);DeleteObject(editBg);
    bg=CreateSolidBrush(paper);editBg=CreateSolidBrush(white);
    SetWindowTextW(win,T(L"FrameLeaf 3.2   /   Кадры из видео",L"FrameLeaf 3.2   /   Video frames"));
    set(Open,T(L"Новое видео",L"New video"));
    set(Commit,T(L"Сохранить проект",L"Save project"));
    set(Home,T(L"‹  К проектам",L"‹  Projects"));
    set(Start,T(L"+  Новый проект",L"+  New project"));
    set(Recent,T(L"Настройки  ▾",L"Settings  ▾"));
    set(Minute,T(L"Автосортировка  ▾",L"Auto-sort  ▾"));
    set(MoveTo,T(L"Переместить ▾",L"Move to ▾"));
    set(RemoveFrames,T(L"Удалить",L"Remove"));
    set(Undo,T(L"Вернуть кадры",L"Undo removal"));
    set(NewDir,T(L"+ Новая папка",L"+ New folder"));
    set(RenameDir,T(L"Переименовать",L"Rename"));
    set(DropDir,T(L"Убрать",L"Remove"));
    set(Back,T(L"Отмена",L"Cancel"));
    set(Destination,T(L"Сохранить в…",L"Save to…"));
    set(Sheet,T(L"Покадровый лист ▾",L"Contact sheet ▾"));
    set(Archive,T(L"Экспорт ZIP ▾",L"Export ZIP ▾"));
    SendMessageW(control[Until],EM_SETCUEBANNER,TRUE,(LPARAM)T(L"конца видео",L"end of video"));
    SendMessageW(control[DirName],EM_SETCUEBANNER,TRUE,(LPARAM)T(L"Название папки",L"Folder name"));
    update();
    RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_NOERASE);
}
wstring prefPath(){
    if(history.file.empty())return {};
    return history.file.substr(0,history.file.find_last_of(L'\\')+1)+L"preferences.txt";
}
void readPrefs(){
    std::ifstream in{std::filesystem::path(prefPath())};
    int a,b;
    if(in>>a>>b){night=a==1;english=b==1;}
    status.clear();
    applyPreferences();
}
void settings(){
    int focus=0;
    for(;;){
        int choice=menu(T(L"Настройки",L"Settings"),T(L"Настройки сохраняются на этом компьютере.",L"Preferences are saved on this computer."),{
            {T(L"Тёмная тема",L"Dark theme"),true,L"",int(night)},
            {T(L"Язык   /   Language",L"Language   /   Язык"),true,english?L"English":L"Русский"},
            {T(L"Сохранять проекты при выходе",L"Save projects on exit"),true,L"",int(history.enabled)},
            {T(L"История 3.1",L"3.1 history"),history.enabled&&!history.recent.empty(),to_wstring(history.recent.size())+L" / 5"},
            {T(L"Готово",L"Done")}},focus);
        if(!choice||choice==5)return;
        focus=choice-1;
        if(choice<=2){
            if(choice==1)night=!night;else english=!english;
            status=T(L"Настройки сохранены.",L"Preferences saved.");
            std::ofstream out{std::filesystem::path(prefPath())};
            out<<night<<' '<<english;out.close();
            if(!out)status=T(L"Не удалось сохранить настройки.",L"Could not save preferences.");
            applyPreferences();
        }else if(choice==3){
            if(history.enabled&&!history.recent.empty()&&!confirm(T(L"Отключить автосохранение?",L"Disable autosave?"),
               T(L"Очистится история 3.1. Проекты останутся.",L"Clear 3.1 history. Projects will remain."),
               T(L"Очистить и отключить",L"Clear and disable")))continue;
            auto before=history;history.enabled=!history.enabled;
            if(!history.write()){
                history=std::move(before);
                status=T(L"История не изменилась: ошибка записи.",L"History unchanged: write failed.");
                update();return;
            }
            status=history.enabled?T(L"Автосохранение включено.",L"Autosave on."):T(L"Автосохранение выключено. Проекты сохранены.",L"Autosave off. Saved projects remain.");
            update();
        }else{
            vector<Choice> entries;
            for(auto& o:history.recent)
                entries.push_back({leaf(o.path)+L"   /   "+to_wstring(o.count),true,stamp(o.from)+L" › "+(o.to?stamp(o.to):T(L"конец",L"end"))});
            int i=menu(T(L"Недавние сеансы",L"Recent sessions"),T(L"Сеанс откроется из исходного видео.",L"Rebuild a session from its original video."),entries);
            if(i&&leaveEditor()){begin(Preview,history.recent[i-1],false,nullptr,&history.albums[i-1]);return;}
        }
    }
}
void cancelGesture(){
    if(drag.moving){dirtyCard(drag.index);dirty({12,121,223,height-92});bar();}
    drag.cancel();
    if(GetCapture()==win)ReleaseCapture();
}
void handleDrop(POINT p){
    int dest=-2;
    for(auto& hit:places)if(hit.second>=-1&&PtInRect(&hit.first,p))dest=hit.second;
    drag.track(p.x,p.y,dest);
}
void releaseCard(POINT p){
    if(drag.index<0)return;
    handleDrop(p);auto g=drag;cancelGesture();
    if(g.moving){
        if(g.target>=-1){
            auto list=payload(gallery.frames,g.index);
            moveFrames(gallery.frames,albums.ids,list,g.target);
            status=T(L"Перемещено: ",L"Moved: ")+to_wstring(list.size())+L"   →   "+dirTitle(g.target);
            int old=page;
            filter(current);page=min(old,pages()-1);update(false);
        }
    }else{
        auto& f=gallery.frames[g.index];
        auto& z=zoom[g.index];auto now=GetTickCount64();
        double v=z.duration?z.value(now):double(f.picked);
        f.picked=!f.picked;
        mark(false);
        z.run(v,double(f.picked),GetTickCount64(),animations?128:0);
        dirtyCard(g.index);if(z.duration)wake();
    }
}
void command(int id,int code){
    if(drag.index>=0)return;
    if(job!=Idle){if(id==Scan && code==BN_CLICKED)task.cancel=true;return;}
    if(code==EN_SETFOCUS||code==EN_KILLFOCUS){if(id==DirName)dirty({19,height-170,214,height-134});else dirty({15,65,516,110});return;}
    if(editing!=-2&&id!=Accept&&id!=Back)return;
    if(home){
        if(code!=BN_CLICKED)return;
        if(id==Start)choose();
        else if(id==Recent)settings();
        else if(id==Prev||id==Next){
            shelf=std::clamp(shelf+(id==Next?1:-1),0,shelfPages()-1);layout();
        }else if(id>=Card&&id<Start){
            int index=slot(id>=Forget?id-7:id);
            if(index>=int(library.items.size()))return;
            auto& p=library.items[index];
            if(id>=Forget){
                if(!confirm(T(L"Удалить проект?",L"Delete project?"),T(L"Видео и экспорт останутся на месте.",L"Original video and exports will stay intact."),T(L"Удалить проект",L"Delete project")))return;
                status=DeleteFileW(join(library.root,p.id).c_str())?L"":T(L"Не удалось удалить проект.",L"Could not delete project.");
                library.read();layout();SetFocus(control[Start]);
            }else if(!fingerprintSafe(p.opts)){
                status=T(L"Верните исходное видео на прежнее место: ",L"Restore the original video to: ")+p.opts.path;refresh();
            }else begin(Preview,p.opts,false,&p);
        }
        return;
    }
    switch(id){
    case Home:goHome();break;
    case Commit:saveProject();break;
    case Back:editing=-2;status=T(L"Отменено.",L"Canceled.");update(false);dirty({12,height-170,223,height-92});SetFocus(control[NewDir]);break;
    case NewDir:editFolder(-1);break;
    case RenameDir:if(current>=0)editFolder(current);break;
    case Accept:{
        if(editing==-2)break;
        auto name=str(DirName);
        if(!albums.valid(name,editing)||Folders::fold(name)==L"unfiled"||Folders::fold(name)==L"all frames"){
            status=T(L"Выберите другое имя: без повторов, служебных символов и точек на конце.",L"Choose another name. Avoid duplicates, reserved characters, and trailing periods.");
            refresh();SetFocus(control[DirName]);break;
        }
        int dest=editing;bool moving=editing==-3;editing=-2;
        if(dest>=0)albums.names[dest]=name;
        else {dest=int(albums.names.size());albums.names.push_back(name);}
        if(moving)transfer(dest);
        else {status=T(L"Папка: ",L"Folder: ")+name;filter(dest);update(false);}
        SetFocus(control[Up]);break;
    }
    case DropDir:{
        if(current<0 || !confirm(T(L"Убрать папку?",L"Remove folder?"),T(L"Кадры останутся в разделе «Без папки».",L"Frames will move to Unfiled."),T(L"Убрать папку",L"Remove folder")))break;
        for(auto& i:albums.ids)if(i==current)i=-1;else if(i>current)--i;
        for(auto it=albums.minutes.begin();it!=albums.minutes.end();){
            if(it->second==current)it=albums.minutes.erase(it);
            else {if(it->second>current)--it->second;++it;}
        }
        albums.names.erase(albums.names.begin()+current);filter();
        status=T(L"Папка убрана. Кадры сохранены в подборке.",L"Folder removed. Its frames are still in the collection.");update(false);break;
    }
    case MoveTo:{
        if(!selected())break;
        vector<Choice> options={{T(L"+ Создать папку и переместить…",L"+ Create folder and move…"),albums.names.size()<256},{dirTitle(-1)}};
        for(auto& n:albums.names)options.push_back({n});
        int choice=menu(T(L"Переместить в папку",L"Move to folder"),T(L"Выделено во всех папках: ",L"Selected across folders: ")+to_wstring(selected()),options);
        if(choice==1)editFolder(-3,true);else if(choice>=2)transfer(choice-3);
        break;
    }
    case Archive:{
        int filed=countIn(-2)-countIn(-1);
        int option=menu(T(L"Экспорт ZIP",L"Export ZIP"),T(L"В архиве сохранятся папки и исходное разрешение.",L"Keep the folder structure and original resolution."),{
            {T(L"Все разложенные по папкам",L"All filed frames"),filed>0,to_wstring(filed)},
            {T(L"Только выделенные",L"Selection only"),selected()>0,to_wstring(selected())}},filed?0:1);
        if(option)begin(ZipJob,{},option==2);
        break;
    }
    case RemoveFrames:{
        if(!selected())break;
        int n=bin.remove(gallery.frames);
        status=T(L"Убрано кадров: ",L"Frames removed: ")+to_wstring(n)+T(L". Ctrl+Z — вернуть. Видео и файлы не изменены.",L". Ctrl+Z to restore. Video and exports unchanged.");
        int old=page;
        filter(current);page=min(old,pages()-1);update(false);break;
    }
    case Undo:{
        int n=bin.undo(gallery.frames);
        if(n){status=T(L"Возвращено кадров: ",L"Frames restored: ")+to_wstring(n);filter();update(false);}
        break;
    }
    case Up:filter();break;
    case Older:offset=max(0,offset-rows());update(false);dirty({12,121,223,height-92});break;
    case Newer:offset=min(lastOffset(),offset+rows());update(false);dirty({12,121,223,height-92});break;
    case Count:case From:case Until:
        if(code==EN_CHANGE && !gallery.frames.empty()){
            status=T(L"Чтобы применить новые параметры, нажмите «Собрать кадры». Текущая подборка пока не изменилась.",L"Click “Collect frames” to apply the new settings. The current collection has not changed.");
            refresh();
        }
        break;
    case Open:choose();break;
    case Scan:openNew(gallery.opts.path,true);break;
    case Minute:{
        int choice=menu(T(L"Автосортировка",L"Auto-sort"),T(L"Только кадры без папки. Время от начала видео.",L"Only unfiled frames. Times start at the beginning of the video."),{
            {T(L"По минутам",L"By minute"),true,L"01:00"},
            {T(L"Каждые 10 секунд",L"Every 10 seconds"),true,L"00:10"},
            {T(L"Каждые 30 секунд",L"Every 30 seconds"),true,L"00:30"},
            {T(L"Каждые 5 минут",L"Every 5 minutes"),true,L"05:00"},
            {T(L"На 4 части по числу кадров",L"4 groups by frame count"),true,L"× 4"},
            {T(L"На 8 частей по числу кадров",L"8 groups by frame count"),true,L"× 8"}});
        if(!choice)break;
        const int modes[]={60,10,30,300,-4,-8};
        vector<Tick> times;for(auto& f:gallery.frames)times.push_back(f.removed?-1:f.time);
        if(!albums.sortGroups(times,modes[choice-1],english)){
            status=T(L"Слишком много папок. Уберите лишние.",L"Too many folders. Remove unused ones.");refresh();break;
        }
        offset=0;filter();
        status=T(L"Кадры без папки разложены. Остальные на месте.",L"Unfiled frames sorted. Existing groups unchanged.");update(false);break;
    }
    case Prev:changePage(-1);break;
    case Next:changePage(1);break;
    case All:{bool on=!full();for(int i:visible){gallery.frames[i].picked=on;zoom[i]={};}mark(false);dirty({side,top,width,height-92});break;}
    case Destination:destination();break;
    case Save:if(selected())begin(Images);break;
    case Sheet:{
        int option=menu(T(L"Покадровый лист",L"Contact sheet"),T(L"Один PNG с миниатюрами и временем.",L"One PNG with thumbnails and timecodes."),{
            {T(L"Вся подборка",L"Entire gallery"),true,to_wstring(countIn(-2))},
            {T(L"Только выделенные",L"Selection only"),selected()>0,to_wstring(selected())}});
        if(option)begin(Contact,{},option==2);
        break;
    }
    case Recent:settings();break;
    }
}
HFONT font(int size,int weight){
    return CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
}
void init(HINSTANCE instance) {
    normal=font(15,400);bold=font(15,600);title=font(22,700);small=font(14,400);
    bg=CreateSolidBrush(paper);
    auto add=[&](int id,const wchar_t *txt,DWORD style=BS_OWNERDRAW,const wchar_t* cls=L"BUTTON"){
        control[id]=CreateWindowExW(0,cls,txt,WS_VISIBLE|WS_CHILD|WS_TABSTOP|style,0,0,100,30,
                                     win,(HMENU)(INT_PTR)id,instance,nullptr);
        if(style==BS_OWNERDRAW)SetWindowSubclass(control[id],buttonProc,id,0);
        SendMessageW(control[id],WM_SETFONT,(WPARAM)normal,FALSE);
    };
    add(Open,T(L"Открыть видео",L"Open video"));add(Recent,T(L"Недавние ▾",L"Recent ▾"));
    add(RemoveFrames,L"");add(Undo,L"");
    add(Count,L"16",ES_CENTER|ES_NUMBER,L"EDIT");
    add(From,L"00:00",ES_CENTER|ES_AUTOHSCROLL,L"EDIT");
    add(Until,L"",ES_CENTER|ES_AUTOHSCROLL,L"EDIT");
    add(DirName,L"",ES_AUTOHSCROLL,L"EDIT");
    for(int id:{Count,From,Until,DirName})SendMessageW(control[id],EM_SETLIMITTEXT,id==Count?3:id==DirName?48:16,0);
    SendMessageW(control[Until],EM_SETCUEBANNER,TRUE,(LPARAM)T(L"До конца видео",L"To end of video"));
    SendMessageW(control[DirName],EM_SETCUEBANNER,TRUE,(LPARAM)T(L"Название папки",L"Folder name"));
    add(Scan,T(L"Собрать кадры",L"Collect frames"));add(Minute,T(L"Автосортировка",L"Auto-sort"));
    add(All,T(L"Выделить всё",L"Select all"));add(MoveTo,T(L"Переместить ▾",L"Move ▾"));add(Up,L"↑");
    add(Prev,L"‹");add(Next,L"›");add(Older,L"↑");add(Newer,L"↓");
    add(NewDir,T(L"+ Новая папка",L"+ New folder"));add(RenameDir,T(L"Переименовать",L"Rename"));add(DropDir,T(L"Убрать",L"Remove"));
    add(Accept,T(L"Создать",L"Create"));add(Back,T(L"Отмена",L"Cancel"));
    add(Destination,T(L"Сохранить в…",L"Save to…"));add(Sheet,T(L"Покадровый лист ▾",L"Contact sheet ▾"));add(Save,L"PNG");add(Archive,T(L"Экспорт ZIP ▾",L"Export ZIP ▾"));
    for(int i=Card;i<Last;++i)add(i,L"");
    motionPreference();history.read();
    if(!history.file.empty())library.root=join(fs::path(history.file).parent_path().wstring(),L"Projects");
    library.read();readPrefs();status.clear();
    baseDir=folder(FOLDERID_Downloads);
    filter();DragAcceptFiles(win,TRUE);SetFocus(control[Start]);
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg){
    case WM_CREATE:win=h;init(((CREATESTRUCTW*)lp)->hInstance);return 0;
    case WM_SIZE:if(wp!=SIZE_MINIMIZED){width=LOWORD(lp);height=HIWORD(lp);layout();}return 0;
    case WM_GETMINMAXINFO:{
        auto mm=(MINMAXINFO*)lp;mm->ptMinTrackSize={918,555};return 0;
    }
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:SetBkColor((HDC)wp,white);SetTextColor((HDC)wp,ink);return (LRESULT)editBg;
    case WM_CTLCOLORBTN:SetBkColor((HDC)wp,paper);return (LRESULT)bg;
    case WM_ERASEBKGND:return 1;
    case WM_DRAWITEM:{
        auto d=(DRAWITEMSTRUCT*)lp;
        if(!d||d->CtlType!=ODT_BUTTON)break;
        paintButton(*d);return TRUE;
    }
    case WM_SETTINGCHANGE:motionPreference();break;
    case WM_PAINT:{
        HRGN clip=CreateRectRgn(0,0,0,0);
        int region=clip?GetUpdateRgn(h,clip,FALSE):ERROR;
        PAINTSTRUCT p;HDC dc=BeginPaint(h,&p);
        auto r=p.rcPaint;
        if(!IsRectEmpty(&r)){
            HDC tmp=canvas.get(dc,width,height);
            int state=SaveDC(tmp);
            if(tmp!=dc&&region!=ERROR)SelectClipRgn(tmp,clip);
            else IntersectClipRect(tmp,r.left,r.top,r.right,r.bottom);
            try{draw(tmp,r.top>=height-90 && r.bottom<=height-58);}catch(...){label(tmp,T(L"Ошибка предпросмотра",L"Preview error"),{24,185,width-10,230},bold,ink);}
            RestoreDC(tmp,state);
            if(tmp!=dc)BitBlt(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,tmp,r.left,r.top,SRCCOPY);
        }
        if(clip)DeleteObject(clip);
        EndPaint(h,&p);return 0;
    }
    case WM_COMMAND:command(LOWORD(wp),HIWORD(wp));return 0;
    case WM_LBUTTONDOWN:
        if(home)return 0;
        if(job==Idle&&editing==-2){
            POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            for(auto hit:places)if(PtInRect(&hit.first,p)){if(hit.second!=current||page)filter(hit.second);return 0;}
            for(auto& hit:targets)if(PtInRect(&hit.first,p)&&hit.second<int(gallery.frames.size())){
                SetFocus(h);drag.start(hit.second,p.x,p.y);SetCapture(h);return 0;
            }
            if(gallery.frames.empty()&&p.x>=side&&p.y>top&&p.y<height-93)choose();
        }return 0;
    case WM_MOUSEMOVE:
        if(drag.index>=0){
            POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            auto old=drag;
            handleDrop(p);
            if(drag.moving)SetCursor(LoadCursorW(nullptr,drag.target>=-1?IDC_HAND:IDC_SIZEALL));
            if(old.target!=drag.target||old.moving!=drag.moving){dirtyCard(drag.index);dirty({12,121,223,height-92});bar();}
            return 0;
        }break;
    case WM_LBUTTONUP:releaseCard({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;
    case WM_CANCELMODE:case WM_CAPTURECHANGED:case WM_KILLFOCUS:if(drag.index>=0)cancelGesture();break;
    case WM_MOUSEWHEEL:if(job==Idle&&editing==-2){
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(h,&p);
        int step=GET_WHEEL_DELTA_WPARAM(wp)>0?-1:1;
        if(home){command(step>0?Next:Prev,BN_CLICKED);return 0;}
        if(p.x<side){
            offset=std::clamp(offset+step,0,lastOffset());update(false);dirty({12,121,223,height-92});UpdateWindow(win);
            if(drag.index>=0){handleDrop(p);dirty({12,121,223,height-92});bar();}
        }else if(drag.index>=0)return 0;
        else changePage(step);
    }return 0;
    case WM_DROPFILES:{
        auto f=(HDROP)wp;wchar_t path[32768]{};
        if(job==Idle && editing==-2 && drag.index<0 && DragQueryFileW(f,0,path,32768))openNew(path);
        DragFinish(f);return 0;
    }
    case WM_TIMER:{
        if(wp==motionId)tick();else if(wp==1&&job!=Idle){if(home)dirty({0,height-60,width,height});else bar();}
        return 0;
    }
    case done:finish();return 0;
    case WM_CLOSE:if(job!=Idle){task.cancel=true;exiting=true;}else if(leaveEditor())DestroyWindow(h);return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
int checkRun(int argc,LPWSTR *args){
    if(argc!=5)return 2;
    try{
        Options opts;opts.path=args[2];opts.count=std::stoi(args[3]);
        auto g=preview(opts,task);
        g.frames.front().picked=g.frames.back().picked=true;
        auto dir=nextDir(args[4]);exportFrames(g,dir,task);
        sheet(g.frames,join(dir,L"Sheet.png"),task);
        Folders f;f.reset(int(g.frames.size()));vector<Tick> times;
        for(auto& frame:g.frames)times.push_back(frame.time);
        f.sortMinutes(times);exportZip(g,dir,task,f.paths(),true);
        Library test;test.root=join(dir,L"Projects");test.read();
        if(test.warning||!test.items.empty())return 3;
        Project a,b;Removals hidden;
        g.frames.back().picked=false;
        hidden.remove(g.frames);g.frames.back().picked=true;
        a.capture(g,f,hidden,0,0);
        if(!test.put(a))return 4;
        b.capture(g,f,hidden,-2,0);
        if(!test.put(b)||a.id==b.id||!test.put(a))return 5;
        test.read();if(test.warning||test.items.size()!=2)return 6;
        auto rebuilt=preview(opts,task);
        for(auto& p:test.items){
            if(!p.apply(rebuilt)||p.groups.ids!=f.ids||!rebuilt.frames.front().removed||
               !rebuilt.frames.back().picked||p.location!=(p.id==a.id?0:-2))return 7;
        }
        return 0;
    }catch(...){return 1;}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show){
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 1;
    GdiplusStartupInput cfg;ULONG_PTR token=0;
    if(GdiplusStartup(&token,&cfg,nullptr)!=Ok || FAILED(MFStartup(MF_VERSION))){
        MessageBoxW(nullptr,T(L"Для работы нужны мультимедийные компоненты Windows.",L"Windows media components are required."),L"FrameLeaf",MB_ICONERROR);
        return 1;
    }
    int argc=0; auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    int result=0;
    if(argc>=2 && wstring(argv[1])==L"--check")result=checkRun(argc,argv);
    else {
        INITCOMMONCONTROLSEX c{sizeof(c),ICC_STANDARD_CLASSES}; InitCommonControlsEx(&c);
        WNDCLASSW cls{};cls.hInstance=inst;cls.lpfnWndProc=proc;cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        cls.lpszClassName=L"FrameLeaf.Main";cls.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));
        RegisterClassW(&cls);
        RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
        int w=min<int>(1150,work.right-work.left-20),hh=min<int>(726,work.bottom-work.top-20);
        auto h=CreateWindowW(cls.lpszClassName,T(L"FrameLeaf   /   Кадры из видео",L"FrameLeaf   /   Video frame extractor"),WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
                            work.left+(work.right-work.left-w)/2,work.top+(work.bottom-work.top-hh)/2,w,hh,
                            nullptr,nullptr,inst,nullptr);
        if(!h)return 1;
        ShowWindow(h,show);UpdateWindow(h);
        if(argc>1)openNew(argv[1]);

        MSG msg;
        while(GetMessageW(&msg,nullptr,0,0)>0){
            if(msg.message==WM_LBUTTONDOWN)keyboardMode(false);
            if(msg.message==WM_KEYDOWN){
                if(job==Idle&&!home&&editing==-2&&drag.index<0&&(GetKeyState(VK_CONTROL)&0x8000)){
                    if(msg.wParam=='S'){saveProject();continue;}
                    if(msg.wParam=='W'){goHome();continue;}
                }
                if(msg.wParam==VK_TAB)keyboardMode(true);
                if(drag.index>=0){if(msg.wParam==VK_ESCAPE)cancelGesture();continue;}
                bool input=msg.hwnd==control[Count]||msg.hwnd==control[From]||msg.hwnd==control[Until];
                if(job==Idle&&editing==-2&&!input){
                    if(msg.wParam==VK_DELETE){if(!(msg.lParam&(1L<<30)))command(RemoveFrames,0);continue;}
                    if(msg.wParam=='Z'&&GetKeyState(VK_CONTROL)<0){command(Undo,0);continue;}
                }
                if(msg.wParam==VK_ESCAPE && job!=Idle){task.cancel=true;continue;}
                if(editing!=-2&&(msg.wParam==VK_ESCAPE||msg.wParam==VK_RETURN)){
                    command(msg.wParam==VK_ESCAPE||msg.hwnd==control[Back]?Back:Accept,0);continue;
                }
                if(job==Idle && editing==-2 && msg.wParam=='O'  && (GetKeyState(VK_CONTROL)&0x8000)){choose();continue;}
                if(job==Idle && msg.wParam==VK_RETURN && (msg.hwnd==control[Count]||msg.hwnd==control[From]||msg.hwnd==control[Until])){
                    if(gallery.frames.empty())choose();else openNew(gallery.opts.path,true);
                    continue;
                }
            }
            if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        }
    }
    LocalFree(argv);gallery.frames.clear();pending.frames.clear();
    for(auto font:{normal,bold,title,small})DeleteObject(font);
    DeleteObject(editBg);DeleteObject(bg);MFShutdown();GdiplusShutdown(token);CoUninitialize();
    return result;
}

