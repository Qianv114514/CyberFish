#include <Arduino_GFX_Library.h>
#include "panel.hpp"
#include "esp_aquarium.hpp"
#include "cyberfish/ecosystem_presentation.hpp"
#include "prism_tour.hpp"
#ifdef CYBERFISH_LIVING_DEMO
#include "living_view.hpp"
#endif
#include "tour_data.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#ifdef ARDUINO
#include <esp_heap_caps.h>
#endif

namespace cyberfish::tour {
namespace {
namespace a=art;
constexpr const uint16_t* plates[]={a::lagoon,a::forest,a::reef,a::pacific,a::bottom,a::moon};
struct Sheet {
    const uint16_t* color;
    const uint8_t* opacity;
    int w,h;
};
#define SHEET(id,n) Sheet{a::id,a::id##A,a::id##W,a::id##H/n}
constexpr auto ribbon=SHEET(ribbon,1), fern=SHEET(fern,1), broad=SHEET(broadleaf,1);
constexpr auto clown=SHEET(clownfish,24), anemone=SHEET(anemone,24), chromis=SHEET(chromis,24);
constexpr auto sardine=SHEET(sardine,24), manta=SHEET(manta,24), hermit=SHEET(hermit,24), star=SHEET(sea_star,24);
#undef SHEET
struct Pose {
    const Sheet* sheet;
    int x,y,frame;
    bool flip;
    float sway,bank;
};
Rotation rotation;
// One active plate. Fall back to the flash source on a fragmented heap.
uint16_t* cache{};
unsigned cachedScene=6,firstMoving{};
std::array<Pose,32> poses;
unsigned count;
float t;
void place(const Sheet& sheet,float x,float y,float phase,bool flip=false,float sway=0,float bank=0) {
    if (count==poses.size()) return;
    poses[count++]={&sheet,int(x+.5f)-sheet.w/2,int(y+.5f)-sheet.h/2,
        int(phase*24)%24,flip,sway,bank};
}
void animate(float seconds) {
    count=0;
    t=seconds;
    const auto sine=[](float x){return std::sin(x);};
    switch(rotation.scene) {
    case 0: case 1: {
        const bool forest=rotation.scene==1;
        for(int side=0;side<2;++side) {
            for(int i=0;i<(forest?8:4);++i) {
                const auto& plant=i%3==0 ? ribbon:i%3==1?fern:broad;
                const int distance=10+(i*17)%55;
                const int root=forest ? 155+(i*23)%94 : 211+(i*7)%32;
                const bool moving=i>=(forest?6:2);
                place(plant,side?240-distance:distance,root-plant.h/2,0,side,
                      moving ? (i%3==0?6.f:3.f)*sine(.97f*t+side+i*.86f):0.f);
            }
        }
        // Cache all rooted layers except the two nearest plants on each bank.
        const int n=forest?8:4;
        std::rotate(poses.begin()+n-2,poses.begin()+n,poses.begin()+2*n-2);
        break;
    }
    case 2:
        place(anemone,84,151,t*.35f);
        for(int i=0;i<2;++i) {
            const float p=t*.55f+i*3.141593f;
            place(clown,84+42*std::cos(p),115+13*sine(p),t*.88f+i*.37f,sine(p)>0,0,-.16f*std::cos(p));
        }
        for(int i=0;i<9;++i) {
            const float p=t*.46f+i*.052f;
            place(chromis,150+(i%3)*20+22*sine(p)+(i/3%2)*7,
                  43+(i/3)*16+8*sine(.61f*t+i*.29f),t*.97f+i*.31f,std::cos(p)<0,0,.15f*sine(p));
        }
        break;
    case 3: {
        const float p=.29f*t;
        place(manta,120+68*sine(p),151+17*sine(p*2),.32f*t+.05f*sine(t),std::cos(p)>=0,0,.12f*sine(p*2));
        for(int i=0;i<24;++i) {
            const int row=i/6,col=i%6;
            const float turn=.36f*t+row*.093f+col*.05f;
            const float spread=(row==0 || row==3)?.84f:1.f;
            const float wave=.67f*t-.49f*col+row*.14f;
            place(sardine,120+37*sine(turn)+(col-2.5f)*(21+2*sine(p))*spread
                          +(row%2)*9+3*sine(1.2f*t+i*2.4f),
                  40+row*13+13*sine(wave)+3*sine(i*1.7f+1.1f*t),
                  t*1.12f+i*.37f,std::cos(turn)<0,0,.18f*std::cos(wave));
        }
        break;
    }
    case 4: {
        const float p=t*.25f+.4f;
        place(hermit,76+39*sine(p),190+3*sine(2*p),.18f*t+.6f*(t*.25f+sine(p)*.25f),std::cos(p)<0);
        place(star,180+12*sine(.12f*t),210+2*sine(.21f*t),.3f*t);
        break;
    }
    }
}
inline uint16_t blend(unsigned bg,unsigned fg,unsigned alpha) {
    if(alpha==15) return fg;
    unsigned b=15-alpha;
    return ((((bg>>11)*b+(fg>>11)*alpha+7)/15)<<11) |
           (((((bg>>5)&63)*b+((fg>>5)&63)*alpha+7)/15)<<5) |
           (((bg&31)*b+(fg&31)*alpha+7)/15);
}
void draw(uint16_t* dst,int top,int end,const Pose& pose) {
    const auto& s=*pose.sheet;
    if(&s==&hermit || &s==&star || &s==&anemone) {
        const int cy=pose.y+s.h*9/10;
        for(int y=std::max(top,cy-4);y<std::min(end,cy+5);++y) {
            const int radius=s.w*(25-(y-cy)*(y-cy))/60;
            const int cx=pose.x+s.w/2;
            for(int x=std::max(0,cx-radius);x<std::min(240,cx+radius);++x) {
                auto& c=dst[(y-top)*240+x];
                c=blend(c,0x08e4,5-std::abs(y-cy));
            }
        }
    }
    int from=std::max(0,top-pose.y), to=std::min(s.h,end-pose.y);
    for(int row=from;row<to;++row) {
        const float lift=1.f-float(row)/s.h;
        const int left=pose.x+int(pose.sway*lift*lift);
        const int start=std::max(0,-left),stop=std::min(s.w,240-left);
        for(int x=start;x<stop;++x) {
            const int sy=pose.bank==0 ? row : row-int(pose.bank*(x-s.w/2));
            if(sy<0 || sy>=s.h) continue;
            const int k=(pose.frame*s.h+sy)*s.w+(pose.flip?s.w-1-x:x);
            const auto alpha=s.opacity[k];
            if(!alpha) continue;
            auto& pixel=dst[(pose.y+row-top)*240+left+x];
            pixel=blend(pixel,s.color[k],alpha);
        }
    }
}
#ifdef CYBERFISH_LIVING_DEMO
struct Creek {
    eco::LivingTank world;
    eco::Presentation view{eco::HabitatType::Freshwater,eco::Profile::Embedded};
    std::array<uint16_t,32> red{},blue{};
    std::array<uint16_t,64> green{};
    void shade(float light) {
        for(unsigned i=0;i<32;++i) {
            red[i]=unsigned(i*(.46f+.54f*light)+.5f)<<11;
            blue[i]=unsigned(i*(.78f+.22f*light)+.5f);
        }
        for(unsigned i=0;i<64;++i) green[i]=unsigned(i*(.59f+.41f*light)+.5f)<<5;
    }
    uint16_t tint(uint16_t p) const { return red[p>>11]|green[(p>>5)&63]|blue[p&31]; }
    std::array<SwimPose,eco::maxOrganisms> swim{};
    std::array<HabitatAnimal,eco::maxOrganisms> other{};
    void sizes(SceneActors& actors) {
        const auto s=world.snapshot().state();
        unsigned f=0,n=0;
        for(unsigned i=0;i<s.size;++i) {
            const auto& o=s.organisms[i];
            if(eco::definition(o.species)->diet==eco::Diet::Omnivore) {
                swim[f]=actors.swim[f];
                swim[f++].growth=world.growth(i);
            } else {
                other[n]=actors.animals[n];
                other[n].width*=.49f+.34f*world.growth(i);
                ++n;
            }
        }
        for(int pass=0;pass<5;++pass) for(unsigned i=0;i<n;++i) {
            auto& p=other[i].position;
            for(unsigned j=i+1;j<n;++j) {
                auto& q=other[j].position;
                auto diff=p-q;
                float dist=diff.length();
                float gap=(other[i].width+other[j].width)*115;
                if(dist<gap) {
                    auto delta=(dist>.01f?diff/dist:Vec2{1,0})*((gap-dist)*.5f);
                    p+=delta;
                    q=q-delta;
                }
            }
            p.x=std::clamp(p.x,18.f,222.f);
            p.y=std::clamp(p.y,s.habitat==eco::HabitatType::Freshwater?191.f:32.f,222.f);
        }
        actors.swim={swim.data(),f};
        actors.animals={other.data(),n};
    }
    eco::EcosystemState previous{};
    double accumulated{};
    void run(double dt,bool visible) {
        accumulated+=dt;
        unsigned ticks=0;
        while(accumulated+1e-10>=eco::SimulationClock::step) {
            previous=world.snapshot().state();
            world.step();
            ++ticks;
            accumulated-=eco::SimulationClock::step;
        }
        if(visible) {
            const auto snap=world.snapshot();
            view.update(snap,ticks,float(accumulated*eco::ticksPerSecond),&previous);
            shade(snap.state().environment.light);
        }
    }
};
Creek& creek() { static Creek instance; return instance; }
#endif
struct Tank {
    eco::Ecosystem world;
    eco::Presentation view;
    explicit Tank(eco::HabitatType h):world(h,eco::Profile::Embedded),view(h,eco::Profile::Embedded) {
        view.update(world.snapshot(),0);
    }
};
Tank& tank(bool sea) {
    if (sea) { static Tank ocean(eco::HabitatType::Marine); return ocean; }
    static Tank river(eco::HabitatType::Freshwater);
    return river;
}
// Keep small-screen silhouettes separate without changing the ecology or saves.
std::array<Fish,eco::maxOrganisms> visible;
void spread(SceneActors& actors) {
    const auto size=actors.fish.size();
    if(!size || size>visible.size()) return;
    std::copy_n(actors.fish.begin(),size,visible.begin());
    for(unsigned i=0;i<size;++i) {
        auto& f=visible[i];
        f.position.x=120+(f.position.x-120)*1.12f;
        f.position.y=103+(f.position.y-103)*1.08f;
    }
    for(int pass=0;pass<5;++pass) {
        for(unsigned i=0;i<size;++i) {
            auto& p=visible[i].position;
            for(unsigned j=i+1;j<size;++j) {
                auto& q=visible[j].position;
                const Vec2 delta=p-q;
                const float d=delta.length();
                if(d<34) {
                    auto share=(d>.01f?delta/d:Vec2{0,1})*((34-d)*.5f);
                    p+=share;
                    q=q-share;
                }
            }
            p.x=std::clamp(p.x,25.f,214.f);
            p.y=std::clamp(p.y,26.f,178.f);
        }
    }
    actors.fish={visible.data(),size};
}
alignas(4) std::array<uint16_t,esp::width*esp::rowsPerTransfer> band{};
unsigned lastFrame,reportStart,frames,drawUs,lcdUs,gap;
double sceneTime[6]{};
bool ready;
}
#ifdef CYBERFISH_LIVING_DEMO
static bool frozen=false;
void holdTime(bool paused) { frozen=paused; }
unsigned currentScene() { return rotation.scene; }
bool rotating() { return rotation.automatic; }
void daylight(bool on) {
    creek().world.setLight(on);
}
#ifndef ARDUINO
std::uint64_t previewTick(bool sea) { return tank(sea).world.snapshot().state().tick; }
#endif
Reading creekReading() {
    const auto& w=creek().world;
    const auto& c=w.cycle();
    const auto s=w.snapshot().state();
    unsigned feeding=0,fish=0,shrimp=0,snails=0,juveniles=0;
    float hunger=0;
    for(unsigned i=0;i<s.size;++i) {
        feeding+=s.organisms[i].behavior==eco::Behavior::Forage;
        hunger+=s.organisms[i].hunger;
        fish+=eco::definition(s.organisms[i].species)->diet==eco::Diet::Omnivore;
        shrimp+=s.organisms[i].species==eco::SpeciesId::BlueDream;
        snails+=s.organisms[i].species==eco::SpeciesId::RiverSnail;
        juveniles+=w.growth(i)<1;
    }
    return {s.tick,c.consumed,c.recycled,c.produced,c.stock,c.total(),feeding,
            s.environment.light,s.environment.oxygen,s.environment.phase,s.size?hunger/s.size:0,
            s.size,fish,shrimp,snails,c.fleas.size,c.scuds.size,juveniles,c.births,c.deaths,c.catches,c.scuds.eaten};
}
// Tiny animals use the same coordinates as the food web, behind larger silhouettes.
void benthos(uint16_t* data,int top,int rows) {
    const auto& c=creek().world.cycle();
    auto dot=[&](int x,int y,unsigned color,unsigned alpha) {
        if(x<0 || x>=240 || y<top || y>=top+rows) return;
        auto& p=data[(y-top)*240+x];
        p=blend(p,color,alpha);
    };
    // Bronze, tapered leaves: a pale vein, a dark underside and a few short
    // chips only on a real bite. Use the simulation clock for pause and replay.
    for(unsigned j=0;j<c.leaves.size();++j) {
        const auto& leaf=c.leaves[j];
        if(!leaf.mass && !leaf.flash) continue;
        const auto pos=leaf.position();
        const int x=int(pos.x*240),y=int(pos.y*240);
        if(y<top-5 || y>=top+rows+8) continue;
        const int side=(j+leaf.serial)%2?1:-1;
        if(leaf.mass) {
            const int half=1+int(5*leaf.mass/eco::NutrientCycle::leafSize);
            for(int k=-half;k<=half;++k) {
                const int u=x+k*side,v=y-k/(leaf.fall?2:4);
                const int d=std::min(2,(half-std::abs(k)+1)/2);
                if(!leaf.fall) dot(u,v+d+1,0x1881,6);
                for(int dy=-d;dy<=d;++dy)
                    dot(u,v+dy,dy<0?0xcce7:dy>0?0x82e4:0xeda9,dy?13:15);
            }
            dot(x-(half+1)*side,y+half/4,0xa405,11);
        }
        if(leaf.flash){
            const int age=9-int(leaf.flash);
            dot(x+side*(2+age/2),y-1-age*3/4,0xff0f,15-age);
            dot(x-side*(1+age/3),y-2-age/2,0xe569,14-age);
        }
    }
    for(unsigned i=0;i<c.fleas.size;++i) {
        const auto& a=c.fleas.members[i];
        const int x=int(a.position.x*240), y=int(a.position.y*240);
        if(y<top-3 || y>top+rows+2) continue;
        const int side=a.velocity.x<0?-1:1;
        dot(x,y,0xff72,13);
        dot(x,y+1,0xed6a,10);
        dot(x+side,y-1,0x3104,13);
        dot(x-side,y,0xffba,8);
        if(a.age>18) {
            const int lift=a.velocity.y<0?2:1;
            dot(x+2*side,y-lift,0xffdc,8);
            dot(x-side,y-lift,0xffdc,8);
            dot(x-side,y+2,0xff32,7);
        }
    }
    for(unsigned i=0;i<c.scuds.size;++i) {
        const auto& a=c.scuds.members[i];
        const int x=int(a.position.x*240),y=int(a.position.y*240);
        if(y<top-5 || y>top+rows+4) continue;
        const int side=a.velocity.x<0?-1:1;
        const int stride=int(7*t+a.id)%2;
        for(int j=-4;j<=3;++j) {
            const int u=x+j*side,v=y+(j*j/6)-1;
            dot(u,v-1,0xff52,11);
            dot(u,v,(j%2)?0xcbc5:0xf52a,14);
            dot(u,v+1,0x69c2,11);
            if(j%2) dot(u+stride,v+2,0xff13,10);
        }
        dot(x+3*side,y,0x1000,15);
        dot(x+4*side,y-1,0xfeb1,12);
        dot(x+5*side,y-2,0xff71,9);
        dot(x+6*side,y-2-stride,0xff71,6);
        dot(x-3*side,y+3,0xfeb1,10);
    }
}
#endif
void backdrop(uint16_t* data,int top,int rows) {
    if(cache && cachedScene!=rotation.scene) {
        cachedScene=rotation.scene;
        std::memcpy(cache,plates[cachedScene],240*240*2);
        firstMoving=cachedScene<2 ? count-4 : 0;
        for(unsigned i=0;i<firstMoving;++i) draw(cache,0,240,poses[i]);
    }
    const auto* plate=cache?cache:plates[rotation.scene];
    std::memcpy(data,plate+top*240,rows*480);
    for(unsigned i=firstMoving;i<count;++i) draw(data,top,top+rows,poses[i]);
#ifdef CYBERFISH_LIVING_DEMO
    if(rotation.scene==0) benthos(data,top,rows);
#endif
    for(int i=0;i<44;++i) {
        const int y=239-(int(t*(1.7f+.48f*(i%7)))+i*41)%240;
        if(y<top || y>=top+rows) continue;
        const int x=12+(i*79)%216+int(8*std::sin(.45f*t+i));
        auto& pixel=data[(y-top)*240+x];
        pixel=blend(pixel,0xb73e,2+i%4);
    }
}

void begin() {
#ifdef CYBERFISH_LIVING_DEMO
    rotation.command('1');
    (void)creek();
#endif
    Serial.begin(115200);
    ready=board::beginPanel();
    (void)tank(false);
    (void)tank(true);
#ifdef ARDUINO
    cache=static_cast<uint16_t*>(heap_caps_malloc(240*240*2,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
#elif !defined(TOUR_WITHOUT_CACHE)
    static uint16_t storage[240*240];
    cache=storage;
#endif
    Serial.printf("Tour cache=%u\n",unsigned(cache!=nullptr));
    Serial.printf("Tour panel_init=%u psram_bytes=%u\n",unsigned(ready),ESP.getPsramSize());
    reportStart=lastFrame=micros();
}
void update() {
    const unsigned now=micros(), elapsed=now-lastFrame;
    if(!ready || elapsed<1000000U/24) { delay(1); return; }
    lastFrame=now;
    const auto prev=rotation.scene;
    rotation.advance(elapsed);
    if(Serial.available()) rotation.command(Serial.read());
    const auto scene=rotation.scene;
    if(prev!=scene) {
        reportStart=now-elapsed;
        frames=drawUs=lcdUs=gap=0;
    }
    gap=std::max(gap,elapsed);
    double dt=elapsed*1e-6;
#ifdef CYBERFISH_LIVING_DEMO
    if(frozen) dt=0;
#endif
    auto& track=sceneTime[scene];
    track+=dt;
    if(track>=3600) track-=3600;
    animate(float(track));
    auto& active=tank(scene==5);
    auto* view=&active.view;
#ifdef CYBERFISH_LIVING_DEMO
    creek().run(dt,scene==0);
    if(scene==0) {
        view=&creek().view;
        // Only foreground plants move relative to the cached river bed.
        const auto& cycle=creek().world.cycle();
        const float growth=std::clamp(cycle.fraction(eco::NutrientCycle::Plants)/.16f,0.f,1.f);
        for(unsigned i=count-4;i<count;++i) {
            poses[i].y+=int((1.f-growth)*poses[i].sheet->h*.32f);
            poses[i].sway*=.6f+.4f*growth;
        }
    }
#endif
    if(view==&active.view && (scene<2 || scene==5)) {
        auto before=active.world.snapshot();
        auto ticks=active.world.advance(dt);
        static eco::EcosystemState prior[2]{};
        auto& state=prior[scene==5];
        if(ticks) state=before.state();
        active.view.update(active.world.snapshot(),ticks,active.world.renderFraction(),&state);
    }
    auto actors=view->actors();
#ifdef CYBERFISH_LIVING_DEMO
    if(scene==0) creek().sizes(actors);
#endif
    if(scene<2) spread(actors);
    const auto start=micros();
    for(int y=0;y<240;y+=esp::rowsPerTransfer) {
        if(scene>=2 && scene<=4) backdrop(band.data(),y,esp::rowsPerTransfer);
        else if(!esp::renderActorsRows(band,y,esp::rowsPerTransfer,view->background(),actors,view->time())) return;
#ifdef CYBERFISH_LIVING_DEMO
        if(scene==0) {
            const auto& stream=creek();
            for(auto& p:band) p=stream.tint(p);
        }
#endif
        const auto transfer=micros();
        board::panel.draw16bitRGBBitmap(0,y,band.data(),240,esp::rowsPerTransfer);
        lcdUs+=micros()-transfer;
    }
    drawUs+=micros()-start;
    ++frames;
    if(now-reportStart>=2000000U) {
        Serial.printf("Tour scene=%u auto=%u frames=%u interval_us=%u draw_us=%u lcd_us=%u heap=%u max_gap_us=%u\n",
                      scene+1,unsigned(rotation.automatic),frames,now-reportStart,(drawUs-lcdUs)/frames,lcdUs/frames,ESP.getFreeHeap(),gap);
        frames=drawUs=lcdUs=gap=0;
        reportStart=now;
    }
}
}
void setup() { cyberfish::tour::begin(); }
void loop() { cyberfish::tour::update(); }
