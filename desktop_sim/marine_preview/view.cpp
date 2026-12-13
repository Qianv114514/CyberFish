#include "view.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace m2 {
namespace {
void color(SDL_Renderer* r, SDL_Color c) { SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a); }
void fill(SDL_Renderer* r, SDL_Rect rect, SDL_Color c) {
    color(r,c);
    SDL_RenderFillRect(r,&rect);
}
void stone(SDL_Renderer* r, int x, int y, int w, int h, SDL_Color c) {
    color(r,c);
    for (int dy = -h; dy <= h; ++dy) {
        const double t = double(dy)/h;
        const int dx = int(w * std::sqrt(std::max(0.,1.-t*t)));
        SDL_RenderDrawLine(r,x-dx,y+dy,x+dx,y+dy);
    }
}
void fan(SDL_Renderer* r, float x, float y, float length, float angle, int level) {
    const float endX = x + length*std::sin(angle), endY = y - length*std::cos(angle);
    for (int offset = -level/2; offset <= level/2; ++offset)
        SDL_RenderDrawLineF(r,x+offset,y,endX+offset,endY);
    if (level > 0) {
        fan(r,endX,endY,length*.71F,angle-.42F,level-1);
        fan(r,endX,endY,length*.74F,angle+.39F,level-1);
    }
}
void landscape(SDL_Renderer* r, const Scene& s) {
    static constexpr SDL_Color surface[]={{48,160,159,255},{43,128,176,255},{41,98,111,255}};
    static constexpr SDL_Color deep[]={{5,47,63,255},{5,28,68,255},{10,37,46,255}};
    const auto top = surface[s.index], base = deep[s.index];
    const float clock = s.phase*.000006283185F;
    for (int y = 0; y < tankHeight; ++y) {
        const float t = float(y)/tankHeight;
        auto mix = [t](int a,int b){ return Uint8(a + (b-a)*t); };
        color(r,{mix(top.r,base.r),mix(top.g,base.g),mix(top.b,base.b),255});
        SDL_RenderDrawLine(r,0,y,width,y);
    }
    for (int i = 0; i < 12; ++i) {
        const float x = i*92.F + 25*std::sin(clock + i*.74F);
        const auto alpha = Uint8(20*s.water().light);
        SDL_Vertex ray[] = {{{x,0},{198,245,242,alpha},{}},{{x+33,0},{198,245,242,alpha},{}},
                            {{x-110,360},{198,245,242,0},{}}};
        SDL_RenderGeometry(r,nullptr,ray,3,nullptr,0);
    }
    if (s.index != 1) {
        const bool reef = s.index == 0;
        for (int layer = 0; layer < 3; ++layer) {
            for (int x = 0; x < width; ++x) {
                const float shape = std::sin(x*.009F+layer) + .47F*std::sin(x*.022F+2*layer);
                const int shelf = reef ? 330+layer*42+int(44*shape) : 345+layer*38+int(13*shape);
                color(r,reef ? SDL_Color{Uint8(28-layer*8),Uint8(94-layer*21),Uint8(90-layer*17),255}
                             : SDL_Color{Uint8(51+layer*5),Uint8(83-layer*6),Uint8(77-layer*8),255});
                SDL_RenderDrawLine(r,x,shelf,x,tankHeight-1);
            }
        }
        if (reef) {
            for (int i=0; i<15; ++i) {
                const int x=(i*137+29)%width;
                const int y=386+(i*31)%81;
                stone(r,x,y+4,20+i%7,8+i%4,{23,69,65,255});
                color(r,i%3 ? SDL_Color{178,130,104,255}:SDL_Color{194,151,99,255});
                fan(r,float(x),float(y),float(10+(i*7)%18),.24F*std::sin(float(i)),4);
            }
        } else {
            for (int i=0; i<92; ++i) {
                const int x=(i*719+49)%width, y=392+(i*37)%79;
                const int w=3+(i*11)%22, h=2+i%7;
                stone(r,x,y,w,h,{36,61,63,255});
                stone(r,x-w/6,y-h/3,w*2/3,std::max(1,h/3),{86,109,101,255});
            }
        }
    }
    const Bounds b = s.water().bounds;
    for (int i = 0; i < 72; ++i) {
        const double u = std::fmod(s.phase/1e6 + i*.618033989,1.);
        const double v = .5+.46*std::sin(i*2.39996 + clock*.9);
        const int x = int(width*(b.left + u*(b.right-b.left)));
        const int y = int(tankHeight*(b.top + v*(b.bottom-b.top)));
        color(r,{163,223,216,Uint8(44+i%80)});
        SDL_RenderDrawLine(r,x,y,x+1+i%3,y);
    }
}
}

void View::draw(const Scene& scene, bool bounds) {
    SDL_SetRenderDrawColor(renderer_,10,26,34,255);
    SDL_RenderClear(renderer_);
    if (scene.jellies) {
        if (!jellyArt_) {
            jellyArt_ = std::make_unique<AquariumView>(renderer_,assets_,true);
            if (!jellyArt_->ready()) throw std::runtime_error("Jelly habitat assets unavailable");
        }
        const auto& view = scene.jellies->view;
        jellyArt_->drawActors({0,0,width,tankHeight},view.background(),view.time(),view.actors());
        SDL_RenderSetClipRect(renderer_,nullptr);
    } else {
        jellyArt_.reset();
        landscape(renderer_,scene);
    }
    if (bounds) {
        const auto b = scene.water().bounds;
        SDL_Rect box{int(b.left*width),int(b.top*tankHeight),
                     int((b.right-b.left)*width)-1,int((b.bottom-b.top)*tankHeight)-1};
        color(renderer_,{176,234,218,160});
        SDL_RenderDrawRect(renderer_,&box);
    }
    fill(renderer_,{0,tankHeight,width,height-tankHeight},{12,32,41,255});
    constexpr const wchar_t* titles[]{L"M1 热带礁区",L"太平洋开放水域",L"印度—太平洋底栖区",L"月亮水母栖息地"};
    for (unsigned i=0; i<waters.size(); ++i) {
        const int x = int(i)*width/4;
        if (scene.index==i) fill(renderer_,{x,tankHeight,width/4,3},{101,214,191,255});
        labels_.draw(x+19,tankHeight+14,std::to_wstring(i+1)+L"   "+titles[i],19,
                     scene.index==i ? SDL_Color{215,250,241,255}:SDL_Color{155,177,182,255});
    }
    const auto& water=scene.water();
    const float light=scene.jellies ? scene.jellies->world.snapshot().state().environment.light : water.light;
    labels_.draw(19,tankHeight+65,L"M2 海洋预览   ·   参考深度 "+std::to_wstring(water.depthM)+
                L" m   ·   相对光照 "+std::to_wstring(int(light*100))+L"%",16,{180,202,205,255});
    labels_.draw(570,tankHeight+65,L"1–4 切区     B 活动范围     Esc 保存并退出",16,{180,202,205,255});
}
} // namespace m2
