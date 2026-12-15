#pragma once
Library library;
Project resume;
wstring activeId;
bool home=true, loadingProject=false, sameSet=false, oldSession=false;
int shelf=0;
int capacity(){return std::clamp((height-208)/72,1,7);}
int startX(){return max(24,(width-920)/2);}
int shelfPages(){return max(1,(int(library.items.size())+capacity()-1)/capacity());}
int slot(int id){return shelf*capacity()+id-Card;}
void homeControls(bool* shown,bool* enabled,bool busy,bool edit){
    for(int id=Card;id<Last;++id)enabled[id]=shown[id]=false;
    if(home){
        for(int id=Open;id<Last;++id)shown[id]=enabled[id]=false;
        for(int id:{Recent,Start}){shown[id]=true;enabled[id]=!busy;}
        if(busy)shown[Scan]=enabled[Scan]=true;
        for(int i=0;i<capacity()&&slot(Card+i)<int(library.items.size());++i){
            auto& p=library.items[slot(Card+i)];
            shown[Card+i]=shown[Forget+i]=true;
            enabled[Card+i]=enabled[Forget+i]=!busy;
            set(Card+i,leaf(p.opts.path));set(Forget+i,L"×");
        }
        shown[Prev]=shown[Next]=shelfPages()>1;
        enabled[Prev]=!busy&&shelf>0;enabled[Next]=!busy&&shelf+1<shelfPages();
    }else{
        enabled[Commit]=enabled[Home]=!busy&&!edit;shown[Commit]=shown[Home]=true;
    }
}
void paintProject(HDC dc,int id,RECT r,COLORREF text){
    if(slot(id)>=int(library.items.size()))return;
    auto& p=library.items[slot(id)];
    int y=r.top,x=r.right;
    box(dc,{16,y+11,58,y+51},mint,12);
    for(int k=0;k<3;++k)box(dc,{26+k*8,y+20,32+k*8,y+42},teal,4);
    label(dc,leaf(p.opts.path),{74,y+5,x-209,y+31},bold,text);
    auto summary=shortTime(p.opts.from)+L" – "+(p.opts.to?shortTime(p.opts.to):T(L"конец",L"end"))+
        T(L"     ·     Кадры: ",L"     ·     Frames: ")+to_wstring(p.remaining())+
        T(L"     ·     Папки: ",L"     ·     Folders: ")+to_wstring(p.groups.names.size())+
        T(L"     ·     Выбрано: ",L"     ·     Selected: ")+to_wstring(p.opts.chosen.size());
    label(dc,summary,{74,y+29,x-187,y+56},small,muted);
    label(dc,p.date,{x-182,y+5,x-37,y+30},small,muted,DT_RIGHT);
    label(dc,T(L"Открыть  ›",L"Open  ›"),{x-183,y+28,x-37,y+55},bold,teal,DT_RIGHT);
}
void drawHome(HDC dc){
    int x=startX(),end=width-x;
    label(dc,T(L"Мои проекты",L"My projects"),{x,74,end-224,107},title,ink);
    label(dc,history.enabled?T(L"Автосохранение включено   ·   Видео остаются на своём месте",L"Autosave on   ·   Videos stay in their original location"):
        T(L"Автосохранение выключено   ·   Сохраняйте вручную",L"Autosave off   ·   Save projects manually"),{x,105,end-220,133},small,muted);
    if(library.items.empty()){
        int y=(height+65)/2;
        box(dc,{x,147,end,height-63},white,24);
        for(int k=0;k<3;++k)box(dc,{width/2-54+k*36,y-63-k*4,width/2-13+k*36,y-24-k*4},k==2?teal:k==1?RGB(114,197,173):mint,9);
        label(dc,T(L"Начните с видео",L"Start with a video"),{x,y-11,end,y+25},title,ink,DT_CENTER);
        label(dc,T(L"Перетащите ролик сюда или нажмите «Новый проект».",L"Drop a video here or choose New project."),{x,y+28,end,y+55},normal,muted,DT_CENTER);
    }
    if(shelfPages()>1)label(dc,to_wstring(shelf+1)+L" / "+to_wstring(shelfPages()),{end-130,height-52,end-40,height-18},normal,ink,DT_CENTER);
    auto note=job==Preview?T(L"Открываю видео…  ",L"Opening video…  ")+to_wstring(int(task.progress))+L"%":status;
    if(note.empty()&&library.warning)note=T(L"Не все проекты удалось прочитать. Проверьте папку проектов.",L"Some projects could not be read. Check the projects folder.");
    if(note.empty()&&!library.items.empty())note=T(L"Последние изменения сверху. Нажмите на проект, чтобы продолжить.",L"Most recently changed first. Click a project to resume.");
    label(dc,note,{x,height-56,end-180,height-11},small,muted);
}
