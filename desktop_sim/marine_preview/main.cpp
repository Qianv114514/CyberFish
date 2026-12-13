#define NOMINMAX
#include "view.hpp"
#include <objbase.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
namespace fs = std::filesystem;
using namespace m2;

struct Visit { unsigned zone, steps; };
struct Options {
    fs::path root, capture;
    unsigned start{};
    std::vector<Visit> tour;
};
std::vector<Visit> parseTour(std::string_view csv) {
    std::vector<Visit> visits;
    for (;;) {
        const auto comma = csv.find(',');
        const auto leg = csv.substr(0,comma);
        const auto colon = leg.find(':');
        if (colon==leg.npos) throw std::invalid_argument("Expected habitat:ticks");
        const auto number = leg.substr(colon+1);
        unsigned steps{};
        const auto parsed = std::from_chars(number.data(),number.data()+number.size(),steps);
        if (parsed.ec!=std::errc{} || parsed.ptr!=number.data()+number.size() || steps>10000)
            throw std::invalid_argument("Expected 0-10000 steps per visit");
        visits.push_back({zoneIndex(leg.substr(0,colon)),steps});
        if (comma==csv.npos) return visits;
        csv.remove_prefix(comma+1);
    }
}

Options options(int argc, char** argv) {
    Options o;
    for (int i=1; i<argc; i+=2) {
        if (i+1==argc) throw std::invalid_argument("Missing option value");
        const std::string_view k=argv[i];
        const char* v=argv[i+1];
        if (k=="--preview-root") o.root=v;
        else if (k=="--habitat") o.start=zoneIndex(v);
        else if (k=="--tour") o.tour=parseTour(v);
        else if (k=="--capture") o.capture=v;
        else throw std::invalid_argument("Unknown preview option");
    }
    if (o.root.empty()) throw std::invalid_argument("Specify --preview-root PATH");
    if (!o.capture.empty() && (o.tour.empty() || fs::exists(o.capture)))
        throw std::invalid_argument("Capture needs an unused BMP path and an explicit tour");
    return o;
}

void saveFrame(SDL_Renderer* r,const fs::path& path) {
    std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> frame(
        SDL_CreateRGBSurfaceWithFormat(0,width,height,24,SDL_PIXELFORMAT_RGB24),SDL_FreeSurface);
    if (!frame || SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_RGB24,frame->pixels,frame->pitch) ||
        SDL_SaveBMP(frame.get(),path.string().c_str())!=0) throw std::runtime_error(SDL_GetError());
}

void display(Navigator& nav,const Options& o) {
    const bool hidden=!o.capture.empty();
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("CyberFish | M2 Marine Preview",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
                         width,height,hidden ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE),SDL_DestroyWindow);
    if (!window) throw std::runtime_error(SDL_GetError());
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window.get(),-1,hidden ? SDL_RENDERER_SOFTWARE : SDL_RENDERER_ACCELERATED),SDL_DestroyRenderer);
    if (!renderer) renderer.reset(SDL_CreateRenderer(window.get(),-1,SDL_RENDERER_SOFTWARE));
    if (!renderer) throw std::runtime_error(SDL_GetError());
    SDL_RenderSetLogicalSize(renderer.get(),width,height);
    SDL_SetRenderDrawBlendMode(renderer.get(),SDL_BLENDMODE_BLEND);
    std::unique_ptr<char,decltype(&SDL_free)> base(SDL_GetBasePath(),SDL_free);
    if (!base) throw std::runtime_error(SDL_GetError());
    View view(renderer.get(),fs::path(base.get())/"assets");
    if (hidden) {
        view.draw(nav.current(),false);
        saveFrame(renderer.get(),o.capture);
        return;
    }
    using Clock=std::chrono::steady_clock;
    auto last=Clock::now();
    double remainder=0;
    bool bounds=false;
    while (true) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type==SDL_QUIT) return;
            unsigned target=nav.current().index;
            if (ev.type==SDL_KEYDOWN && !ev.key.repeat) {
                const auto k=ev.key.keysym.sym;
                if (k==SDLK_ESCAPE) return;
                if (k>=SDLK_1 && k<=SDLK_4) target=unsigned(k-SDLK_1);
                if (k==SDLK_b) bounds=!bounds;
            }
            if (ev.type==SDL_MOUSEBUTTONDOWN && ev.button.button==SDL_BUTTON_LEFT &&
                ev.button.y>=tankHeight && ev.button.y<tankHeight+52 && ev.button.x>=0 && ev.button.x<width)
                target=unsigned(ev.button.x/(width/4));
            if (target!=nav.current().index) {
                nav.select(target);
                last=Clock::now();
                remainder=0;
            }
        }
        const auto now=Clock::now();
        remainder+=std::min(.25,std::chrono::duration<double>(now-last).count());
        last=now;
        const auto steps=unsigned(remainder/eco::SimulationClock::step);
        remainder-=steps*eco::SimulationClock::step;
        nav.current().advance(steps);
        view.draw(nav.current(),bounds);
        SDL_RenderPresent(renderer.get());
        SDL_Delay(12);
    }
}
}

int main(int argc,char** argv) {
    try {
        const auto o=options(argc,argv);
        Navigator nav(o.root);
        for (const auto& visit:o.tour) {
            nav.select(visit.zone);
            nav.current().trace("enter");
            nav.current().advance(visit.steps);
            nav.current().trace("leave");
        }
        if (o.tour.empty()) nav.select(o.start);
        if (o.tour.empty() || !o.capture.empty()) {
            if (FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) throw std::runtime_error("COM initialization failed");
            SDL_SetMainReady();
            if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)!=0) throw std::runtime_error(SDL_GetError());
            try { display(nav,o); }
            catch (...) { SDL_Quit(); CoUninitialize(); throw; }
            SDL_Quit();
            CoUninitialize();
        }
        nav.current().save();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "M2 preview: " << error.what() << '\n';
        return 1;
    }
}
