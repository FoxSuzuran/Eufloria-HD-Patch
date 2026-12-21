#include "patch.hpp"
#include <d2d1.h>
#include <dwrite_3.h>
#include <commctrl.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <wrl/client.h>
#include <memory>

using Microsoft::WRL::ComPtr;
using namespace D2D1;
wstring failure();
namespace {
constexpr int width=560,height=312;
constexpr UINT update=WM_APP+1,finished=WM_APP+2;
constexpr UINT_PTR tick=1,scan=2;
constexpr int ink=0x203F4C,muted=0x526E7A,teal=0x24796F,paper=0xF5F9FA;
enum Button { Language=1,Browse,Primary,Restore,More };
struct Box {int x,y,w,h;};
constexpr Box bounds[]={{43,156,362,24},{445,18,83,30},{426,147,102,42},
                        {32,242,318,46},{362,242,166,46},{482,242,46,46}};

struct Canvas {
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory2> type;
    ComPtr<IDWriteRenderingParams2> textParams;
    ComPtr<IDWriteInMemoryFontFileLoader> loader;
    ComPtr<IDWriteFontCollection1> chinese;
    ComPtr<ID2D1DCRenderTarget> dc;
    ComPtr<ID2D1SolidColorBrush> brush;
    void init() {
        check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory2),reinterpret_cast<IUnknown**>(type.GetAddressOf())));
        check(type->CreateCustomRenderingParams(1.8f,1.f,1.3f,0.f,DWRITE_PIXEL_GEOMETRY_FLAT,
            DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,DWRITE_GRID_FIT_MODE_ENABLED,&textParams));
        ComPtr<IDWriteFontCollection> system;
        UINT32 index;
        BOOL available;
        check(type->GetSystemFontCollection(&system));
        check(system->FindFamilyName(L"Microsoft YaHei UI",&index,&available));
        if(available) return;
        ComPtr<IDWriteFactory5> fonts;
        if(FAILED(type.As(&fonts))) return;
        ComPtr<IDWriteFontSetBuilder1> builder;
        ComPtr<IDWriteFontFile> file;
        ComPtr<IDWriteFontSet> set;
        auto bytes=resource(106);
        check(fonts->CreateInMemoryFontFileLoader(&loader));
        check(fonts->RegisterFontFileLoader(loader.Get()));
        check(loader->CreateInMemoryFontFileReference(fonts.Get(),bytes.data(),UINT32(bytes.size()),nullptr,&file));
        check(fonts->CreateFontSetBuilder(&builder));
        check(builder->AddFontFile(file.Get()));
        check(builder->CreateFontSet(&set));
        check(fonts->CreateFontCollectionFromFontSet(set.Get(),&chinese));
    }
    ~Canvas() {
        chinese.Reset();
        if(loader) type->UnregisterFontFileLoader(loader.Get());
    }
    void begin(HDC h,RECT rect,int dpi,int bg) {
        if(!dc) {
            auto props=RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE));
            check(factory->CreateDCRenderTarget(&props,&dc));
            dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            dc->SetTextRenderingParams(textParams.Get());
            check(dc->CreateSolidColorBrush(ColorF(0),&brush));
        }
        check(dc->BindDC(h,&rect));
        dc->SetDpi(float(dpi),float(dpi)); dc->BeginDraw(); dc->Clear(ColorF(bg));
    }
    void end() {
        auto result=dc->EndDraw();
        if(result==D2DERR_RECREATE_TARGET) {brush.Reset();dc.Reset();} else check(result);
    }
    ID2D1SolidColorBrush* color(int rgb,float opacity=1) {brush->SetColor(ColorF(rgb,opacity));return brush.Get();}
    void rect(float x,float y,float w,float h,float r,int rgb,bool stroke=false) {
        auto shape=RoundedRect(RectF(x,y,x+w,y+h),r,r);
        if(stroke) dc->DrawRoundedRectangle(shape,color(rgb)); else dc->FillRoundedRectangle(shape,color(rgb));
    }
    void circle(float x,float y,float r,int rgb,bool ring=false) {
        auto shape=Ellipse(Point2F(x,y),r,r);
        if(ring) dc->DrawEllipse(shape,color(rgb)); else dc->FillEllipse(shape,color(rgb));
    }
    void line(float x,float y,float a,float b,int rgb,float weight=1) {
        dc->DrawLine(Point2F(x,y),Point2F(a,b),color(rgb),weight);
    }
    void text(wstring_view s,float x,float y,float w,float h,float px,int rgb,bool bold=false,bool center=false) {
        ComPtr<IDWriteTextFormat> format;
        bool zh=std::any_of(s.begin(),s.end(),[](wchar_t c){return c>=0x3400 && c<=0x9fff;});
        auto face=zh?(chinese?L"Eufloria SC":L"Microsoft YaHei UI"):L"Segoe UI";
        auto weight=bold?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL;
        check(type->CreateTextFormat(face,zh?chinese.Get():nullptr,
            weight,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,
            px,english?L"en-US":L"zh-CN",&format));
        format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        if(center) format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        dc->DrawText(s.data(),UINT(s.size()),format.Get(),RectF(x,y,x+w,y+h),color(rgb),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    void leaf(float x,float y,float angle,float length,int rgb) {
        dc->SetTransform(Matrix3x2F::Rotation(angle,Point2F(x,y)));
        dc->FillEllipse(Ellipse(Point2F(x,y-length*.5f),length*.19f,length*.53f),color(rgb));
        dc->SetTransform(Matrix3x2F::Identity());
    }
    void header() {
        dc->PushAxisAlignedClip(RectF(0,0,width,102),D2D1_ANTIALIAS_MODE_ALIASED);
        rect(0,0,width,102,0,0xE6F3F2);
        circle(395,139,94,0xC1E3E0,true);
        circle(395,139,72,0xCCE9E5);
        circle(395,139,64,0xB0DBD4);
        circle(395,139,57,0xA0D2CA,true);
        circle(297,98,3,0x8EC8C1); circle(438,31,2,0x8EC8C1);
        circle(480,97,5,0x8AC0C8); circle(506,78,2,0x8AC0C8);
        circle(316,43,8,0xB4D9E2); circle(320,40,2,0xE8F8FA);
        // A forked seedling on the planet, drawn entirely in DIPs.
        line(377,80,372,54,teal,2); line(372,54,378,36,teal,1.6f);
        line(373,59,356,47,teal,1.5f); line(375,69,392,56,teal,1.5f);
        leaf(377,39,30,21,0x4A9B90); leaf(376,42,-23,18,0x7ABCB0);
        leaf(358,49,-61,17,0x4A9B90); leaf(360,49,0,12,0x74B4AC);
        leaf(390,58,62,17,0x4A9B90); leaf(390,58,6,13,0x7ABCB0);
        line(426,84,437,68,0x528E98,1.5f);leaf(436,70,-12,13,0x80BBC3);leaf(436,70,57,14,0x528E98);
        leaf(329,73,-57,9,0x4E9C95); leaf(329,73,4,9,0x78BCAB); circle(329,74,2,teal);
        leaf(418,41,46,8,0x4E9C95); leaf(418,41,110,8,0x8BC9B6); circle(417,42,1.8f,teal);
        dc->PopAxisAlignedClip();
        text(L"Eufloria HD",31,26,245,48,32,ink,true);
        rect(226,40,65,23,11,0xD1EAE6);
        text(wstring(L"v")+version,226,39,65,24,12,teal,true,true);
    }
};
struct Window {
    HWND hwnd{},edit{},buttons[6]{};
    HFONT font{};
    int dpi=96,percent=0;
    bool busy=false,launch=false,error=false;
    Detection state;
    wstring detail;
    std::unique_ptr<Progress> progress;
    std::thread worker;
    std::mutex messages;
    wstring message;
    int value=0;
    Canvas render;
    float hover[6]{};
    Path dir() const {
        wchar_t path[32768]{}; GetWindowTextW(edit,path,std::size(path));
        wstring s(path);
        auto start=s.find_first_not_of(L" \t\"");
        return start==wstring::npos?Path{}:Path(s.substr(start,s.find_last_not_of(L" \t\"")-start+1));
    }
    int px(int n) const {return MulDiv(n,dpi,96);}
    bool hasMore() const {
        return !busy && !state.installed.empty() && !state.interrupted;
    }
    void layoutButtons() {
        for(int i=Primary;i<=More;i++) {
            auto [x,y,w,h]=bounds[i];
            if(i==Primary && hasMore()) w-=58;
            if(i==Restore && hasMore()) x-=58;
            MoveWindow(buttons[i],px(x),px(y),px(w),px(h),TRUE);
        }
        ShowWindow(buttons[More],hasMore()?SW_SHOWNA:SW_HIDE);
    }
    void position() {
        RECT r{0,0,px(width),px(height)};
        AdjustWindowRectExForDpi(&r,GetWindowLongW(hwnd,GWL_STYLE),FALSE,0,dpi);
        SetWindowPos(hwnd,nullptr,0,0,r.right-r.left,r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        if(font) DeleteObject(font);
        font=CreateFontW(-px(16),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        SendMessageW(edit,WM_SETFONT,WPARAM(font),TRUE);
        for(int i=0;i<Primary;i++) {
            auto [x,y,w,h]=bounds[i];
            MoveWindow(i?buttons[i]:edit,px(x),px(y),px(w),px(h),TRUE);
        }
        layoutButtons();
        InvalidateRect(hwnd,nullptr,FALSE);
    }
    void caption(int id,const wchar_t* s) {SetWindowTextW(buttons[id],s); InvalidateRect(buttons[id],nullptr,FALSE);}
    void refresh() {
        caption(Language,tr(L"English",L"简体中文"));
        caption(Browse,tr(L"浏览…",L"Browse…"));
        caption(Restore,busy?tr(L"取消",L"Cancel"):tr(L"还原原版",L"Restore"));
        caption(More,tr(L"更多选项",L"More options"));
        EnableWindow(buttons[More],hasMore());
        const wchar_t* main=tr(L"安装补丁",L"Install patch");
        if(busy) main=tr(L"正在处理…",L"Working…");
        else if(state.interrupted) main=tr(L"恢复中断的操作",L"Recover files");
        else if(launch) main=tr(L"启动游戏",L"Launch game");
        else if(state.installed==version) main=tr(L"重新安装",L"Reinstall");
        else if(!state.installed.empty()) main=tr(L"更新补丁",L"Update patch");
        caption(Primary,main);
        EnableWindow(edit,!busy); EnableWindow(buttons[Browse],!busy); EnableWindow(buttons[Language],!busy);
        EnableWindow(buttons[Primary],!busy && (state.supported || state.interrupted));
        EnableWindow(buttons[Restore],busy?(percent<98 && !progress->cancelled):(state.backup && !state.interrupted));
        layoutButtons();
        InvalidateRect(hwnd,nullptr,FALSE);
    }
    void inspect() {
        if(busy) return;
        state=detect(dir()); detail.clear(); launch=error=false; refresh();
    }
    void init() {
        render.init(); dpi=GetDpiForWindow(hwnd);
        edit=CreateWindowExW(0,L"EDIT",findGame().c_str(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,
                            0,0,0,0,hwnd,HMENU(20),nullptr,nullptr);
        for(int i=1;i<=More;i++) buttons[i]=CreateWindowExW(0,L"BUTTON",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
                        0,0,0,0,hwnd,HMENU(INT_PTR(i)),nullptr,nullptr);
        position(); inspect();
        SetFocus(buttons[Primary]);
        SetTimer(hwnd,tick,40,nullptr);
    }
    void paint(HDC h) {
        RECT area; GetClientRect(hwnd,&area);
        render.begin(h,area,dpi,paper);
        render.header();
        render.text(tr(L"游戏安装目录",L"Game folder"),32,112,300,26,english?16:17,ink);
        render.rect(32,147,383,42,7,0xFFFFFF);
        render.rect(32.5f,147.5f,382,41,7,GetFocus()==edit?teal:0xC9DADE,true);
        if(busy) {
            render.text(detail,32,191,440,30,15,muted);
            render.text(to_wstring(percent)+L"%",476,191,52,30,15,teal,false,true);
            render.rect(32,222,496,4,2,0xDAE7E9);
            render.rect(32,222,4.96f*percent,4,2,teal);
        } else {
            wstring s=detail;
            if(s.empty()) {
                if(state.interrupted) s=tr(L"上次安装中断，请先恢复文件。",L"Recover the interrupted installation first.");
                else if(!state.supported) s=tr(L"请选择包含 EufloriaHD.exe 的目录。",L"Select the folder containing EufloriaHD.exe.");
                else if(state.installed.empty()) s=tr(L"已识别 Steam 版 1.2.1.531",L"Steam 1.2.1.531 detected");
                else s=tr(L"已安装 v",L"Installed v")+state.installed;
            }
            int accent=error?0xA34038:state.supported && !state.interrupted?teal:0xA46436;
            render.circle(38,215,4,accent);
            render.text(s,51,192,478,46,16,accent);
        }
        render.end();
    }
    void paintButton(const DRAWITEMSTRUCT& item) {
        int i=item.CtlID;
        float w=item.rcItem.right*96.f/dpi, h=item.rcItem.bottom*96.f/dpi;
        bool on=!(item.itemState&ODS_DISABLED),primary=i==Primary;
        float t=(item.itemState&ODS_SELECTED)?1: hover[i];
        auto mix=[&](int a,int b){int out=0; for(int s:{0,8,16}) out|=int(((a>>s)&255)*(1-t)+((b>>s)&255)*t)<<s;return out;};
        render.begin(item.hDC,item.rcItem,dpi,i==Language?0xE6F3F2:paper);
        int bg=primary?(on?mix(teal,0x145C56):0xAEC9C9):mix(0xFFFFFF,0xDFEEEF);
        render.rect(.5f,.5f,w-1,h-1,7,bg);
        if(!primary) render.rect(.5f,.5f,w-1,h-1,7,0xC9DCDD,true);
        if(item.itemState&ODS_FOCUS && !(item.itemState&ODS_NOFOCUSRECT)) render.rect(3,3,w-6,h-6,5,primary?0xAADFD5:teal,true);
        if(i==More) {
            for(int dx:{-7,0,7}) render.circle(w/2+dx,h/2,1.9f,ink);
        } else {
            wchar_t label[96]; GetWindowTextW(item.hwndItem,label,std::size(label));
            float size=i==Language?14:english?16:18;
            render.text(label,0,0,w,h,size,primary?0xFFFFFF:!on?0x93A8AE:i==Language?teal:ink,false,true);
        }
        render.end();
    }
    void animate() {
        POINT pt; GetCursorPos(&pt);
        HWND hot=WindowFromPoint(pt);
        for(int i=1;i<=More;i++) {
            float end=buttons[i]==hot && IsWindowEnabled(hot)?1:0;
            if(hover[i]==end) continue;
            hover[i]+=std::clamp(end-hover[i],-.33f,.33f);
            InvalidateRect(buttons[i],nullptr,FALSE);
        }
    }
    void browse() {
        ComPtr<IFileOpenDialog> dialog;
        check(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog)));
        check(dialog->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_DONTADDTORECENT));
        dialog->SetTitle(tr(L"选择 Eufloria HD 安装目录",L"Select the Eufloria HD folder"));
        if(dialog->Show(hwnd)!=S_OK) return;
        ComPtr<IShellItem> folder;
        check(dialog->GetResult(&folder));
        PWSTR path=nullptr; check(folder->GetDisplayName(SIGDN_FILESYSPATH,&path));
        SetWindowTextW(edit,path); CoTaskMemFree(path); KillTimer(hwnd,scan); inspect();
    }
    void post(int n,const wstring& text,bool complete=false) {
        std::lock_guard lock(messages); value=n; message=text;
        PostMessageW(hwnd,complete?finished:update,0,0);
    }
    void start(Mode mode) {
        Path path=dir();
        KillTimer(hwnd,scan);
        progress=std::make_unique<Progress>();
        progress->show=[this](int n,const wstring& s){post(n,s);};
        busy=true; error=false; percent=0; launch=false;
        detail=tr(L"检查游戏文件…",L"Checking files…"); refresh();
        worker=std::thread([this,mode,path] {
            try {
                Com com;
                auto done=apply(path,mode,*progress);
                post(mode==Mode::install || mode==Mode::rebuild?100:101,done,true);
            } catch(...) { post(-1,failure(),true); }
        });
    }
    void receive(bool complete) {
        if(complete) worker.join();
        { std::lock_guard lock(messages); percent=value;detail=message; }
        if(complete) {
            busy=false; error=percent<0 && !progress->cancelled; launch=percent==100;
            state=detect(dir()); refresh(); SetFocus(buttons[Primary]);
        } else {
            if(percent>=98) EnableWindow(buttons[Restore],FALSE);
            InvalidateRect(hwnd,nullptr,FALSE);
        }
    }
    void cancel() {
        if(percent<98) { progress->cancelled=true; caption(Restore,tr(L"取消中…",L"Cancelling…")); EnableWindow(buttons[Restore],FALSE); }
    }
    void action(int id) {
        if(busy) { if(id==Restore) cancel(); return; }
        if(id==Language) {english=!english; detail.clear();error=false;refresh();}
        else if(id==Browse) browse();
        else if(id==Restore) start(Mode::restore);
        else if(id==More && hasMore()) {
            HMENU menu=CreatePopupMenu();
            AppendMenuW(menu,MF_STRING,1,tr(L"完整重建",L"Full rebuild"));
            RECT r; GetWindowRect(buttons[More],&r);
            int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTALIGN,r.right,r.bottom,0,hwnd,nullptr);
            DestroyMenu(menu);
            if(choice==1) start(Mode::rebuild);
        }
        else if(id==Primary) {
            if(launch) {
                auto path=dir();
                require(INT_PTR(ShellExecuteW(hwnd,L"open",(path/exeName).c_str(),nullptr,path.c_str(),SW_SHOWNORMAL))>32,
                    tr(L"请从 Steam 启动游戏。",L"Launch the game from Steam."));
                DestroyWindow(hwnd);
            } else start(state.interrupted?Mode::recover:Mode::install);
        }
    }
    LRESULT handle(UINT msg,WPARAM w,LPARAM l) {
        switch(msg) {
        case WM_CREATE: init(); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: { PAINTSTRUCT ps; HDC h=BeginPaint(hwnd,&ps); paint(h); EndPaint(hwnd,&ps); return 0; }
        case WM_DRAWITEM: paintButton(*reinterpret_cast<DRAWITEMSTRUCT*>(l)); return TRUE;
        case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT:
            SetTextColor(HDC(w),RGB(32,63,76)); SetBkColor(HDC(w),RGB(255,255,255));return LRESULT(GetStockObject(WHITE_BRUSH));
        case WM_DPICHANGED: {
            dpi=HIWORD(w); auto r=reinterpret_cast<RECT*>(l);
            SetWindowPos(hwnd,nullptr,r->left,r->top,0,0,SWP_NOSIZE|SWP_NOZORDER);position();return 0;
        }
        case WM_TIMER: if(w==scan) {KillTimer(hwnd,scan);inspect();} else animate(); return 0;
        case WM_COMMAND:
            if(LOWORD(w)==20) {
                if(HIWORD(w)==EN_CHANGE && !busy) {
                    launch=false;
                    for(int i=Primary;i<=More;i++) EnableWindow(buttons[i],FALSE);
                    SetTimer(hwnd,scan,220,nullptr);
                }
                if(HIWORD(w)==EN_SETFOCUS || HIWORD(w)==EN_KILLFOCUS) InvalidateRect(hwnd,nullptr,FALSE);
            } else if(HIWORD(w)==BN_CLICKED) action(LOWORD(w));
            return 0;
        case update: case finished: receive(msg==finished);return 0;
        case WM_CLOSE: if(busy) cancel(); else DestroyWindow(hwnd);return 0;
        case WM_DESTROY: if(font) DeleteObject(font);PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(hwnd,msg,w,l);
    }
};
LRESULT CALLBACK wndProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
    auto app=reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(msg==WM_NCCREATE) {
        app=static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        app->hwnd=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(app));
    }
    if(!app) return DefWindowProcW(hwnd,msg,w,l);
    try {return app->handle(msg,w,l);}
    catch(...) {MessageBoxW(hwnd,failure().c_str(),L"Eufloria HD Patch",MB_ICONERROR);return msg==WM_CREATE?-1:0;}
}
}
int gui() {
    Window app;
    WNDCLASSW wc{};
    wc.lpfnWndProc=wndProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"EufloriaHD.Patch";
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(10));
    require(RegisterClassW(&wc),L"RegisterClass");
    auto title=wstring(L"Eufloria HD Patch  ·  v")+version;
    HWND hwnd=CreateWindowW(wc.lpszClassName,title.c_str(),WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN,
                CW_USEDEFAULT,CW_USEDEFAULT,width,height,nullptr,nullptr,wc.hInstance,&app);
    if(!hwnd) return 1;
    RECT r,area;GetWindowRect(hwnd,&r);SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    SetWindowPos(hwnd,nullptr,(area.right+area.left-r.right+r.left)/2,(area.bottom+area.top-r.bottom+r.top)/2,0,0,SWP_NOSIZE|SWP_NOZORDER);
    ShowWindow(hwnd,SW_SHOW);UpdateWindow(hwnd);
    MSG m;
    while(GetMessageW(&m,nullptr,0,0)>0) {
        if(m.message==WM_KEYDOWN && m.wParam==VK_ESCAPE) {SendMessageW(hwnd,WM_CLOSE,0,0);continue;}
        if(m.message==WM_KEYDOWN && m.wParam==VK_RETURN) {
            HWND focus=GetFocus();
            auto target=focus==app.edit || focus==hwnd?app.buttons[Primary]:focus;
            if(IsWindowEnabled(target)) SendMessageW(target,BM_CLICK,0,0);
            continue;
        }
        if(m.message==WM_KEYDOWN && m.wParam==VK_TAB) {
            SetFocus(GetNextDlgTabItem(hwnd,GetFocus(),GetKeyState(VK_SHIFT)<0));continue;
        }
        TranslateMessage(&m); DispatchMessageW(&m);
    }
    if(app.worker.joinable()) app.worker.join();
    return 0;
}
