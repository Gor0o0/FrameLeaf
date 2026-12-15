#pragma once
#define NOMINMAX
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include "selection.hpp"
#include <objidl.h>
#include <mutex>
#include <shlobj.h>
#include <gdiplus.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <atomic>
#include <memory>
#include <functional>
#include "timeline.hpp"

using Microsoft::WRL::ComPtr;
using namespace Gdiplus;
using std::make_shared;
using std::shared_ptr;
using std::min;
using std::max;

#include "projects.hpp"
struct Frame {
    Tick time;
    shared_ptr<Bitmap> pic;
    bool picked;bool removed=false;
};
struct Gallery {
    Options opts;
    int width=0,height=0;
    vector<Frame> frames;
};
struct Task {
    std::atomic<bool> cancel{false};
    std::atomic<int> progress{0};
    void check() const {if(cancel) throw wstring(T(L"Остановлено.",L"Stopped."));}
};

inline void ok(HRESULT hr,const wchar_t* msg=T(L"Не удалось прочитать видео. Попробуйте MP4 с кодеком H.264.",L"Could not read the video. Try an MP4 with H.264 video.")) {
    if(FAILED(hr)){
        wchar_t n[32]; std::swprintf(n,32,L" (0x%08X)",(unsigned)hr);
        throw wstring(msg)+n;
    }
}
inline wstring fingerprint(const wstring &path) {
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a) || (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        throw wstring(T(L"Файл недоступен. Откройте видео заново.",L"The file is unavailable. Reopen the video."));
    return to_wstring(a.nFileSizeHigh)+L"-"+to_wstring(a.nFileSizeLow)+L"-"+
           to_wstring(a.ftLastWriteTime.dwHighDateTime)+L"-"+to_wstring(a.ftLastWriteTime.dwLowDateTime);
}
inline wstring join(const wstring& dir,const wstring& name){
    return dir+((!dir.empty() && dir.back()==L'\\')?L"":L"\\")+name;
}
inline wstring nextDir(const wstring& base) {
    for(int n=1;n<=9999;n++){
        auto dir=join(base,L"FrameLeaf "+to_wstring(n));
        if(CreateDirectoryW(dir.c_str(),nullptr)) return dir;
        if(GetLastError()!=ERROR_ALREADY_EXISTS) break;
    }
    throw wstring(T(L"Не удалось создать папку. Выберите другую папку с правом записи.",L"Could not create the folder. Choose a folder you can write to."));
}
inline void pngBytes(Bitmap &bmp,const std::function<void(const unsigned char*,size_t)>& consume) {
    const CLSID encoder={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    ComPtr<IStream> stream;
    ok(CreateStreamOnHGlobal(nullptr,TRUE,&stream),T(L"Не удалось выделить память для PNG.",L"Could not allocate memory for the PNG."));
    if(bmp.Save(stream.Get(),&encoder,nullptr)!=Ok)throw wstring(T(L"Не удалось закодировать PNG.",L"Could not encode the PNG."));
    STATSTG stat{}; HGLOBAL block=nullptr;
    ok(stream->Stat(&stat,STATFLAG_NONAME));ok(GetHGlobalFromStream(stream.Get(),&block));
    if(stat.cbSize.HighPart)throw wstring(T(L"Слишком большой PNG.",L"The PNG is too large."));
    auto data=static_cast<const unsigned char*>(GlobalLock(block));
    if(!data)throw wstring(T(L"Недостаточно памяти для PNG.",L"Not enough memory for the PNG."));
    try{consume(data,stat.cbSize.LowPart);}catch(...){GlobalUnlock(block);throw;}
    GlobalUnlock(block);
}
inline void png(Bitmap &bmp,const wstring &path) {
    pngBytes(bmp,[&](const unsigned char *data,size_t size){
    auto file=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)throw wstring(T(L"Не удалось создать файл. Проверьте путь и права.",L"Could not create the file. Check the path and permissions."));
    DWORD written=0;
    bool saved=WriteFile(file,data,DWORD(size),&written,nullptr) && written==size;
    CloseHandle(file);
    if(!saved){DeleteFileW(path.c_str());throw wstring(T(L"PNG не сохранён. Проверьте свободное место.",L"The PNG was not saved. Check available disk space."));}
    });
}
inline std::mutex paintLock;
inline void fit(Graphics &g,Bitmap& src,int x,int y,int w,int h) {
    std::lock_guard<std::mutex> guard(paintLock);
    double k=min(double(w)/src.GetWidth(),double(h)/src.GetHeight());
    int iw=max(1,int(src.GetWidth()*k+.5)),ih=max(1,int(src.GetHeight()*k+.5));
    if(g.DrawImage(&src,x+(w-iw)/2,y+(h-ih)/2,iw,ih)!=Ok)
        throw wstring(T(L"Не удалось нарисовать кадр.",L"Could not draw the frame."));
}
inline void sheet(const vector<Frame>& frames, const wstring& path,Task &task) {
    int count=int(frames.size());
    if(!count) throw wstring(T(L"Нет кадров для листа.",L"No frames for the contact sheet."));
    int cols=columns(count), rows=(count+cols-1)/cols;
    int w,h;
    {std::lock_guard<std::mutex> guard(paintLock);w=frames[0].pic->GetWidth();h=frames[0].pic->GetHeight();}
    int pitchX=w+14, pitchY=h+38;
    Bitmap result(cols*pitchX+14,rows*pitchY+14,PixelFormat32bppRGB);
    if(result.GetLastStatus()!=Ok) throw wstring(T(L"Недостаточно памяти для листа. Уменьшите число кадров.",L"Not enough memory for the contact sheet. Use fewer frames."));
    {
        Graphics g(&result); g.Clear(Color(20,27,34));
        SolidBrush ink(Color(232,241,245)); Gdiplus::Font f(L"Consolas",14,FontStyleRegular,UnitPixel);
        for(int i=0;i<count;i++){
            task.check();
            int x=14+(i%cols)*pitchX,y=14+(i/cols)*pitchY;
            fit(g,*frames[i].pic,x,y,w,h);
            wstring caption=stamp(frames[i].time);
            if(g.DrawString(caption.c_str(),-1,&f,PointF(float(x),float(y+h+5)),&ink)!=Ok)
                throw wstring(T(L"Не удалось подписать лист.",L"Could not label the contact sheet."));
            task.progress=90*(i+1)/count;
        }
    }
    task.check(); png(result,path);
}

struct Decoder {
    static constexpr DWORD video=MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    ComPtr<IMFSourceReader> reader;
    int w=0,h=0,rotation=0;
    LONG stride=0;
    Tick duration=0;
    explicit Decoder(const wstring& path) {
        ComPtr<IMFAttributes> attrs;
        ok(MFCreateAttributes(&attrs,2));
        ok(attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,TRUE));
        ok(MFCreateSourceReaderFromURL(path.c_str(),attrs.Get(),&reader));
        ok(reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS,FALSE));
        ok(reader->SetStreamSelection(video,TRUE),T(L"В файле нет видеодорожки.",L"The file has no video track."));
        ComPtr<IMFMediaType> native;
        if(SUCCEEDED(reader->GetNativeMediaType(video,0,&native)))
            rotation=MFGetAttributeUINT32(native.Get(),MF_MT_VIDEO_ROTATION,0);
        ComPtr<IMFMediaType> type; ok(MFCreateMediaType(&type));
        ok(type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
        ok(type->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32));
        ok(reader->SetCurrentMediaType(video,nullptr,type.Get()),T(L"Кодек не поддерживается. Попробуйте MP4 / H.264.",L"Unsupported codec. Try an MP4 with H.264 video."));
        format();
        PROPVARIANT d{}; 
        if(SUCCEEDED(reader->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE,MF_PD_DURATION,&d))
            && d.vt==VT_UI8) duration=d.uhVal.QuadPart;
        PropVariantClear(&d);
    }
    void format(){
        ComPtr<IMFMediaType> t; ok(reader->GetCurrentMediaType(video,&t));
        UINT32 x=0,y=0;ok(MFGetAttributeSize(t.Get(),MF_MT_FRAME_SIZE,&x,&y));
        GUID sub{};ok(t->GetGUID(MF_MT_SUBTYPE,&sub));
        if(sub!=MFVideoFormat_RGB32 || !x || !y || x>8192 || y>8192 || uint64_t(x)*y>33554432
           || (w && (UINT32(w)!=x || UINT32(h)!=y)))
            throw wstring(T(L"Размер или формат изображения не поддерживается.",L"Unsupported image size or format."));
        w=x;h=y;
        stride=LONG(MFGetAttributeUINT32(t.Get(),MF_MT_DEFAULT_STRIDE,UINT32(-w*4)));
    }
    template<class Callback> void read(Task &task,Callback accept) {
        Tick origin=0,previous=-1;
        bool first=true;
        while(true){
            task.check();
            DWORD flags=0; LONGLONG pts=0;
            ComPtr<IMFSample> s;
            ok(reader->ReadSample(video,0,nullptr,&flags,&pts,&s));
            if(flags&MF_SOURCE_READERF_ERROR) throw wstring(T(L"Ошибка декодирования.",L"Decoding error."));
            if(flags&MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) format();
            if(s){
                if(first){origin=pts;first=false;}
                Tick t=pts-origin;
                if(t<previous || t>9999999*sec) throw wstring(T(L"Нарушена последовательность таймкодов.",L"Timestamps are out of order."));
                if(t!=previous && !accept(t,s.Get())) break;
                previous=t;
            }
            if(flags&MF_SOURCE_READERF_ENDOFSTREAM) break;
        }
    }
    template<class Action> void pixels(IMFSample *s,Action fn){
        ComPtr<IMFMediaBuffer> buf;
        ok(s->ConvertToContiguousBuffer(&buf));
        vector<BYTE> data(size_t(w)*h*4);
        ComPtr<IMF2DBuffer> two;
        BYTE *top=nullptr; LONG pitch=0;
        if(SUCCEEDED(buf.As(&two)) && SUCCEEDED(two->Lock2D(&top,&pitch))){
            if(std::abs(int64_t(pitch))<w*4){two->Unlock2D();throw wstring(T(L"Некорректная строка кадра.",L"Invalid frame row."));}
            for(int y=0;y<h;y++) memcpy(data.data()+size_t(y)*w*4,top+int64_t(y)*pitch,w*4);
            two->Unlock2D();
        } else {
            DWORD len=0; ok(buf->Lock(&top,nullptr,&len));
            pitch=stride;
            auto size=std::abs(int64_t(pitch));
            if(size<w*4 || size*(h-1)+w*4>len){buf->Unlock();throw wstring(T(L"Неполный кадр.",L"Incomplete frame."));}
            if(pitch<0) top+=size*(h-1);
            for(int y=0;y<h;y++) memcpy(data.data()+size_t(y)*w*4,top+int64_t(y)*pitch,w*4);
            buf->Unlock();
        }
        Bitmap b(w,h,w*4,PixelFormat32bppRGB,data.data());
        if(b.GetLastStatus()!=Ok) throw wstring(T(L"Не удалось открыть кадр.",L"Could not open the frame."));
        if(rotation==90 || rotation==180 || rotation==270){
            if(b.RotateFlip(RotateFlipType(rotation/90))!=Ok) throw wstring(T(L"Ошибка поворота кадра.",L"Could not rotate the frame."));
        }
        fn(b);
    }
};

inline void visit(const Options& opts,const vector<Tick>& times,Task& task,int startPercent,
                  std::function<void(int,Bitmap&)> action){
    if(times.empty()) throw wstring(T(L"Нет выбранных кадров.",L"No frames selected."));
    if(fingerprint(opts.path)!=opts.fingerprint) throw wstring(T(L"Видео изменилось. Соберите кадры заново.",L"The video has changed. Collect the frames again."));
    Decoder d(opts.path);
    size_t i=0;
    d.read(task,[&](Tick t,IMFSample *s){
        task.progress=startPercent+int((99-startPercent)*t/max<Tick>(1,times.back()));
        if(t>times[i]) throw wstring(T(L"Таймкоды изменились. Откройте файл заново.",L"Timestamps have changed. Reopen the file."));
        if(t==times[i]){
            d.pixels(s,[&](Bitmap &b){action(int(i),b);});
            i++;
        }
        return i<times.size();
    });
    if(i!=times.size()) throw wstring(T(L"Не удалось прочитать все отмеченные кадры.",L"Could not read all the selected frames."));
}
inline Gallery preview(Options opts,Task &task){
    Gallery out;
    wstring id=fingerprint(opts.path);
    if(!opts.fingerprint.empty() && opts.fingerprint!=id)
        throw wstring(T(L"Файл изменился. Откройте его как новое видео.",L"The file has changed. Open it as a new video."));
    opts.fingerprint=id;
    out.opts=opts;
    vector<Tick> index;
    {
        Decoder d(opts.path);
        d.read(task,[&](Tick t, IMFSample*){
            Tick span=opts.to?opts.to:d.duration;
            if(span>0)task.progress=int(min<Tick>(49,50*t/span));
            if(opts.to && t>=opts.to) return false;
            if(t>=opts.from) index.push_back(t);
            return true;
        });
    }
    auto times=sample(index,opts.from,opts.to?opts.to:std::numeric_limits<Tick>::max(),opts.count);
    if(times.empty()) throw wstring(T(L"В этом интервале нет кадров. Проверьте начало и конец.",L"No frames in this range. Check the start and end times."));
    visit(opts,times,task,50,[&](int i,Bitmap& b){
        out.width=b.GetWidth();out.height=b.GetHeight();
        double k=min(320./out.width,260./out.height);
        int w=max(132,int(k*out.width+.5)), h=max(1,int(k*out.height+.5));
        auto thumb=make_shared<Bitmap>(w,h,PixelFormat32bppRGB);
        Graphics g(thumb.get());
        g.Clear(Color(20,27,34));g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
        fit(g,b,0,0,w,h);
        out.frames.push_back({times[i],thumb,std::find(opts.chosen.begin(),opts.chosen.end(),times[i])!=opts.chosen.end()});
    });
    return out;
}
inline void exportFrames(const Gallery& gallery,const wstring& dir, Task& task) {
    vector<Tick> times;
    vector<int> ids;
    for(int i=0;i<int(gallery.frames.size());i++) if(included(gallery.frames[i],true)){
        ids.push_back(i);times.push_back(gallery.frames[i].time);
    }
    visit(gallery.opts,times,task,0,[&](int i,Bitmap& b){png(b,join(dir,frameName(ids[i],times[i])));});
}
