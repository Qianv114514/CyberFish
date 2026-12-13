#define NOMINMAX
#include "Arduino_GFX_Library.h"
#include "living_view.hpp"
#include <windows.h>
#include <windowsx.h>
#include <chrono>
#include <cmath>
#include <cwchar>

void setup();
void loop();
namespace {
using namespace cyberfish::tour;
constexpr int width=920,height=614;
constexpr COLORREF ink=RGB(232,245,241),muted=RGB(153,184,185),mint=RGB(114,226,195);
constexpr const wchar_t* names[]={L"淡水溪谷",L"水下森林",L"热带礁区",L"开放太平洋",L"印太底栖",L"月亮水母"};
constexpr const wchar_t* pools[]={L"无机养分",L"水草",L"浮游食物",L"生物膜",L"鱼虾螺",L"碎屑",L"水蚤",L"钩虾"};
constexpr COLORREF tones[]={RGB(116,192,231),RGB(135,212,138),RGB(113,226,196),
    RGB(192,200,109),RGB(245,171,104),RGB(190,151,127),RGB(252,217,123),RGB(241,138,98)};
bool paused=false, lit=true;
int speed=1;
unsigned stamp=0;
unsigned long long frames=0;
auto last=std::chrono::steady_clock::now();
double debt=0;
HFONT fonts[4]{};
void frame() {
    bands=0;
    clockUs=(stamp+=41667);
    loop();
    if(bands!=20) std::abort();
    Serial.output.clear();
    ++frames;
}
void rect(HDC dc,int x,int y,int w,int h,COLORREF color) {
    RECT r{x,y,x+w,y+h};
    SetDCBrushColor(dc,color);
    FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}
void label(HDC dc,int x,int y,const std::wstring& s,COLORREF color,int font=0) {
    SelectObject(dc,fonts[font]);
    SetTextColor(dc,color);
    TextOutW(dc,x,y,s.c_str(),int(s.size()));
}
std::wstring percent(double fraction) {
    wchar_t b[24];
    swprintf(b,24,L"%.1f%%",100*fraction);
    return b;
}
void paint(HDC dc) {
    const unsigned scene=currentScene();
    const bool preview=scene!=0;
    const auto m=creekReading();
    SetBkMode(dc,TRANSPARENT);
    rect(dc,0,0,width,height,RGB(9,22,29));
    label(dc,24,17,L"CyberFish",mint,2);
    label(dc,164,21,names[scene],ink,1);
    label(dc,359,23,paused?L"已暂停":rotating()?L"自动轮播":L"固定场景",muted);
    std::array<unsigned,240*240> pixels;
    for(unsigned i=0;i<pixels.size();++i) {
        unsigned v=capture[i];
        auto r=(v>>11)*255/31;
        auto g=((v>>5)&63)*255/63;
        auto b=(v&31)*255/31;
        pixels[i]=(r<<16)|(g<<8)|b;
    }
    BITMAPINFO info{};
    auto& h=info.bmiHeader;
    h.biSize=sizeof(h); h.biWidth=240; h.biHeight=-240; h.biPlanes=1; h.biBitCount=32;
    SetStretchBltMode(dc,COLORONCOLOR);
    StretchDIBits(dc,24,62,480,480,0,0,240,240,pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);
    for(int i=0;i<6;++i) {
        int x=24+i*81;
        rect(dc,x,553,75,37,scene==unsigned(i)?mint:RGB(25,48,58));
        label(dc,x+32,561,std::to_wstring(i+1),scene==unsigned(i)?RGB(5,40,41):ink,1);
    }
    label(dc,532,21,preview?L"后台观察   /   1 号溪谷":L"自主生态   /   1 号溪谷",ink,1);
    const auto seconds=m.tick/20+120;
    wchar_t status[80];
    swprintf(status,80,L"第 %u 天    %02u:%02u     %d×",unsigned(1+seconds/240),unsigned((seconds%240)/10),unsigned((seconds%10)*6),speed);
    label(dc,532,65,status,mint,2);
    label(dc,532,104,preview?L"左侧仅作预览，右侧为溪谷实时数据。":!lit?L"溪谷已断光，长期缺光会导致种群消失。":L"观察溪底：钩虾靠近落叶后才会进食。",lit?muted:tones[4],3);
    label(dc,532,139,L"光照",muted);
    label(dc,581,138,percent(m.light),ink,1);
    label(dc,697,139,L"溶氧指数",muted);
    label(dc,778,138,percent(m.oxygen),ink,1);
    rect(dc,532,177,362,1,RGB(45,70,76));
    label(dc,532,192,L"溪谷种群",ink,1);
    label(dc,796,192,L"共 "+std::to_wstring(m.population+m.fleas+m.scuds)+L" 只",mint,1);
    swprintf(status,80,L"鱼 %u     虾 %u     螺 %u     水蚤 %u     钩虾 %u",m.fish,m.shrimp,m.snails,m.fleas,m.scuds);
    label(dc,532,227,status,ink);
    swprintf(status,80,L"鱼虾螺    幼体 %u    累计出生 %llu    死亡 %llu",m.juveniles,m.births,m.deaths);
    label(dc,532,258,status,muted,3);
    swprintf(status,80,L"捕食水蚤 %llu 次     钩虾处理碎屑 %.2f 份",m.catches,m.shredded/1e6);
    label(dc,532,284,status,muted,3);
    rect(dc,532,316,362,1,RGB(45,70,76));
    label(dc,532,331,L"养分分布",ink,1);
    label(dc,753,332,L"总量  "+percent(m.total/1e6),mint);
    int x=532;
    unsigned sum=0;
    for(unsigned i=0;i<m.stock.size();++i) {
        sum+=m.stock[i];
        int next=532+int(362.*sum/1e6);
        rect(dc,x,367,next-x,11,tones[i]); x=next;
        int left=532+(i%2)*192,y=390+28*(i/2);
        rect(dc,left,y+6,9,9,tones[i]);
        label(dc,left+18,y,pools[i],ink);
        label(dc,left+101,y,percent(m.stock[i]/1e6),muted);
    }
    swprintf(status,80,L"已回收 %.2f 份   ·   1 份为全缸初始养分",m.recycled/1e6);
    label(dc,532,512,status,mint,3);
    const wchar_t* buttons[]={paused?L"继续":L"暂停",L"倍速",lit?L"关灯":L"开灯",rotating()?L"固定":L"轮播"};
    for(int i=0;i<4;++i) {
        const int left=532+i*92;
        rect(dc,left,553,86,37,RGB(25,48,58));
        label(dc,left+26,561,buttons[i],ink);
    }
}
void key(HWND w,int k) {
    if(k==VK_ESCAPE) {DestroyWindow(w);return;}
    if(k==VK_SPACE) holdTime(paused=!paused);
    if(k=='F') speed=speed==1?4:speed==4?8:1;
    if(k=='L') cyberfish::tour::daylight(lit=!lit);
    if(k=='A' || (k>='1' && k<='6')) {
        Serial.input=k=='A'?'a':k;
        frame();
    }
    InvalidateRect(w,nullptr,FALSE);
}
LRESULT CALLBACK windowProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case WM_TIMER: {
        auto now=std::chrono::steady_clock::now();
        if(!paused) debt+=std::min(.1,std::chrono::duration<double>(now-last).count())*24*speed;
        last=now;
        if(debt>=1) {
            while(debt>=1) {frame();debt-=1;}
            InvalidateRect(w,nullptr,FALSE);
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int x=GET_X_LPARAM(lp)-24,y=GET_Y_LPARAM(lp);
        if(x>=0 && x<480 && x%81<75 && y>=553 && y<590) key(w,'1'+x/81);
        x=GET_X_LPARAM(lp)-532;
        if(x>=0 && x<368 && x%92<86 && y>=553 && y<590) {
            const int actions[]={VK_SPACE,'F','L',rotating()?int('1'+currentScene()):'A'};
            key(w,actions[x/92]);
        }
        return 0;
    }
    case WM_KEYDOWN: if(!(lp&(1LL<<30))) key(w,int(wp)); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC real=BeginPaint(w,&ps),mem=CreateCompatibleDC(real);
        auto bmp=CreateCompatibleBitmap(real,width,height);
        auto old=SelectObject(mem,bmp);
        paint(mem);
        BitBlt(real,0,0,width,height,mem,0,0,SRCCOPY);
        SelectObject(mem,old); DeleteObject(bmp); DeleteDC(mem); EndPaint(w,&ps);
        return 0;
    }
    case WM_DESTROY: PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR,int) {
    SetProcessDPIAware();
    WNDCLASSW cls{};
    cls.hInstance=instance;
    cls.lpfnWndProc=windowProc;
    cls.lpszClassName=L"CyberFishLivingTank";
    cls.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls)) return 1;
    const int size[]={16,19,25,15};
    for(int i=0;i<4;++i) fonts[i]=CreateFontW(-size[i],0,0,0,i==2?600:400,FALSE,FALSE,FALSE,
        DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
    setup();
    frame();
    constexpr DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT r{0,0,width,height};
    AdjustWindowRect(&r,style,FALSE);
    auto w=CreateWindowW(cls.lpszClassName,L"CyberFish  ·  溪谷 · 落叶摄食预览",style,CW_USEDEFAULT,CW_USEDEFAULT,
        r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,nullptr);
    if(!w) return 2;
    ShowWindow(w,SW_SHOWNORMAL);
    last=std::chrono::steady_clock::now();
    SetTimer(w,1,10,nullptr);
    MSG m{};
    while(GetMessageW(&m,nullptr,0,0)>0) {TranslateMessage(&m); DispatchMessageW(&m);}
    for(auto f:fonts) DeleteObject(f);
    return 0;
}
