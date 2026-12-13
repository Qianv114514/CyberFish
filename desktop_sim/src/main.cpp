#include <SDL.h>
#include "aquarium_view.hpp"
#include "ui_strings_zh.hpp"
#include "labels.hpp"
#include "cyberfish/pic_flip_fluid.hpp"
#include "esp_aquarium.hpp"

#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <string>
#include <vector>

namespace {
using cyberfish::Vec2;
using cyberfish::Habitat;
using Clock = std::chrono::steady_clock;
constexpr SDL_Color paper{235, 244, 231}, quiet{147, 178, 166}, green{203, 228, 158};

void box(SDL_Renderer* renderer, SDL_Rect bounds, SDL_Color c, bool fill = true) {
    SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, 255);
    if (fill) SDL_RenderFillRect(renderer, &bounds);
    else SDL_RenderDrawRect(renderer, &bounds);
}

struct Layout {
    SDL_Rect tank, side, feed, pause, flow, pic, reset;
};
Layout layout(int width, int height, bool theatre) {
    Layout result{};
    result.tank = theatre ? SDL_Rect{0, 0, width, height} : SDL_Rect{20, 77, width - 290, height - 125};
    if (theatre) return result;
    result.side = {width - 252, 77, 232, height - 125};
    const int x = result.side.x + 16, y = result.side.y;
    result.feed = {x, y + 119, 200, 42};
    result.pause = {x, y + 169, 200, 34};
    result.flow = {x, y + 251, 200, 32};
    result.pic = {x, y + 287, 200, 32};
    result.reset = {x, y + 348, 200, 33};
    return result;
}

Vec2 toWorld(int x, int y, SDL_Rect tank) {
    return {240.0F * (x - tank.x) / tank.w, 240.0F * (y - tank.y) / tank.h};
}
SDL_FPoint toScreen(Vec2 position, SDL_Rect tank) {
    return {tank.x + position.x * tank.w / 240.0F, tank.y + position.y * tank.h / 240.0F};
}
bool hit(SDL_Rect rect, int x, int y) {
    const SDL_Point point{x,y};
    return SDL_PointInRect(&point, &rect) == SDL_TRUE;
}

void environmentKey(cyberfish::SimulationWorld& world, SDL_Keycode key) {
    using cyberfish::EffectQuality;
    switch (key) {
    case SDLK_0: world.environment().resume(); break;
    case SDLK_1: world.environment().lockPhase(0.0); break;
    case SDLK_2: world.environment().lockPhase(0.25); break;
    case SDLK_3: world.environment().lockPhase(0.5); break;
    case SDLK_4: world.environment().lockPhase(0.75); break;
    case SDLK_q: {
        const auto next = (static_cast<int>(world.quality()) + 1) % 3;
        world.setQuality(static_cast<EffectQuality>(next));
        break;
    }
    case SDLK_5: world.effects().plantMotion = !world.effects().plantMotion; break;
    case SDLK_6: world.effects().caustics = !world.effects().caustics; break;
    case SDLK_7: world.effects().bubbles = !world.effects().bubbles; break;
    case SDLK_8: world.effects().silt = !world.effects().silt; break;
    default: break;
    }
}

struct FluidPreview {
    std::size_t columns{32};
    std::size_t rows{32};
    std::size_t particles{338};
};

bool cycleHabitat(cyberfish::SimulationWorld& world) {
    const auto habitat = world.config().habitat;
    if (habitat == Habitat::Classic) return false;
    world.setHabitat(habitat == Habitat::Marine ? Habitat::Freshwater : Habitat::Marine);
    world.setTilt({0.08F,-0.015F});
    return true;
}

void feedOrRipple(cyberfish::SimulationWorld& world, Vec2 point) {
    if (world.config().habitat == Habitat::Marine) world.disturb(point,{0,-36},34);
    else (void)world.tryFeed(point);
}

class Session {
public:
    explicit Session(FluidPreview profile = {}, Habitat habitat = Habitat::Classic)
        : world(config(habitat)), fluid(seedFluid(profile)), fluidProfile(profile) {
        world.setTilt({0.08F, -0.015F});
    }
    void reset() {
        world.reset();
        world.setTilt({0.08F, -0.015F});
        fluid = seedFluid(fluidProfile);
        time = 0.0F;
    }
    void advance(double dt) {
        if (paused) return;
        world.advance(dt);
        time = static_cast<float>((world.tickCount() % 216000U) * world.config().fixedTimeStep);
        if (showPic && world.config().habitat != Habitat::Marine)
            fluid.step(std::min(dt, 1.0 / 30.0));
    }
    void disturb(Vec2 point, Vec2 velocity, float radius) {
        world.disturb(point, velocity, radius);
        fluid.addImpulse(point, velocity * 0.85F, radius);
    }
    bool handle(const SDL_Event& event, const Layout& fitted) {
        if (event.type == SDL_QUIT) return false;
        if (event.type == SDL_KEYDOWN && event.key.repeat == 0) {
            switch (event.key.keysym.sym) {
            case SDLK_ESCAPE: if (theatre) theatre = false; else return false; break;
            case SDLK_SPACE: paused = !paused; break;
            case SDLK_f: primaryAction(); break;
            case SDLK_TAB: if (cycleHabitat(world)) time = 0.0F; break;
            case SDLK_d: disturb({120, 120}, {-28, -40}, 48); break;
            case SDLK_r: reset(); break;
            case SDLK_v: showFlow = !showFlow; break;
            case SDLK_p: showPic = !showPic; break;
            case SDLK_h: showStats = !showStats; break;
            case SDLK_F11: theatre = !theatre; break;
            case SDLK_UP: world.setTilt({0,-0.7F}); break;
            case SDLK_DOWN: world.setTilt({0,0.7F}); break;
            case SDLK_LEFT: world.setTilt({-0.7F,0}); break;
            case SDLK_RIGHT: world.setTilt({0.7F,0}); break;
            case SDLK_t: world.setTilt({}); break;
            default: environmentKey(world, event.key.keysym.sym); break;
            }
        }
        if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
            const int x = event.button.x, y = event.button.y;
            if (hit(fitted.feed,x,y)) primaryAction();
            else if (hit(fitted.pause,x,y)) paused = !paused;
            else if (hit(fitted.flow,x,y)) showFlow = !showFlow;
            else if (hit(fitted.pic,x,y)) showPic = !showPic;
            else if (hit(fitted.reset,x,y)) reset();
            else if (hit(fitted.tank,x,y)) {
                const auto point = toWorld(x,y,fitted.tank);
                if (event.button.clicks > 1) disturb(point,{0,-44},32);
                else feedOrRipple(world,point);
            }
        }
        if (event.type == SDL_MOUSEMOTION && (event.motion.state & SDL_BUTTON_RMASK) &&
            hit(fitted.tank,event.motion.x,event.motion.y)) {
            const auto point = toWorld(event.motion.x,event.motion.y,fitted.tank);
            disturb(point,{event.motion.xrel * 0.3F,event.motion.yrel * 0.3F},25);
        }
        return true;
    }
    cyberfish::SimulationWorld world;
    cyberfish::PicFlipFluid fluid;
    float time{};
    bool paused{}, showFlow{}, showPic{}, theatre{}, showStats{true};
private:
    FluidPreview fluidProfile;
    void primaryAction() {
        feedOrRipple(world,{120,world.config().habitat == Habitat::Marine ? 115.0F : 6.0F});
    }
    static cyberfish::SimulationConfig config(Habitat habitat) {
        cyberfish::SimulationConfig settings;
        settings.fishCount = 9;
        settings.maxFish = 18;
        settings.habitat = habitat;
        return settings;
    }
    static cyberfish::PicFlipFluid seedFluid(FluidPreview profile) {
        cyberfish::PicFlipFluid result({profile.columns,profile.rows,110.0F,0.93F,800});
        for (std::size_t index = 0; index < profile.particles; ++index) {
            const float x = 25.0F + (index % 26) * 7.0F;
            const float y = 88.0F + (index / 26) * 7.0F;
            (void)result.addParticle({x, y});
        }
        return result;
    }
};

void debugLayers(SDL_Renderer* renderer, SDL_Rect tank, const Session& session) {
    SDL_RenderSetClipRect(renderer, &tank);
    if (session.showFlow) {
        SDL_SetRenderDrawColor(renderer, 95,229,214,112);
        for (int y = 0; y < 10; ++y) {
            for (int x = 0; x < 12; ++x) {
                const Vec2 point{x*20.0F+10.0F,y*24.0F+12.0F};
                const auto velocity = (session.world.flow().sample(point) * 2.0F).limited(12.0F);
                if (velocity.lengthSquared() < 1.0F) continue;
                const auto p = toScreen(point,tank);
                const Vec2 end{p.x + velocity.x, p.y + velocity.y};
                SDL_RenderDrawLineF(renderer,p.x,p.y,end.x,end.y);
                const auto back = velocity.normalized() * 3.0F;
                SDL_RenderDrawLineF(renderer,end.x,end.y,end.x-back.x-back.y,end.y-back.y+back.x);
                SDL_RenderDrawLineF(renderer,end.x,end.y,end.x-back.x+back.y,end.y-back.y-back.x);
            }
        }
    }
    if (session.showPic && session.world.config().habitat != Habitat::Marine) {
        SDL_SetRenderDrawColor(renderer,166,146,254,162);
        for (const auto& p : session.fluid.particles()) {
            const auto at = toScreen(p.position,tank);
            const SDL_FRect point{at.x,at.y,2.5F,2.5F};
            SDL_RenderFillRectF(renderer,&point);
        }
    }
    SDL_RenderSetClipRect(renderer,nullptr);
}

std::size_t workingSet() {
    PROCESS_MEMORY_COUNTERS pmc{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) return 0;
    return pmc.WorkingSetSize;
}

void drawInterface(SDL_Renderer* renderer, Labels& labels, const Layout& fitted,
               const Session& session, int width, int height, double fps, std::size_t memory,
               const std::array<float, 60>& history, std::size_t frame) {
    if (session.theatre) return;
    box(renderer, fitted.tank, {67, 90, 74}, false);
    box(renderer, fitted.side, {19, 33, 30});
    box(renderer, fitted.side, {46, 67, 56}, false);
    labels.draw(20, 13, cyberfish::eco::ui_zh::immersiveTitle, 30, paper, false, true);
    labels.draw(width - 249, 30, cyberfish::eco::ui_zh::fullscreenHelp, 15, quiet);
    const auto habitat = session.world.config().habitat;
    const bool marine = habitat == Habitat::Marine;
    if (habitat != Habitat::Classic) labels.draw(width-425,30,cyberfish::eco::ui_zh::switchHabitatDesktop,15,quiet);
    labels.draw(20,height-34,marine ? cyberfish::eco::ui_zh::marineMouseHelp :
                cyberfish::eco::ui_zh::freshwaterMouseHelp,14,quiet);
    const int x = fitted.side.x + 16, y = fitted.side.y;
    labels.draw(x,y+17,marine ? cyberfish::eco::ui_zh::moonJelliesTitle : cyberfish::eco::ui_zh::aquariumTitle,27,paper,true);
    wchar_t count[64]{};
    if(marine) labels.draw(x,y+62,cyberfish::eco::ui_zh::threeJellies,20,paper,false,true);
    else {std::swprintf(count,std::size(count),cyberfish::eco::ui_zh::fishCountFormat,unsigned(session.world.fish().fish().size()));
          labels.draw(x,y+62,count,20,paper,false,true);}
    const auto fpsLabel = fps > 0 ? std::to_wstring(static_cast<int>(fps)) + L" FPS" : L"— FPS";
    labels.draw(x + 94, y + 62, fpsLabel, 19, green, false, true);
    if(marine) labels.draw(x,y+90,cyberfish::eco::ui_zh::marineHabitatLabel,13,quiet);
    else {std::swprintf(count,std::size(count),cyberfish::eco::ui_zh::foodCountFormat,unsigned(session.world.food().activeCount()));
          labels.draw(x,y+90,count,13,quiet);}
    int mouseX{}, mouseY{};
    SDL_GetMouseState(&mouseX, &mouseY);
    auto button = [&](SDL_Rect bounds, const wchar_t* title, const wchar_t* key, bool primary, bool toggled) {
        const bool hover = hit(bounds,mouseX,mouseY);
        const SDL_Color fill = primary ? (hover ? SDL_Color{218,236,186} : green) :
            (hover ? SDL_Color{40,62,51} : toggled ? SDL_Color{49,72,50} : SDL_Color{25,45,39});
        box(renderer,bounds,fill);
        if (!primary) box(renderer,bounds,{57,78,63},false);
        labels.draw(bounds.x + 11,bounds.y + (bounds.h - 17) / 2,title,15,
                    primary ? SDL_Color{24,39,27} : paper,false,true);
        labels.draw(bounds.x + bounds.w - 51,bounds.y + (bounds.h - 16) / 2,key,13,
                    primary ? SDL_Color{56,77,45} : quiet);
    };
    button(fitted.feed,marine ? cyberfish::eco::ui_zh::disturbWater : cyberfish::eco::ui_zh::feedAquarium,L"F",true,false);
    button(fitted.pause,session.paused ? cyberfish::eco::ui_zh::resume : cyberfish::eco::ui_zh::pause,L"Space",false,session.paused);
    labels.draw(x,y+222,cyberfish::eco::ui_zh::simulationLayers,14,quiet,false,true);
    button(fitted.flow,cyberfish::eco::ui_zh::flowVectors,session.showFlow ? cyberfish::eco::ui_zh::on : cyberfish::eco::ui_zh::off,false,session.showFlow);
    if (!marine) button(fitted.pic,cyberfish::eco::ui_zh::picFlip,session.showPic ? cyberfish::eco::ui_zh::on : cyberfish::eco::ui_zh::off,false,session.showPic);
    button(fitted.reset,cyberfish::eco::ui_zh::resetAquarium,L"R",false,false);
    constexpr const wchar_t* stages[]{cyberfish::eco::ui_zh::stageDawn,cyberfish::eco::ui_zh::stageDay,cyberfish::eco::ui_zh::stageDusk,cyberfish::eco::ui_zh::stageNight};
    constexpr const wchar_t* qualities[]{cyberfish::eco::ui_zh::qualityLow,cyberfish::eco::ui_zh::qualityMedium,cyberfish::eco::ui_zh::qualityDisplayHigh};
    const auto stage = static_cast<int>(session.world.environment().sample().stage);
    const auto quality = static_cast<int>(session.world.quality());
    wchar_t setting[64]{};
    std::swprintf(setting,std::size(setting),cyberfish::eco::ui_zh::stageQualityFormat,stages[stage],qualities[quality]);
    labels.draw(x,y+386,setting,13,quiet);
    if (!session.showStats || fitted.side.h < 500) return;
    labels.draw(x,y+410,cyberfish::eco::ui_zh::frameTime,14,quiet,false,true);
    const int graphBottom = y+475;
    box(renderer,{x,graphBottom,200,1},{62,88,69});
    for (std::size_t i = 0; i < history.size(); ++i) {
        const float ms = history[(frame + i) % history.size()];
        const int value = static_cast<int>(std::min(39.0F,ms * 1.55F));
        box(renderer,{x + static_cast<int>(i)*3,graphBottom-value,2,value},{114,158,118});
    }
    std::swprintf(setting,std::size(setting),cyberfish::eco::ui_zh::workingSetFormat,unsigned(memory/(1024U*1024U)));
    labels.draw(x,graphBottom+11,setting,13,quiet);
}

bool saveCapture(SDL_Renderer* renderer, const char* path) {
    int width{}, height{};
    if (SDL_GetRendererOutputSize(renderer,&width,&height) != 0) return false;
    const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> surface(
        SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
    return surface && SDL_RenderReadPixels(renderer,nullptr,surface->format->format,surface->pixels,
                                          surface->pitch) == 0 && SDL_SaveBMP(surface.get(),path) == 0;
}

struct EspPreviewState {
    cyberfish::SimulationWorld world;
    bool paused{};
    explicit EspPreviewState(Habitat habitat = Habitat::Classic)
        : world(cyberfish::esp::displayConfig(habitat)) { world.setTilt({0.08F,-0.015F}); }
    void advance(double elapsed) { if (!paused) world.advance(elapsed); }
    bool key(const SDL_KeyboardEvent& keyEvent) {
        if (keyEvent.repeat) return true;
        switch (keyEvent.keysym.sym) {
        case SDLK_ESCAPE: return false;
        case SDLK_f: feedOrRipple(world,{120,world.config().habitat == Habitat::Marine ? 115.0F : 8.0F}); break;
        case SDLK_TAB: (void)cycleHabitat(world); break;
        case SDLK_d: world.disturb({120,120},{-28,-40},48); break;
        case SDLK_SPACE: paused = !paused; break;
        case SDLK_r: world.reset(); world.setTilt({0.08F,-0.015F}); break;
        default: environmentKey(world, keyEvent.keysym.sym); break;
        }
        return true;
    }
};

int runEspPreview(SDL_Renderer* renderer, const char* capturePath, unsigned ticks, double phase,
                  bool feedCapture, Habitat habitat) {
    constexpr int side = cyberfish::esp::width;
    using Texture = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;
    Texture frame(SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING,
                                    side, side), SDL_DestroyTexture);
    if (!frame) return 1;
    SDL_SetTextureScaleMode(frame.get(), SDL_ScaleModeNearest);
    SDL_RenderSetLogicalSize(renderer, side, side);
    SDL_RenderSetIntegerScale(renderer, SDL_TRUE);
    EspPreviewState session(habitat);
    auto& world = session.world;
    if (phase >= 0.0) world.environment().lockPhase(phase);
    if (capturePath)
        for (unsigned i = 0; i < ticks; ++i) world.advance(1.0/60.0);
    if (feedCapture) (void)world.tryFeed({120,12});
    std::vector<std::uint16_t> pixels(cyberfish::esp::pixelCount);
    auto previous = Clock::now();
    for (;;) {
        const auto now = Clock::now();
        if (!capturePath) session.advance(std::chrono::duration<double>(now-previous).count());
        previous = now;
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) return 0;
            if (event.type == SDL_KEYDOWN && !session.key(event.key)) return 0;
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT &&
                hit({0,0,side,side},event.button.x,event.button.y)) {
                const Vec2 point{static_cast<float>(event.button.x),static_cast<float>(event.button.y)};
                if (event.button.clicks > 1) world.disturb(point,{0,-44},32);
                else feedOrRipple(world,point);
            }
            if (event.type == SDL_MOUSEMOTION && (event.motion.state & SDL_BUTTON_RMASK) &&
                hit({0,0,side,side},event.motion.x,event.motion.y)) {
                world.disturb({static_cast<float>(event.motion.x),static_cast<float>(event.motion.y)},
                              {event.motion.xrel*0.3F,event.motion.yrel*0.3F},25);
            }
        }
        if (!cyberfish::esp::render(pixels,world) ||
            SDL_UpdateTexture(frame.get(),nullptr,pixels.data(),side*sizeof(std::uint16_t)) != 0) return 1;
        SDL_SetRenderDrawColor(renderer,0,0,0,255);
        SDL_RenderClear(renderer);
        if (SDL_RenderCopy(renderer,frame.get(),nullptr,nullptr) != 0) return 1;
        if (capturePath) return saveCapture(renderer,capturePath) ? 0 : 1;
        SDL_RenderPresent(renderer);
        // Preview the expected device cadence while the world uses its fixed simulation step.
        const auto work = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-now).count();
        if (work < 33) SDL_Delay(static_cast<Uint32>(33-work));
    }
}

bool smokeTest() {
    Session session;
    const auto fitted = layout(1180,790,false);
    auto key = [&](SDL_Keycode code) {
        SDL_Event event{};
        event.type = SDL_KEYDOWN;
        event.key.keysym.sym = code;
        return session.handle(event,fitted);
    };
    auto click = [&](SDL_Rect button, Uint8 count) {
        SDL_Event event{};
        event.type = SDL_MOUSEBUTTONDOWN;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.clicks = count;
        event.button.x = button.x + button.w/2;
        event.button.y = button.y + button.h/2;
        return session.handle(event,fitted);
    };
    click(fitted.feed,1);
    if (session.world.food().activeCount() == 0) return false;
    click(fitted.pause,1);
    session.advance(0.1);
    if (!session.paused || session.world.tickCount() != 0 || session.time != 0.0F) return false;
    key(SDLK_SPACE);
    session.advance(0.1);
    click(fitted.flow,1);
    key(SDLK_p);
    click(fitted.tank,2);
    if (session.paused || !session.showFlow || !session.showPic ||
        session.world.tickCount() == 0 || session.world.flow().sample({120,120}).lengthSquared() == 0.0F)
        return false;
    key(SDLK_r);
    key(SDLK_4);
    if (session.world.environment().sample().stage != cyberfish::DayStage::Night) return false;
    key(SDLK_0);
    key(SDLK_q);
    key(SDLK_6);
    if (session.world.quality() != cyberfish::EffectQuality::Low || session.world.effects().caustics) return false;
    SDL_Event motion{};
    motion.type = SDL_MOUSEMOTION;
    motion.motion.state = SDL_BUTTON_RMASK;
    motion.motion.x = fitted.tank.x + fitted.tank.w/2;
    motion.motion.y = fitted.tank.y + fitted.tank.h/2;
    motion.motion.xrel = 40;
    session.handle(motion,fitted);
    if (session.world.flow().sample({120,120}).x <= 0.0F) return false;
    key(SDLK_F11);
    const auto immersive = layout(900,640,session.theatre);
    if (immersive.tank.w != 900 || immersive.tank.h != 640) return false;
    key(SDLK_ESCAPE);
    if (session.theatre || session.world.food().activeCount() || session.time != 0.0F ||
        session.world.fish().fish().size() != 9) return false;

    Session habitats({},Habitat::Freshwater);
    EspPreviewState device(Habitat::Freshwater);
    const auto both = [&](SDL_Keycode key, Uint8 repeat = 0) {
        SDL_Event event{};
        event.type = SDL_KEYDOWN;
        event.key.keysym.sym = key;
        event.key.repeat = repeat;
        return habitats.handle(event,fitted) && device.key(event.key);
    };
    if (!both(SDLK_4) || !both(SDLK_SPACE) || !both(SDLK_TAB) || !both(SDLK_TAB,1) || !both(SDLK_f))
        return false;
    for (auto* world : {&habitats.world,&device.world}) {
        if (world->config().habitat != Habitat::Marine || world->habitatLife().animals().size() != 3 ||
            world->environment().sample().stage != cyberfish::DayStage::Night ||
            world->food().activeCount() != 0) return false;
    }
    habitats.advance(.1);
    device.advance(.1);
    if (habitats.world.tickCount() || device.world.tickCount()) return false;
    return both(SDLK_TAB) && both(SDLK_f) && habitats.world.food().activeCount() == 4 &&
           device.world.food().activeCount() == 4;
}

int exportStateVectors(const char* filename) {
    Session desktop;
    EspPreviewState device;
    const auto fitted = layout(1180,790,false);
    std::ofstream csv(filename);
    csv << "case,profile,tick,seconds,phase,stage,ambient,r,g,b,drift_x,drift_y,flow_x,flow_y,"
           "food,quality,paused,plants,caustics,bubbles,silt\n" << std::setprecision(12);
    auto record = [&](const char* name) {
        auto snapshot = [&](const char* profile, const cyberfish::SimulationWorld& world, bool paused) {
            const auto light = world.environment().sample();
            const auto flow = world.flow().sample({120,120});
            const auto& fx = world.effects();
            csv << name << ',' << profile << ',' << world.tickCount() << ','
                << world.tickCount()*world.config().fixedTimeStep << ',' << light.phase << ','
                << int(light.stage) << ',' << light.ambient << ',' << light.red << ',' << light.green
                << ',' << light.blue << ',' << light.drift.x << ',' << light.drift.y << ','
                << flow.x << ',' << flow.y << ',' << world.food().activeCount() << ','
                << int(world.quality()) << ',' << paused << ',' << fx.plantMotion << ',' << fx.caustics
                << ',' << fx.bubbles << ',' << fx.silt << '\n';
        };
        snapshot("windows",desktop.world,desktop.paused);
        snapshot("esp-preview",device.world,device.paused);
    };
    auto key = [&](SDL_Keycode value, bool repeat = false) {
        SDL_Event event{};
        event.type = SDL_KEYDOWN;
        event.key.keysym.sym = value;
        event.key.repeat = repeat;
        desktop.handle(event,fitted);
        device.key(event.key);
    };
    auto advance = [&](int ticks) {
        for (int i = 0; i < ticks; ++i) {
            desktop.advance(1.0/60.0);
            device.advance(1.0/60.0);
        }
    };
    record("initial");
    key(SDLK_1); key(SDLK_0);
    int previous = 0;
    for (int tick : {0,1800,3599,3601,5400,7199,7201,9000,10799,10801,12600,14399,14401}) {
        advance(tick - previous);
        record("cycle");
        previous = tick;
    }
    key(SDLK_r); record("reset");
    advance(6); record("replay-a");
    key(SDLK_r); advance(6); record("replay-b");
    key(SDLK_SPACE); key(SDLK_SPACE,true); advance(30); record("paused");
    key(SDLK_1); record("lock-dawn");
    key(SDLK_2); record("lock-day");
    key(SDLK_3); record("lock-dusk");
    key(SDLK_4); advance(30); record("lock-night");
    key(SDLK_f); key(SDLK_f); record("feed-twice");
    key(SDLK_d); record("disturb");
    key(SDLK_SPACE); key(SDLK_0); advance(3); record("resume");
    key(SDLK_q); key(SDLK_q); record("quality");
    for (auto k : {SDLK_5,SDLK_6,SDLK_7,SDLK_8}) key(k);
    record("effects-off");
    for (auto k : {SDLK_5,SDLK_6,SDLK_7,SDLK_8}) key(k);
    record("effects-on");
    csv.close();
    return csv ? 0 : 1;
}
}

int runApp(int argc,char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "--state-vectors") return argc == 3 ? exportStateVectors(argv[2]) : 2;
    const bool traceEvents = mode == "--trace-events";
    const bool trace = mode == "--trace" || traceEvents;
    const bool buffered = trace || mode == "--frame-times";
    const auto entry = buffered ? Clock::now() : Clock::time_point{};
    if (mode == "--smoke") return smokeTest() ? 0 : 1;
    const bool capture = mode == "--capture" || mode == "--esp-preview";
    const bool espPreview = mode == "--esp-preview";
    const bool espLive = mode == "--esp-live";
    const bool benchmark = mode == "--benchmark" || mode == "--benchmark-freshwater" ||
                           mode == "--benchmark-marine" || buffered;
    if ((capture && (argc < 3 || argc > 8)) || (benchmark && argc != 5 && argc != 9)) return 2;
    auto habitat = (espLive || mode.empty() || mode == "--benchmark-freshwater") ? Habitat::Freshwater :
        mode == "--benchmark-marine" ? Habitat::Marine : Habitat::Classic;
    unsigned captureTicks = 54;
    double capturePhase = -1.0;
    if (capture && argc >= 4) {
        try {
            const auto ticks = std::stoul(argv[3]);
            if (ticks > 36000) return 2;
            captureTicks = static_cast<unsigned>(ticks);
            if (argc >= 5) {
                std::size_t end = 0;
                capturePhase = std::stod(argv[4], &end);
                if (argv[4][end] != '\0' || !std::isfinite(capturePhase) ||
                    capturePhase < 0.0 || capturePhase >= 1.0) return 2;
            }
        } catch (const std::exception&) { return 2; }
    }
    double warmup = 0.0, duration = 0.0;
    FluidPreview fluidProfile;
    auto quality = cyberfish::EffectQuality::High;
    bool feedCapture = false;
    if (capture && argc >= 6) {
        const std::string tier = argv[5];
        if (tier == "low") quality = cyberfish::EffectQuality::Low;
        else if (tier == "medium") quality = cyberfish::EffectQuality::Medium;
        else if (tier != "high") return 2;
        if (espPreview && tier != "low") return 2;
        for (int i = 6; i < argc; ++i) {
            const std::string option = argv[i];
            if (option == "feed" && !feedCapture) feedCapture = true;
            else if (option == "freshwater" && habitat == Habitat::Classic) habitat = Habitat::Freshwater;
            else if (option == "marine" && habitat == Habitat::Classic) habitat = Habitat::Marine;
            else return 2;
        }
    }
    if (benchmark) {
        try {
            warmup = std::stod(argv[3]);
            duration = std::stod(argv[4]);
            if (argc == 9) {
                const std::string tier = argv[5];
                if (tier == "low") quality = cyberfish::EffectQuality::Low;
                else if (tier == "medium") quality = cyberfish::EffectQuality::Medium;
                else if (tier != "high") return 2;
                auto count = [](const char* input) {
                    std::size_t end = 0;
                    const auto value = std::stoul(input, &end);
                    if (input[end] != '\0') throw std::invalid_argument("benchmark integer");
                    return value;
                };
                fluidProfile = {count(argv[6]), count(argv[7]), count(argv[8])};
                if (fluidProfile.columns < 16 || fluidProfile.columns > 64 ||
                    fluidProfile.rows < 16 || fluidProfile.rows > 64 || fluidProfile.particles > 400) return 2;
            }
        } catch (const std::exception&) { return 2; }
        if (!std::isfinite(warmup) || !std::isfinite(duration) || warmup < 0 || duration <= 0) return 2;
        if (buffered && warmup + duration > 120.0) return 2;
    }
    const HRESULT com = CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER) != 0) {
        if (mode.empty() || espLive)
            MessageBoxA(nullptr,SDL_GetError(),"CyberFish",MB_OK|MB_ICONERROR);
        if (SUCCEEDED(com)) CoUninitialize();
        return 1;
    }
    int status = 0;
    {
        const int startupWidth = espPreview ? 240 : espLive ? 480 : 1180;
        const int startupHeight = espPreview ? 240 : espLive ? 480 : 790;
        const std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
            SDL_CreateWindow(espLive ? "CyberFish | ESP32-S3 RGB565" : "CyberFish",
                             SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
                             startupWidth,startupHeight,capture ? SDL_WINDOW_HIDDEN :
                             SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI),SDL_DestroyWindow);
        std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(nullptr,SDL_DestroyRenderer);
        if (window) {
            if (espLive) SDL_SetWindowMinimumSize(window.get(),240,240);
            else if (!capture) SDL_SetWindowMinimumSize(window.get(),850,570);
            renderer.reset(SDL_CreateRenderer(window.get(),-1,capture ? SDL_RENDERER_SOFTWARE :
                                               SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC));
            if (!renderer) renderer.reset(SDL_CreateRenderer(window.get(),-1,SDL_RENDERER_SOFTWARE));
        }
        if (!renderer) {
            if (mode.empty() || espLive)
                MessageBoxA(nullptr,SDL_GetError(),"CyberFish",MB_OK|MB_ICONERROR);
            status = 1;
        } else if (espPreview || espLive) {
            status = runEspPreview(renderer.get(),espPreview ? argv[2] : nullptr,captureTicks,capturePhase,feedCapture,habitat);
        } else {
            SDL_SetRenderDrawBlendMode(renderer.get(),SDL_BLENDMODE_BLEND);
            const std::unique_ptr<char, decltype(&SDL_free)> base(SDL_GetBasePath(),SDL_free);
            const auto assets = std::filesystem::path(base ? base.get() : "") / "assets";
            AquariumView aquarium(renderer.get(),assets,habitat != Habitat::Classic);
            Labels labels(renderer.get());
            Session session(fluidProfile,habitat);
            if (benchmark) {
                session.world.setQuality(quality);
                session.showPic = argc == 9 && fluidProfile.particles > 0;
            }
            if (capturePhase >= 0.0) session.world.environment().lockPhase(capturePhase);
            if (capture) session.world.setQuality(quality);
            if (!aquarium.ready()) {
                if (mode.empty()) {
                    wchar_t message[512]{};
                    std::swprintf(message,std::size(message),cyberfish::eco::ui_zh::missingAssets,assets.c_str());
                    MessageBoxW(nullptr,message,cyberfish::eco::ui_zh::appTitle,MB_OK|MB_ICONERROR);
                }
                status = 1;
            } else {
                if (capture) for (unsigned i=0;i<captureTicks;++i) session.advance(1.0/60.0);
                if (feedCapture) (void)session.world.tryFeed({120,12});
                std::ofstream log;
                if (!capture && !benchmark) {
                    std::error_code error;
                    const auto bytes = std::filesystem::file_size("desktop_performance.csv",error);
                    log.open("desktop_performance.csv",std::ios::app);
                    if (error || bytes == 0) log << "timestamp,frames_per_second,frame_ms,fish,food,ambient_particles,working_set_bytes,pic_flip_particles\n";
                }
                auto last = Clock::now(), start = last;
                double fps = 0.0, fpsSeconds = 0.0, logSeconds = 0.0;
                unsigned fpsFrames = 0;
                std::size_t frame = 0, memory = workingSet(), peakMemory = 0;
                std::array<float, 60> history{};
                std::vector<double> timings;
                struct FrameSample {
                    double age{}, total{}, simulation{}, render{}, present{}, delay{};
                    double window{}, events{};
                    unsigned eventCount{}, windowEventMask{};
                    std::size_t ambient{}, labels{}, memory{};
                    bool input{};
                };
                std::vector<FrameSample> samples;
                if (buffered) samples.reserve(static_cast<std::size_t>((warmup + duration + 1) * 2000));
                const auto milliseconds = [](auto delta) {
                    return std::chrono::duration<double,std::milli>(delta).count();
                };
                std::ofstream benchmarkLog;
                if (benchmark && !buffered) {
                    benchmarkLog.open(argv[2]);
                    if (!benchmarkLog) status = 1;
                    else benchmarkLog << "frame,elapsed_s,frame_ms,working_set_bytes\n";
                }
                while (status == 0) {
                    const auto now = Clock::now();
                    const double dt = std::chrono::duration<double>(now-last).count();
                    const double age = std::chrono::duration<double>(now-start).count();
                    if (buffered && !samples.empty()) samples.back().total = dt * 1000.0;
                    last = now;
                    if (benchmark && age >= warmup + duration) break;
                    int width{},height{};
                    SDL_GetWindowSize(window.get(),&width,&height);
                    SDL_RenderSetLogicalSize(renderer.get(),width,height);
                    const auto beforePoll = traceEvents ? Clock::now() : Clock::time_point{};
                    SDL_Event event{};
                    bool running = true;
                    bool input = false;
                    unsigned eventCount = 0, windowEventMask = 0;
                    while (SDL_PollEvent(&event)) {
                        if (traceEvents) {
                            ++eventCount;
                            if (event.type == SDL_WINDOWEVENT && event.window.event < 32)
                                windowEventMask |= 1U << event.window.event;
                        }
                        if (buffered && (event.type == SDL_KEYDOWN || event.type == SDL_MOUSEBUTTONDOWN ||
                            (event.type == SDL_MOUSEMOTION && (event.motion.state & SDL_BUTTON_RMASK)))) input = true;
                        if (!session.handle(event,layout(width,height,session.theatre))) running = false;
                    }
                    if (!running) break;
                    const auto beforeUpdate = trace ? Clock::now() : Clock::time_point{};
                    if (!capture) session.advance(dt);
                    const auto afterUpdate = trace ? Clock::now() : Clock::time_point{};
                    const auto oldUploads = trace ? labels.uploads() : 0;
                    history[frame++ % history.size()] = static_cast<float>(dt * 1000.0);
                    fpsSeconds += dt;
                    logSeconds += dt;
                    if (++fpsFrames && fpsSeconds >= 0.5) {
                        fps = fpsFrames / fpsSeconds;
                        fpsFrames = 0;
                        fpsSeconds = 0;
                    }
                    const auto fitted = layout(width,height,session.theatre);
                    SDL_SetRenderDrawColor(renderer.get(),12,22,20,255);
                    SDL_RenderClear(renderer.get());
                    aquarium.draw(fitted.tank,session.world,session.time);
                    debugLayers(renderer.get(),fitted.tank,session);
                    drawInterface(renderer.get(),labels,fitted,session,width,height,fps,memory,history,frame);
                    if (capture) {
                        status = saveCapture(renderer.get(),argv[2]) ? 0 : 1;
                        break;
                    }
                    if (logSeconds >= 1.0) {
                        logSeconds = 0;
                        memory = workingSet();
                        if (log) {
                            SYSTEMTIME stamp{};
                            GetLocalTime(&stamp);
                            log << stamp.wYear << '-' << std::setfill('0') << std::setw(2) << stamp.wMonth
                                << '-' << std::setw(2) << stamp.wDay << 'T' << std::setw(2) << stamp.wHour
                                << ':' << std::setw(2) << stamp.wMinute << ':' << std::setw(2) << stamp.wSecond
                                << ',' << fps << ',' << dt*1000 << ',' << session.world.fish().fish().size()
                                << ',' << session.world.food().activeCount() << ',' << session.world.particles().activeCount()
                                << ',' << memory << ',' << (session.showPic ? session.fluid.particles().size() : 0) << '\n';
                            log.flush();
                        }
                    }
                    if (benchmark && !buffered && age >= warmup) {
                        timings.push_back(dt*1000.0);
                        peakMemory = std::max(peakMemory,memory);
                        benchmarkLog << timings.size() << ',' << age << ',' << timings.back() << ',' << memory << '\n';
                    }
                    const auto beforePresent = trace ? Clock::now() : Clock::time_point{};
                    SDL_RenderPresent(renderer.get());
                    const auto afterPresent = trace ? Clock::now() : Clock::time_point{};
                    SDL_Delay(1);
                    if (buffered) {
                        if (samples.size() == samples.capacity()) { status = 1; break; }
                        FrameSample sample{};
                        sample.age = age;
                        sample.input = input;
                        sample.memory = memory;
                        if (trace) {
                            if (traceEvents) {
                                sample.window = milliseconds(beforePoll - now);
                                sample.events = milliseconds(beforeUpdate - beforePoll);
                                sample.eventCount = eventCount;
                                sample.windowEventMask = windowEventMask;
                            }
                            sample.delay = milliseconds(Clock::now() - afterPresent);
                            sample.simulation = milliseconds(afterUpdate - beforeUpdate);
                            sample.render = milliseconds(beforePresent - afterUpdate);
                            sample.present = milliseconds(afterPresent - beforePresent);
                            sample.ambient = session.world.particles().activeCount();
                            sample.labels = labels.uploads() - oldUploads;
                        }
                        samples.push_back(sample);
                    }
                }
                if (buffered && status == 0) {
                    std::ofstream csv(argv[2]);
                    const auto startup = milliseconds(start - entry);
                    csv << "frame,start_s,period,frame_ms,simulation_ms,render_ms,present_ms,delay_ms,"
                           "label_uploads,ambient,working_set_bytes,input,entry_to_loop_ms";
                    if (traceEvents) csv << ",window_ms,event_ms,remaining_ms,event_count,window_event_mask";
                    csv << '\n';
                    std::size_t index = 0;
                    for (const auto& s : samples) {
                        if (s.total <= 0) continue;
                        const char* period = s.age >= warmup ? "steady" :
                            s.age + s.total / 1000.0 > warmup ? "boundary" : "startup";
                        csv << std::fixed << std::setprecision(6) << ++index << ',' << s.age << ','
                            << period << ',' << s.total << ',' << s.simulation << ',' << s.render << ','
                            << s.present << ',' << s.delay << ',' << s.labels << ',' << s.ambient << ','
                            << s.memory << ',' << s.input << ',' << startup;
                        if (traceEvents) {
                            const double timed = s.window + s.events + s.simulation + s.render + s.present + s.delay;
                            csv << ',' << s.window << ',' << s.events << ',' << s.total - timed
                                << ',' << s.eventCount << ',' << s.windowEventMask;
                        }
                        csv << '\n';
                    }
                    csv.close();
                    if (!csv || samples.empty()) status = 1;
                } else if (benchmark && !buffered) {
                    if (timings.empty()) status = 1;
                    else {
                        std::sort(timings.begin(),timings.end());
                        const double mean = std::accumulate(timings.begin(),timings.end(),0.0) / timings.size();
                        std::cout << "frames=" << timings.size() << " fps=" << 1000.0/mean
                                  << " p95_ms=" << timings[static_cast<std::size_t>(std::ceil(timings.size()*0.95))-1]
                                  << " peak_working_set_bytes=" << peakMemory << '\n';
                    }
                }
            }
        }
    }
    SDL_Quit();
    if (SUCCEEDED(com)) CoUninitialize();
    return status;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return runApp(__argc,__argv);
}
