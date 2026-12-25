#include "glide.cpp"
#include <iostream>
#include <sstream>

using namespace glide;
namespace {
int assertions=0;
void check(bool value,const char* description) { if(!value) throw std::runtime_error(description); assertions++; }
Frame frame(double t,double x,double y,int count) { Frame f; f.time=t; f.count=f.reported=count; for(int i=0;i<count;i++) f.contacts[i]={uint32_t(i),x+.02*i,y}; return f; }
// Distances left to travel, in video pixels. See RESEARCH.md for the source,
// frame numbers, extraction method and the limits of this comparison.
void referenceReplay(bool csv=false) {
    const std::vector<int> traces[]={
        {749,581,446,320,245,187,143,109,89,68,52,40},
        {790,614,539,387,296,226,173,123,94,72,55,42,37,26,20,15,11,8,7,5,3}
    };
    if(csv) std::cout<<"direction,frame,seconds,observed_px,modeled_px\n";
    constexpr double pitch=1114+40, fps=30;
    double error=0,worst=0;
    int samples=0;
    for(int j=0;j<2;j++) {
        const auto& trace=traces[j]; const int sign=j ? 1 : -1;
        ReleaseMotion curve;
        curve.begin(sign*(1-trace.front()/pitch),sign,sign*fps*(trace[0]-trace[1])/pitch,0);
        for(size_t i=0;i<trace.size();i++) {
            const double remaining=(1-sign*curve.value(i/fps))*pitch;
            if(csv) std::cout<<(j ? "right" : "left")<<','<<i+(j ? 113 : 77)<<','<<i/fps<<','<<trace[i]<<','<<remaining<<'\n';
            if(i<2) continue; // The first pair seeds position and estimates speed.
            double deviation=std::abs(trace[i]-remaining);
            error+=deviation; worst=std::max(worst,deviation); samples++;
        }
    }
    if(csv) return;
    std::cout<<"Reference replay: "<<samples<<" points, mean absolute error="<<error/samples<<" px, maximum="<<worst<<" px\n";
    check(error/samples<10 && worst<65,"release stays close to both recorded default Spaces transitions");
}
void unitTests() {
    referenceReplay();
    for(double hz:{60.,90.,120.,144.,240.}) {
        const double frameTime=1/hz;
        check(presentationLead(0,frameTime)==0 && presentationLead(1e-8,frameTime)<1e-12,"presentation timing preserves initial position and velocity");
        check(std::abs(presentationLead(4*frameTime,frameTime)-frameTime)<1e-12,"presentation lead matches one display refresh");
        check(presentationLead(1,frameTime)<=frameTime,"late callbacks cannot build up a backlog of predicted motion");
    }
    check(presentationLead(.1,0)==0,"missing compositor timing falls back to elapsed time");
    check(sizeof(HIDP_VALUE_CAPS)==72,"HID descriptor layout");
    check(sizeof(RAWINPUTHEADER)==24,"x64 raw input header");
    check(destination(-.05,-3)==1,"flick commits"); check(destination(-.05,0)==0,"short slow drag cancels");
    check(destination(-.4,4)==0,"reversing velocity cancels forward intent");
    check(destination(.6,0)==-1,"right swipe selects previous");
    for(double position:{-.95,-.7,-.3,-.05,.15,.7}) for(double target:{-1.,0.,1.}) for(double velocity:{-5.,0.,5.}) {
        ReleaseMotion motion; motion.begin(position,target,velocity,10);
        check(motion.duration()<.94,"two-page travel finishes in bounded time");
        double prior=position;
        for(int i=0;i<=20;i++) {
            double value=motion.value(10+motion.duration()*i/20.);
            check(value>=std::min(position,target)-.015 && value<=std::max(position,target)+.015,"opposing momentum has a bounded excursion");
            if(velocity*(target-position)>=0) check((value-prior)*(target-position)>=-1e-8,"forward release stays monotonic");
            if(i) check(std::abs(value-prior)/(motion.duration()/20)<=std::max(6.5,std::abs(velocity))+.001,"release does not fast-forward beyond the speed budget");
            prior=value;
        }
        check(std::abs(motion.value(10+motion.duration()+.001)-target)<1e-12,"exact release endpoint");
    }
    CommitIntent intent;
    check(intent.update(-.08,-3)==1,"velocity projects commit during the drag");
    check(intent.update(-.24,0)==1,"intent survives small velocity changes");
    check(intent.update(-.22,2)==0,"deliberate reversal cancels projected intent");
    check(intent.update(-.08,0)==0,"short stationary drag does not commit");
    ReleaseMotion almostDone; almostDone.begin(-.97,-1,0,0);
    check(almostDone.duration()<.040,"nearly complete drag has no long release dwell");
    ReleaseMotion heldCommit; heldCommit.begin(-.4,-1,0,0);
    check(heldCommit.value(.035)<-.47,"a held commit starts carrying through on lift");
    check(heldCommit.value(.170)<-.8 && heldCommit.value(.40)<-.965,"held commit clears the outgoing window without waiting for final alignment");
    double early=heldCommit.value(.060)-heldCommit.value(.100);
    double late=heldCommit.value(.170)-heldCommit.value(.210);
    check(early>late && late>.02,"a committed slide decelerates through its middle");
    const double direct=heldCommit.value(.25);
    for(int frameIndex=1;frameIndex<=29;frameIndex++) heldCommit.value(frameIndex/120.);
    check(direct==heldCommit.value(15./60.),"skipping display callbacks does not change the sampled trajectory");
    const double before=heldCommit.value(.19999),at=heldCommit.value(.2);
    heldCommit.finishSoon(.2);
    check(heldCommit.value(.2)==at && std::abs((heldCommit.value(.20001)-at)-(at-before))<1e-7,
          "pointer interruption preserves position and speed");
    check(heldCommit.done(.30) && heldCommit.value(.30)==-1,"pointer interruption ends the remaining slide promptly");
    for(double distance:{.0003,.005,.03,.6,2.6}) for(double speed:{0.,2.,8.}) {
        ReleaseMotion finish; finish.begin(-1+distance,-1,-speed,0);
        if(speed) check(std::abs((finish.value(.0000001)-finish.value(0))/.0000001+speed)<.01,"even a fast near-end release preserves its incoming velocity");
        check(std::abs(finish.value(finish.duration()-.0000001)+1)<1e-7,"braking meets the endpoint without a last-frame jump");
    }
    RECT clipped{},clippedSource{};
    check(cropToRect({-50,0,1050,500},{0,0,1100,500},{400,0,1000,500},clipped,clippedSource) && clipped.left==400 && clippedSource.left==450,"oversized source is clipped to its page, preventing overlap");
    ReleaseMotion reverse; reverse.begin(-.4,0,-.4,10);
    check(reverse.value(10.001)<-.4,"reverse release preserves initial momentum before turning");
    check(std::abs((reverse.value(10.00001)+.4)/.00001+.4)<.01,"initial velocity is continuous for a gentle reversal");
    reverse.begin(-.4,-1,-2,10,false); check(reverse.done(10) && reverse.value(10)==-1,"reduced animation reaches the endpoint immediately");
    for(double lower:{-1.,0.}) for(double upper:{0.,1.}) {
        double prior=-100;
        for(int i=-80;i<=80;i++) {
            double raw=i/20.,shown=dragPosition(raw,lower,upper);
            check(shown>lower-.12 && shown<upper+.12,"elastic ends stay bounded");
            check(shown>=prior,"edge resistance never reverses finger movement"); prior=shown;
            check(std::abs(rawPosition(shown,lower,upper)-raw)<1e-7,"catching an elastic edge does not jump");
        }
    }
    Velocity v; v.add(1,0); v.add(1.02,.04); v.add(1.04,.08); check(std::abs(v.value(1.04)-2)<.001,"velocity from input history"); check(v.value(1.2)==0,"stale velocity cleared");
    ScanClock scans;
    Gesture batch; batch.sensitivity=1;
    GestureEvent sample;
    for(int i=0;i<5;i++) {
        Frame input=frame(1+i*.00001,.6-i*.025,.5,3);
        input.sampleTime=scans.update(input.time,true,uint16_t(65336+i*100));
        sample=batch.feed(input);
    }
    check(std::abs(sample.velocity+2.5)<1e-6,"batched packets preserve the physical swipe speed through scan-counter wrap");
    check(scans.update(5,true,0)==5,"a new contact session resets the digitizer clock");
    check(std::abs(scans.update(5.01,false,0)-5.01)<1e-8,"missing scan time falls back to host time");
    v.clear(); v.add(1,0); v.add(1.02,-.04); v.add(1.04,-.08); v.add(1.06,-.04); v.add(1.08,0);
    check(v.value(1.08)>0,"recent reversal outweighs old velocity");
    Gesture g; check(!g.feed(frame(0,.5,.5,2)).begin,"two fingers ignored"); g.feed(frame(.01,0,0,0));
    check(g.feed(frame(.02,.5,.5,3)).touchBegin,"three contacts arm");
    check(!g.feed(frame(.03,.497,.5,3)).begin,"jitter ignored");
    auto event=g.feed(frame(.04,.4,.5,3)); check(event.begin && event.move && event.progress<0,"horizontal swipe starts");
    event=g.feed(frame(.05,.4,.5,4)); check(event.end && event.cancel,"fourth finger cancels");
    g.reset(); g.feed(frame(1,.5,.5,3)); g.feed(frame(1.02,.5,.65,3)); check(!g.feed(frame(1.04,.2,.65,3)).begin,"vertical swipe remains rejected");
    g.reset(); g.feed(frame(2,.5,.5,3)); g.feed(frame(2.02,.4,.5,3)); event=g.feed(frame(2.2,0,0,0)); check(event.end && event.velocity==0,"holding before lift removes stale momentum");
    g.reset(); g.feed(frame(3,.5,.5,3)); event=g.feed(frame(3.01,.4895,.5,3));
    check(event.begin && std::abs(event.progress)<.002,"recognition threshold does not jump the window");
    g.reset(); g.feed(frame(4,.5,.5,3)); g.capture(); event=g.feed(frame(4.01,.499,.5,3));
    check(event.move && !event.begin && event.progress<0,"caught animation responds below the recognition threshold");
    FrameAssembler assembler; Frame out,part; part.contacts[0]={1,.1,.2}; part.count=1; uint32_t id=1;
    check(!assembler.add(1,3,part,&id,1,out),"hybrid waits for contacts");
    part.contacts[0].id=id=2; check(!assembler.add(1,0,part,&id,1,out),"hybrid second packet partial");
    part.contacts[0].id=id=3; check(assembler.add(1,0,part,&id,1,out) && out.count==3,"hybrid complete frame assembled");
    RECT dest{},source{}; check(cropRect({-200,0,800,500},{8,8,1008,508},1000,500,dest,source) && source.left==208,"crop tracks sliding source");
    check(!cropRect({1000,0,2000,500},{0,0,1000,500},1000,500,dest,source),"offscreen view hidden");
    std::cout<<"PASS: "<<assertions<<" native assertions\n";
}
constexpr UINT SetColor=WM_APP+100;
LRESULT CALLBACK hostProc(HWND w,UINT m,WPARAM p,LPARAM l) {
    if(m==WM_SIZE) SetPropW(w,L"Glide.LastSize",reinterpret_cast<HANDLE>(UINT_PTR(GetTickCount64())));
    if(m==SetColor) { SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(p)); InvalidateRect(w,nullptr,FALSE); return 0; }
    if(m==WM_PAINT) { PAINTSTRUCT ps; HDC dc=BeginPaint(w,&ps); RECT r; GetClientRect(w,&r); HBRUSH b=CreateSolidBrush(COLORREF(GetWindowLongPtrW(w,GWLP_USERDATA))); FillRect(dc,&r,b); DeleteObject(b); EndPaint(w,&ps); return 0; }
    if(m==WM_ERASEBKGND) return 1;
    if(m==WM_CLOSE) { DestroyWindow(w); return 0; }
    if(m==WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(w,m,p,l);
}
int host(int color,bool minimized,bool maximized) {
    WNDCLASSW wc{}; wc.lpfnWndProc=hostProc; wc.hInstance=GetModuleHandleW(nullptr); wc.lpszClassName=L"GlideNativeFixture"; RegisterClassW(&wc);
    HWND w=CreateWindowW(wc.lpszClassName,L"Glide native integration fixture",WS_OVERLAPPEDWINDOW,40,40,820,620,nullptr,nullptr,wc.hInstance,nullptr);
    SetWindowLongPtrW(w,GWLP_USERDATA,color); ShowWindow(w,maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL); UpdateWindow(w);
    if(minimized) ShowWindow(w,SW_SHOWMINNOACTIVE);
    std::cout<<UINT_PTR(w)<<std::endl;
    MSG m{}; while(GetMessageW(&m,nullptr,0,0)>0) { TranslateMessage(&m); DispatchMessageW(&m); } return 0;
}
struct Fixture {
    PROCESS_INFORMATION process{}; HWND hwnd=nullptr;
    Fixture(int color,bool minimized,bool maximized) {
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE}; HANDLE read=nullptr,write=nullptr;
        if(!CreatePipe(&read,&write,&sa,0)) throw std::runtime_error("fixture stdout pipe"); SetHandleInformation(read,HANDLE_FLAG_INHERIT,0);
        HANDLE nul=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
        STARTUPINFOW si{sizeof(si)}; si.dwFlags=STARTF_USESTDHANDLES; si.hStdOutput=si.hStdError=write; si.hStdInput=nul;
        wchar_t path[MAX_PATH]{}; GetModuleFileNameW(nullptr,path,MAX_PATH);
        std::wstring command=L"\""+std::wstring(path)+L"\" --host "+std::to_wstring(color)+L" "+std::to_wstring(minimized)+L" "+std::to_wstring(maximized);
        BOOL started=CreateProcessW(nullptr,&command[0],nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&process);
        CloseHandle(write); CloseHandle(nul); if(!started) { CloseHandle(read); throw std::runtime_error("fixture process"); }
        std::string line; double deadline=now()+5;
        while(now()<deadline) { DWORD available=0; PeekNamedPipe(read,nullptr,0,nullptr,&available,nullptr); if(available) { char c=0; DWORD n=0; ReadFile(read,&c,1,&n,nullptr); if(c=='\n') break; line+=c; } else Sleep(2); }
        CloseHandle(read); if(line.empty()) throw std::runtime_error("fixture did not provide HWND"); hwnd=reinterpret_cast<HWND>(std::stoull(line));
    }
    ~Fixture() { if(hwnd) PostMessageW(hwnd,WM_CLOSE,0,0); if(process.hProcess) { if(WaitForSingleObject(process.hProcess,1500)!=WAIT_OBJECT_0) TerminateProcess(process.hProcess,1); CloseHandle(process.hProcess); CloseHandle(process.hThread); } }
    AppWindow app() const { return {hwnd,process.dwProcessId,L"Native test window"}; }
};
class Harness {
    HWND receiver=nullptr;
    UINT shellMessage=RegisterWindowMessageW(L"SHELLHOOK");
    std::unique_ptr<FrameClock> clock;
    static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM p,LPARAM l) {
        auto self=reinterpret_cast<Harness*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(m==WM_NCCREATE) { self=static_cast<Harness*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams); SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self)); }
        if(m==FrameMessage && self) {
            self->clock->pending=false; self->transition.tick(now());
            if(self->transition.active() && self->transition.isSettling() && std::abs(self->transition.progress())==1) self->sawEndpoint=true;
            return 0;
        }
        if(self && m==self->shellMessage) { if(p==HSHELL_FLASH) self->flashes.push_back(reinterpret_cast<HWND>(l)); return 0; }
        return DefWindowProcW(w,m,p,l);
    }
public:
    Transition transition;
    bool sawEndpoint=false;
    std::vector<HWND> flashes;
    bool shellWatching=false;
    Harness() {
        WNDCLASSW wc{}; wc.lpfnWndProc=proc; wc.hInstance=GetModuleHandleW(nullptr); wc.lpszClassName=L"GlideNativeTestPump"; RegisterClassW(&wc);
        receiver=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,wc.hInstance,this);
        shellWatching=RegisterShellHookWindow(receiver)!=FALSE;
        clock=std::make_unique<FrameClock>(receiver,FrameMessage); transition.ended=[this] { clock->enable(false); };
    }
    ~Harness() { transition.ended=nullptr; transition.finish(false); clock.reset(); if(shellWatching) DeregisterShellHookWindow(receiver); DestroyWindow(receiver); }
    void pump(int milliseconds) {
        double until=now()+milliseconds/1000.; MSG m{};
        // Wake for compositor messages just as the application's GetMessage
        // loop does. A one-millisecond Sleep can cost a whole display frame.
        while(now()<until) {
            while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
            const double remaining=until-now();
            if(remaining>0) MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(std::ceil(1000*remaining)),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        }
    }
    void start(const std::vector<AppWindow>& windows,int index,bool wrap=false,bool fit=true,double progress=0,double speed=0) {
        sawEndpoint=false;
        check(transition.prime(windows,index,wrap,fit) && transition.begin(progress,speed),"transition starts");
        clock->enable(true);
    }
    bool waitClosed(int limit=900) { double end=now()+limit/1000.; while(transition.active() && now()<end) pump(2); return !transition.active(); }
};
COLORREF pixel(int x,int y) { HDC dc=GetDC(nullptr); COLORREF color=GetPixel(dc,x,y); ReleaseDC(nullptr,dc); return color; }
// One GPU readback for all probe points, so the colours refer to the same
// presented frame. The one-row buffer stays in memory for this call only.
std::array<COLORREF,3> probeRow(int w,int y,int seam) {
    HDC screen=GetDC(nullptr),row=CreateCompatibleDC(screen);
    HBITMAP strip=CreateCompatibleBitmap(screen,w,1);
    HGDIOBJ previous=SelectObject(row,strip);
    BOOL ok=BitBlt(row,0,0,w,1,screen,0,y,SRCCOPY);
    std::array<COLORREF,3> colors{GetPixel(row,int(.2*w),0),GetPixel(row,seam,0),GetPixel(row,int(.85*w),0)};
    SelectObject(row,previous); DeleteObject(strip); DeleteDC(row); ReleaseDC(nullptr,screen);
    check(ok!=FALSE,"test scanline captured"); return colors;
}
bool blue(COLORREF c) { return GetBValue(c)>200 && GetRValue(c)<40; }
void integration() {
    Fixture first(RGB(255,0,0),false,true),second(RGB(0,0,255),true,true),third(RGB(0,180,0),true,false);
    Harness h; auto windows=std::vector<AppWindow>{first.app(),second.app(),third.app()};
    h.pump(150); activate(first.hwnd,GetForegroundWindow()); h.pump(120);
    check(GetForegroundWindow()==first.hwnd,"test source focused");
    FLASHWINFO flash{sizeof(flash),second.hwnd,FLASHW_TRAY|FLASHW_TIMER,0,25}; FlashWindowEx(&flash); h.pump(80);
    bool flashObserver=h.shellWatching && std::find(h.flashes.begin(),h.flashes.end(),second.hwnd)!=h.flashes.end();
    flash.dwFlags=FLASHW_STOP; FlashWindowEx(&flash); h.pump(50); h.flashes.clear(); focusDiagnostics={};
    WINDOWPLACEMENT beforeSecond{sizeof(beforeSecond)},beforeThird{sizeof(beforeThird)};
    GetWindowPlacement(second.hwnd,&beforeSecond); GetWindowPlacement(third.hwnd,&beforeThird);
    Catalog catalog; auto all=catalog.read();
    check(std::any_of(all.begin(),all.end(),[&](const AppWindow& a) { return a.hwnd==second.hwnd; }),"catalog includes minimized apps");
    auto visible=catalog.read(false);
    check(std::none_of(visible.begin(),visible.end(),[&](const AppWindow& a) { return a.hwnd==second.hwnd || a.hwnd==third.hwnd; }),"leave-minimized policy excludes minimized swipe destinations");
    h.start({first.app()},0); h.transition.move(-.4,-2); h.pump(60);
    check(IsIconic(second.hwnd) && IsIconic(third.hwnd),"default behavior does not wake minimized applications");
    check(std::abs(h.transition.progress())<.12,"one-window gesture resists at the edge");
    h.transition.release(-2,false,now()); check(h.waitClosed(),"one-window edge returns promptly");
    check(GetForegroundWindow()==first.hwnd,"one-window gesture keeps focus");
    h.start({third.app(),first.app(),second.app()},1); h.transition.move(-.25,-1); h.pump(140);
    check(h.transition.active(),"transition stays active while minimized neighbors restore");
    check(!IsIconic(second.hwnd),"minimized neighbor restored behind transition");
    check(IsIconic(third.hwnd)!=FALSE,"opposite neighbor is not restored speculatively");
    MONITORINFO mi{sizeof(mi)}; GetMonitorInfoW(MonitorFromWindow(first.hwnd,MONITOR_DEFAULTTOPRIMARY),&mi);
    RECT viewport=h.transition.viewport(); check(EqualRect(&viewport,&mi.rcWork)!=FALSE,"normal app swipes preserve the taskbar work area");
    check(IsZoomed(second.hwnd)!=FALSE,"maximized restore state preserved");
    RECT leaving=h.transition.previewRectangle(1),sourceBounds{};
    DwmGetWindowAttribute(first.hwnd,DWMWA_EXTENDED_FRAME_BOUNDS,&sourceBounds,sizeof(sourceBounds));
    check(EqualRect(&leaving,&sourceBounds)!=FALSE,"leaving page keeps its original size during dragging");
    int w=GetSystemMetrics(SM_CXSCREEN),y=GetSystemMetrics(SM_CYSCREEN)/2;
    int boundary=width(viewport)-int(std::lround(h.transition.pageStride()*.25));
    int divider=h.transition.pageStride()-width(viewport);
    check(std::abs(divider-40.*width(viewport)/1114.)<=.5,"divider scales to the reference width");
    auto nearBlack=[](COLORREF c) { return GetRValue(c)<8 && GetGValue(c)<8 && GetBValue(c)<8; };
    check(GetRValue(pixel(boundary-6,y))>200 && nearBlack(pixel(boundary+2,y)) &&
          nearBlack(pixel(boundary+divider-3,y)) && blue(pixel(boundary+divider+6,y)),
          "a black divider separates both live pages at the measured pitch");
    check(blue(pixel(int(w*.9),y)),"restored incoming window renders live");
    SendMessageW(second.hwnd,SetColor,RGB(0,255,255),0); h.pump(60);
    COLORREF cyan=pixel(int(w*.9),y); check(GetBValue(cyan)>200 && GetGValue(cyan)>200,"restored app keeps rendering during swipe");
    h.transition.release(0,true,now()); h.pump(35);
    check(h.transition.active() && !IsIconic(second.hwnd),"cancel keeps the departing neighbor live until it leaves the screen");
    check(h.waitClosed(),"cancel completes"); h.pump(100);
    check(IsIconic(second.hwnd) && IsIconic(third.hwnd),"cancel re-minimizes temporary neighbors");
    check(GetForegroundWindow()==first.hwnd,"cancel keeps original app focused");
    WINDOWPLACEMENT after{sizeof(after)}; GetWindowPlacement(second.hwnd,&after);
    check(EqualRect(&beforeSecond.rcNormalPosition,&after.rcNormalPosition)!=FALSE,"cancel preserves window placement");
    check((after.flags&WPF_RESTORETOMAXIMIZED)==(beforeSecond.flags&WPF_RESTORETOMAXIMIZED),"cancel preserves maximize-on-restore flag");
    h.start(windows,0,false,true,-.36,-2);
    check(h.transition.renderedProgress()==-.36,"the first submitted frame already includes the detected drag");
    h.pump(100);
    double lastDrag=h.transition.renderedProgress();
    h.transition.move(-.40,-2); // Input arrives after the last submitted drag frame.
    h.transition.release(-2,false,now());
    check(h.transition.progress()==lastDrag,"release starts at the submitted frame without jumping to unseen input");
    h.pump(35); leaving=h.transition.previewRectangle(1);
    check(h.transition.active() && EqualRect(&leaving,&sourceBounds),"outgoing window retains its size through release");
    check(h.waitClosed(),"minimized selection completes"); h.pump(40);
    check(h.sawEndpoint,"final page is submitted for a compositor cycle before cover removal");
    check(GetForegroundWindow()==second.hwnd && !IsIconic(second.hwnd),"selected minimized app is restored and focused");
    check(IsIconic(third.hwnd)!=FALSE,"unselected minimized app returns to taskbar");
    check(h.transition.lastFocusMs>=0 && h.transition.lastFocusMs<230,"minimized app gets keyboard focus within 230 ms");
    std::cout<<"Minimized restore focus="<<h.transition.lastFocusMs<<" ms, visual finish="<<h.transition.lastReleaseMs<<" ms\n";
    std::vector<double> timings,finishes;
    for(int i=0;i<6;i++) {
        int index=GetForegroundWindow()==first.hwnd ? 0 : 1; int direction=index==0 ? 1 : -1;
        h.start(windows,index,false,true,-direction*.4,-direction*2.5); h.pump(35);
        check(h.transition.renderedProgress()==-direction*.4,"each measured switch starts at the same displayed 40% position");
        h.transition.release(-direction*2.5,false,now()); check(h.waitClosed(),"repeat swipe completes");
        check(GetForegroundWindow()==windows[index+direction].hwnd && h.transition.lastFocusMs>=0,"repeat swipe focuses chosen app");
        timings.push_back(h.transition.lastFocusMs); finishes.push_back(h.transition.lastReleaseMs);
    }
    std::sort(timings.begin(),timings.end());
    double median=(timings[(timings.size()-1)/2]+timings[timings.size()/2])/2;
    std::sort(finishes.begin(),finishes.end());
    std::cout<<"Keyboard focus median="<<median<<" ms, worst="<<timings.back()<<" ms, visual finish median="<<(finishes[2]+finishes[3])/2<<" ms, worst="<<finishes.back()<<" ms\n";
    check(timings.back()<230 && finishes.back()<720,"adjacent swipes hand off promptly and finish within the spring budget");
    activate(first.hwnd,GetForegroundWindow()); h.pump(40);
    h.start(windows,0); h.transition.move(-.4,0); h.pump(90);
    h.transition.release(0,false,now());
    check(h.transition.destinationWindow()==second.hwnd,"held halfway drag retains its committed destination after lifting");
    check(h.waitClosed() && GetForegroundWindow()==second.hwnd,"held halfway drag automatically carries through to the chosen window");
    check(h.transition.lastFocusMs>=0 && h.transition.lastFocusMs<210,"held commit transfers keyboard focus within 210 ms");
    std::cout<<"Held commit focus="<<h.transition.lastFocusMs<<" ms, visual finish="<<h.transition.lastReleaseMs<<" ms\n";
    h.start(windows,1); h.transition.move(.4,2); h.pump(65); h.transition.release(2,false,now());
    h.pump(200);
    check(h.transition.active() && GetForegroundWindow()==first.hwnd,"keyboard focus arrives before visual alignment");
    POINT pointer{}; GetCursorPos(&pointer);
    pointer.x+=20; // Exercise the local motion handler without moving the user's mouse.
    h.transition.pointerMoved(pointer,now());
    check(h.waitClosed(165) && GetForegroundWindow()==first.hwnd,"pointer movement shortens only the visual finish");
    std::cout<<"Pointer at 200 ms, visual finish="<<h.transition.lastReleaseMs<<" ms\n";
    h.start(windows,0); h.transition.move(-.4,-2); h.pump(60); h.transition.release(-2,false,now()); h.pump(205);
    check(h.transition.active() && GetForegroundWindow()==second.hwnd,"the spring is catchable after keyboard handoff");
    double latePosition=h.transition.renderedProgress();
    h.transition.grab(now());
    check(h.transition.progress()==latePosition,"a late catch preserves the last presented frame");
    h.transition.move(.2,3); h.pump(32); h.transition.release(3,false,now());
    check(h.transition.active() && h.transition.destinationWindow()==first.hwnd,"reverse after handoff targets origin");
    check(h.waitClosed() && GetForegroundWindow()==first.hwnd,"a reverse swipe after focus transfer returns to the origin");
    activate(second.hwnd,GetForegroundWindow()); h.pump(40);
    int current=GetForegroundWindow()==first.hwnd ? 0 : 1;
    h.start(windows,current); h.transition.move(-.4,-2); h.pump(35); h.transition.release(-2,false,now()); h.pump(35);
    check(GetForegroundWindow()==windows[current].hwnd,"outgoing app retains focus in the early release frames");
    double displayed=h.transition.renderedProgress(); h.transition.grab(now()); double caught=h.transition.progress();
    check(std::abs(caught-displayed)<1e-12,"regrab catches the rendered position without extrapolating ahead");
    check(std::abs(caught)>.1,"regrab retains in-flight position");
    h.transition.move(.35,2); h.transition.release(0,true,now()); check(h.waitClosed(),"regrab and reverse complete");
    check(GetForegroundWindow()==windows[current].hwnd,"regrab cancellation returns to origin");
    check(IsIconic(third.hwnd)!=FALSE,"regrab cancellation restores minimized state");
    WINDOWPLACEMENT restoredThird{sizeof(restoredThird)}; GetWindowPlacement(third.hwnd,&restoredThird);
    check((restoredThird.flags&WPF_RESTORETOMAXIMIZED)==(beforeThird.flags&WPF_RESTORETOMAXIMIZED),"fitting a minimized normal window does not change its restore preference on cancel");
    activate(first.hwnd,GetForegroundWindow()); h.pump(40);
    h.start(windows,0); h.transition.move(.7,3); h.pump(50);
    check(h.transition.progress()>0 && h.transition.progress()<.12,"first window has an elastic left boundary");
    h.transition.release(3,false,now()); check(h.waitClosed(),"edge release completes");
    check(GetForegroundWindow()==first.hwnd,"default strip never wraps to the opposite end");
    h.start(windows,0,true); h.transition.move(.4,2); h.pump(100); h.transition.release(2,false,now());
    check(h.waitClosed() && GetForegroundWindow()==third.hwnd,"optional wrapping reaches the last window");
    WINDOWPLACEMENT wrapped{sizeof(wrapped)}; GetWindowPlacement(third.hwnd,&wrapped);
    check(EqualRect(&beforeThird.rcNormalPosition,&wrapped.rcNormalPosition)!=FALSE,"wrapped minimized restore preserves normal bounds");
    activate(first.hwnd,GetForegroundWindow()); h.pump(40);
    Fixture outsider(RGB(170,120,10),false,false); h.pump(60); activate(first.hwnd,GetForegroundWindow()); h.pump(40);
    h.start(windows,0); h.transition.move(-.2,-1); h.pump(40);
    activate(outsider.hwnd,GetForegroundWindow()); h.pump(60);
    check(!h.transition.active() && GetForegroundWindow()==outsider.hwnd,"external focus change cancels without stealing focus back");
    activate(first.hwnd,GetForegroundWindow()); h.pump(40);
    WINDOWPLACEMENT beforeFit{sizeof(beforeFit)}; GetWindowPlacement(outsider.hwnd,&beforeFit);
    std::vector<AppWindow> fitWindows{first.app(),outsider.app()};
    check(h.transition.prime(fitWindows,0),"touch-down primes live views"); h.pump(50);
    check(h.transition.isPrimed() && !h.transition.active() && !IsZoomed(outsider.hwnd),"priming alone does not resize or show a transition");
    h.transition.discard();
    h.start(fitWindows,0); h.transition.move(-.08,0);
    // Deliberately don't dispatch animation messages: input itself must initiate fit.
    double fitDeadline=now()+.080;
    while(!IsZoomed(outsider.hwnd) && now()<fitDeadline) Sleep(1);
    check(IsZoomed(outsider.hwnd)!=FALSE,"layout begins before the first animation callback is dispatched");
    h.pump(130);
    check(IsZoomed(outsider.hwnd)!=FALSE,"incoming normal window is fitted while fingers are still down before commit intent");
    RECT early=h.transition.previewRectangle(2);
    check(width(early)>width(mi.rcWork)*.98,"incoming preview is already fitted at the beginning of the drag");
    h.transition.move(-.31,0); h.pump(40); RECT fitted=h.transition.previewRectangle(2);
    RECT actual{}; DwmGetWindowAttribute(outsider.hwnd,DWMWA_EXTENDED_FRAME_BOUNDS,&actual,sizeof(actual));
    check(EqualRect(&fitted,&actual)!=FALSE,"incoming page uses actual fitted geometry without a scale animation");
    check(EqualRect(&early,&fitted)!=FALSE,"incoming geometry is identical at early and late reveal");
    UINT_PTR sizeBeforeRelease=UINT_PTR(GetPropW(outsider.hwnd,L"Glide.LastSize"));
    h.transition.release(0,false,now()); check(h.transition.lastPreparedBeforeRelease,"layout was ready before the user committed");
    double preparedMs=h.transition.lastPrepareMs;
    check(h.waitClosed() && GetForegroundWindow()==outsider.hwnd,"prepared window receives focus"); h.pump(60);
    check(UINT_PTR(GetPropW(outsider.hwnd,L"Glide.LastSize"))==sizeBeforeRelease,"no second resize occurs at or after focus handoff");
    std::cout<<"Incoming layout ready after request="<<preparedMs<<" ms; prepared before release=1; post-release resizes=0\n";
    WINDOWPLACEMENT normal=beforeFit; normal.showCmd=SW_SHOWNOACTIVATE; SetWindowPlacement(outsider.hwnd,&normal); h.pump(80);
    activate(first.hwnd,GetForegroundWindow()); h.pump(40);
    h.start(fitWindows,0); h.transition.move(-.2,0); h.pump(80); check(IsZoomed(outsider.hwnd)!=FALSE,"cancel fixture was fitted during drag");
    h.transition.release(0,true,now()); check(h.waitClosed(),"fitted preview cancels"); h.pump(80);
    WINDOWPLACEMENT canceled{sizeof(canceled)}; GetWindowPlacement(outsider.hwnd,&canceled);
    check(!IsZoomed(outsider.hwnd) && EqualRect(&beforeFit.rcNormalPosition,&canceled.rcNormalPosition),"cancellation restores normal size and position");
    h.start(fitWindows,0,false,false); h.transition.move(-.2,0); h.pump(60);
    check(!IsZoomed(outsider.hwnd),"fit option can preserve normal window dimensions");
    h.transition.release(0,true,now()); check(h.waitClosed(),"unfitted preview cancels");
    // Three rapid flicks must advance across four apps without closing the cover
    // or snapping the visible strip to each intermediate destination.
    std::vector<AppWindow> queue{first.app(),second.app(),third.app(),outsider.app()};
    ShowWindow(third.hwnd,SW_SHOWMINNOACTIVE);
    activate(first.hwnd,GetForegroundWindow()); h.pump(60);
    check(IsIconic(third.hwnd)!=FALSE,"chain fixture starts minimized");
    h.start(queue,0);
    for(int page=1;page<=3;page++) {
        if(page>1) {
            double chainPosition=h.transition.renderedProgress();
            h.transition.grab(now());
            check(h.transition.progress()==chainPosition,"chained swipe preserves the displayed strip position");
        }
        h.transition.move(-.16,-3); h.pump(18); h.transition.release(-3,false,now());
        check(h.transition.destinationPage()==page && h.transition.destinationWindow()==queue[page].hwnd,"rapid flick advances to a new app in queue order");
        if(page<3) { h.pump(20); check(h.transition.active(),"chain accepts another swipe before settling"); }
    }
    const double chainDeadline=now()+1;
    bool restoredBehindCover=false;
    while(h.transition.active() && now()<chainDeadline) {
        h.pump(2);
        if(h.transition.active() && GetForegroundWindow()==outsider.hwnd && IsIconic(third.hwnd)) {
            double left=(h.transition.renderedProgress()+2)*h.transition.pageStride();
            check(std::lround(left)<=-width(viewport),"skipped window is fully offscreen before rollback");
            restoredBehindCover=true;
        }
    }
    check(!h.transition.active() && GetForegroundWindow()==outsider.hwnd,"three rapid flicks reach the fourth app");
    check(restoredBehindCover,"skipped minimized window rolls back while the cover still shields the desktop");
    h.pump(40);
    check(IsIconic(third.hwnd)!=FALSE,"passing a minimized app restores it after the chain ends");
    // A single long gesture can also traverse multiple pages and render both
    // neighbors at their shared boundary, with only a bounded set of surfaces.
    activate(first.hwnd,GetForegroundWindow()); h.pump(40); h.start(queue,0);
    h.transition.move(-1,-2);
    RECT retained=h.transition.previewRectangle(1);
    check(width(retained)>0 && h.transition.renderedProgress()==0,"ordinary input retains the visible surface until the replacement frame");
    const double revealStart=now();
    h.transition.move(-2.4,-2);
    const double previewSubmitted=now();
    check(std::abs(h.transition.renderedProgress()+2.4)<1e-9,"a new minimized preview is submitted before waiting on the restore");
    // Let the independently restored fixture paint, then check both colours
    // and the divider together on a compositor-presented frame.
    const double revealDeadline=previewSubmitted+.2;
    bool visiblePair=false;
    while(h.transition.active() && now()<revealDeadline) {
        h.pump(8);
        if(std::abs(h.transition.renderedProgress()+2.4)>1e-9) continue;
        DwmFlush();
        const int seam=int(std::lround(h.transition.pageStride()*.6))-divider/2;
        const auto [left,gap,right]=probeRow(w,y,seam);
        visiblePair=GetGValue(left)>140 && GetRValue(left)<40 && GetRValue(right)>140 &&
                    GetGValue(right)>90 && GetBValue(right)<40 && nearBlack(gap);
        if(visiblePair) break;
    }
    check(h.transition.active(),"long drag remains active");
    check(std::abs(h.transition.renderedProgress()+2.4)<1e-9,"long drag reaches the expected position");
    check(visiblePair,"third and fourth app surround the divider on a presented frame");
    std::cout<<"Long drag preview submitted within "<<(previewSubmitted-revealStart)*1000<<" ms, pair verified at "<<(now()-revealStart)*1000<<" ms\n";
    check(h.transition.surfaceCount()<=4,"rolling strip bounds the live surface count");
    h.transition.release(-2,false,now()); check(h.transition.destinationPage()==3,"long drag selects the fourth page");
    check(h.waitClosed() && GetForegroundWindow()==outsider.hwnd,"long drag commits to the fourth app");
    activate(first.hwnd,GetForegroundWindow()); h.pump(40); h.start(queue,0);
    h.transition.move(-.16,-3); h.pump(20); h.transition.release(-3,false,now()); h.pump(20);
    h.transition.grab(now()); h.transition.move(.16,3); h.pump(20); h.transition.release(3,false,now());
    check(h.transition.destinationPage()==0,"reverse flick returns toward the previous queue destination");
    check(h.waitClosed() && GetForegroundWindow()==first.hwnd,"rapid reverse keeps the original app");
    h.start(queue,0,true); h.transition.move(-4.35,-2); h.pump(80); h.transition.release(-2,false,now());
    check(h.transition.destinationPage()==5 && h.transition.destinationWindow()==second.hwnd,"rolling strip wraps beyond a complete queue traversal");
    check(h.waitClosed() && GetForegroundWindow()==second.hwnd,"wrapped strip focuses the correct app");
    activate(first.hwnd,GetForegroundWindow()); h.pump(40); h.start(queue,0);
    h.transition.move(-2.3,-2); h.pump(60); h.transition.release(0,true,now());
    check(h.waitClosed(1000) && GetForegroundWindow()==first.hwnd && IsIconic(third.hwnd),"canceling multi-page travel restores origin and minimized state");
    std::cout<<"PASS: four-app chaining, long drags, fixed geometry, reverse flicks, bounded surfaces and full-queue wrapping\n";
    unsigned fixtureFlashes=0;
    for(HWND flashed:h.flashes) if(flashed==first.hwnd || flashed==second.hwnd || flashed==third.hwnd || flashed==outsider.hwnd) fixtureFlashes++;
    std::cout<<"Focus requests="<<focusDiagnostics.attempts<<"; denied="<<focusDiagnostics.denied<<"; flash observer calibrated="<<flashObserver<<"; fixture flashes="<<fixtureFlashes<<"\n";
    check(focusDiagnostics.denied==0,"handoff avoids rejected foreground requests");
    if(flashObserver) check(fixtureFlashes==0,"swiping does not request taskbar attention flashes");
    std::cout<<"PASS: live rendering, early fitting, cancellation, minimized policies, edges, regrab, focus and latency\n";
}
void stopRunning() {
    HWND window=FindWindowW(L"GlideNativeControls",nullptr); if(!window) { std::cout<<"Glide is not running\n"; return; }
    DWORD pid=0; GetWindowThreadProcessId(window,&pid);
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
    if(!process) throw std::runtime_error("cannot inspect running Glide");
    wchar_t path[MAX_PATH]{},expected[MAX_PATH]{}; DWORD count=MAX_PATH;
    GetFullPathNameW(L"Glide.exe",MAX_PATH,expected,nullptr);
    bool ours=QueryFullProcessImageNameW(process,0,path,&count) && _wcsicmp(path,expected)==0;
    if(!ours) { CloseHandle(process); throw std::runtime_error("running window is not this project's Glide executable"); }
    PostMessageW(window,WM_CLOSE,0,0); DWORD result=WaitForSingleObject(process,5000); CloseHandle(process);
    check(result==WAIT_OBJECT_0,"Glide closed gracefully"); std::cout<<"Stopped this project's Glide cleanly\n";
}
void diagnose() {
    WNDCLASSW wc{}; wc.lpfnWndProc=DefWindowProcW; wc.hInstance=GetModuleHandleW(nullptr); wc.lpszClassName=L"GlideNativeDiagnosis"; RegisterClassW(&wc);
    HWND w=CreateWindowW(wc.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,wc.hInstance,nullptr);
    { RawTouchpad pad(w); Catalog catalog; auto windows=catalog.read(); int minimized=0; for(const auto& a:windows) minimized+=IsIconic(a.hwnd)!=FALSE;
      std::cout<<"Precision Touchpads="<<pad.connected()<<"; app windows="<<windows.size()<<"; minimized included="<<minimized<<"; native swipe disabled="<<nativeDisabled()<<"\n"; }
    DestroyWindow(w);
}
void controlsImage(const wchar_t* path) {
    HWND window=FindWindowW(L"GlideNativeControls",nullptr);
    check(window!=nullptr,"native controls are running for visual verification");
    RECT bounds{}; GetWindowRect(window,&bounds); int w=width(bounds),h=height(bounds);
    BITMAPINFO info{}; info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); info.bmiHeader.biWidth=w;
    info.bmiHeader.biHeight=-h; info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32;
    HDC dc=CreateCompatibleDC(nullptr); void* pixels=nullptr;
    HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!bitmap) { DeleteDC(dc); throw std::runtime_error("controls bitmap allocation failed"); }
    HGDIOBJ previous=SelectObject(dc,bitmap);
    bool hidden=IsWindowVisible(window)==FALSE;
    if(hidden) { ShowWindow(window,SW_SHOWNOACTIVATE); RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW); DwmFlush(); }
    BOOL captured=PrintWindow(window,dc,2);
    if(hidden) ShowWindow(window,SW_HIDE);
    if(captured) {
        BITMAPFILEHEADER header{}; header.bfType=0x4d42; header.bfOffBits=sizeof(header)+sizeof(BITMAPINFOHEADER);
        DWORD bytes=DWORD(w*h*4); header.bfSize=header.bfOffBits+bytes;
        HANDLE file=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        DWORD written=0;
        if(file!=INVALID_HANDLE_VALUE) {
            captured=WriteFile(file,&header,sizeof(header),&written,nullptr) && WriteFile(file,&info.bmiHeader,sizeof(BITMAPINFOHEADER),&written,nullptr) && WriteFile(file,pixels,bytes,&written,nullptr);
            CloseHandle(file);
        } else captured=FALSE;
    }
    SelectObject(dc,previous); DeleteObject(bitmap); DeleteDC(dc);
    check(captured!=FALSE,"controls image was captured"); std::cout<<"Saved native controls image\n";
}
}
int wmain(int argc,wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    try {
        if(argc>4 && wcscmp(argv[1],L"--host")==0) return host(_wtoi(argv[2]),_wtoi(argv[3])!=0,_wtoi(argv[4])!=0);
        if(argc>2 && wcscmp(argv[1],L"--controls-image")==0) controlsImage(argv[2]);
        else if(argc>1 && wcscmp(argv[1],L"--integration")==0) integration();
        else if(argc>1 && wcscmp(argv[1],L"--motion-samples")==0) referenceReplay(true);
        else if(argc>1 && wcscmp(argv[1],L"--diagnose")==0) diagnose();
        else if(argc>1 && wcscmp(argv[1],L"--stop-running")==0) stopRunning();
        else unitTests();
        return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<"\n"; return 1; }
}
