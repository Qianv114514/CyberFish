#include <SDL.h>
#include "aquarium_view.hpp"
#include "control_panel.hpp"
#include "visual_system.hpp"
#include "ui_preference_store.hpp"
#include "cyberfish/ecosystem_presentation.hpp"
#include "local_store.hpp"
#include <objbase.h>
#include <psapi.h>

#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace eco=cyberfish::eco;
using cyberfish::Vec2;
using K=eco::CommandKind;
using Clock=std::chrono::steady_clock;

struct Options {
    std::filesystem::path saveDir;
    std::string capture,benchmark;
    unsigned frames{180};
    eco::PanelPage panel{eco::PanelPage::Closed};
    eco::DesktopMode mode{eco::DesktopMode::Aquarium};
    eco::VisualPreset visual{eco::VisualPreset::Natural};
    eco::VisualQuality quality{eco::VisualQuality::Balanced};
    bool panelSet{}, modeSet{}, visualSet{}, qualitySet{}, marine{}, scripted{}, probe{}, uiTest{};
};
bool parse(int argc,char** argv,Options& options) {
    for (int i=1;i<argc;++i) {
        const std::string_view arg=argv[i];
        if (arg=="--marine") options.marine=true;
        else if (arg=="--scripted") options.scripted=true;
        else if (arg=="--probe") options.probe=true;
        else if (arg=="--ui-test") options.uiTest=true;
        else {
            if (++i>=argc) return false;
            const char* value=argv[i];
            if (arg=="--save-dir") options.saveDir=std::filesystem::path(value);
            else if (arg=="--capture") options.capture=value;
            else if (arg=="--benchmark") options.benchmark=value;
            else if(arg=="--mode") {
                const std::string_view selected=value;
                if(selected=="aquarium") options.mode=eco::DesktopMode::Aquarium;
                else if(selected=="workbench") options.mode=eco::DesktopMode::Workbench;
                else return false;
                options.modeSet=true;
            }
            else if(arg=="--visual") {
                const std::string_view selected=value;
                if(selected=="natural") options.visual=eco::VisualPreset::Natural;
                else if(selected=="cinematic") options.visual=eco::VisualPreset::Cinematic;
                else if(selected=="artistic") options.visual=eco::VisualPreset::Artistic;
                else if(selected=="scientific") options.visual=eco::VisualPreset::Scientific;
                else return false;
                options.visualSet=true;
            }
            else if(arg=="--quality") {
                const std::string_view selected=value;
                if(selected=="balanced") options.quality=eco::VisualQuality::Balanced;
                else if(selected=="high") options.quality=eco::VisualQuality::High;
                else if(selected=="performance") options.quality=eco::VisualQuality::Performance;
                else return false;
                options.qualitySet=true;
            }
            else if (arg=="--panel") {
                const std::string_view mode=value;
                if (mode=="controls") options.panel=eco::PanelPage::Controls;
                else if (mode=="events") options.panel=eco::PanelPage::Events;
                else if (mode=="trends") options.panel=eco::PanelPage::Trends;
                else if (mode!="closed") return false;
                options.panelSet=true;
            }
            else if (arg=="--frames") {
                try {
                    std::size_t parsed{};
                    const auto count=std::stoul(value,&parsed);
                    if (value[parsed]!='\0' || count>10000) return false;
                    options.frames=static_cast<unsigned>(count);
                } catch (...) { return false; }
            } else return false;
        }
    }
    return (!options.probe || !options.saveDir.empty()) &&
        (options.capture.empty() || options.benchmark.empty());
}

class Session {
public:
    explicit Session(eco::HabitatType habitat,const std::filesystem::path& directory)
        : world(habitat),view(habitat,eco::Profile::Desktop) {
        eco::SavedWorld saved;
        if (!directory.empty()) {
            store=std::make_unique<eco::LocalStore>(
                directory/(habitat==eco::HabitatType::Marine ? "marine.cfs":"freshwater.cfs"),habitat);
            load=store->load(saved);
            if (load.status==eco::SaveError::None && world.restore(saved.state)!=eco::StateError::None)
                load.status=eco::SaveError::InvalidState;
            status=eco::describe(load.status);
            if (load.recovered) status=std::string("Recovered backup - ")+eco::describe(load.primaryIssue);
            dirty=load.status==eco::SaveError::Missing;
        }
        previous=world.snapshot().state();
        history.start(previous);
        if (store && load.status==eco::SaveError::None) {
            sidecar=store->loadObservations(saved,history,savedPage);
            loadedHistory=history.events();
            if (sidecar!=eco::SaveError::None && sidecar!=eco::SaveError::Missing)
                status+="; event history unavailable";
            history.mark(eco::EventKind::Restored,eco::EventSource::Storage,previous.tick,load.recovered);
        }
        view.update(world.snapshot(),0);
    }
    void apply(eco::InteractionCommand command) {
        const auto result=eco::dispatch(world,command);
        history.command(command,result,world.snapshot().state().tick);
        dirty=true;
        feedback=eco::ui_zh::controlError(result.error);
        if (!result) return;
        if (command.kind==K::Feed) {
            wchar_t localized[96]{};
            std::swprintf(localized,std::size(localized),eco::ui_zh::feedFeedbackFormat,result.before,result.after,
                          result.limited?eco::ui_zh::limited:L"");
            feedback=localized;
        } else if (command.kind==K::WaterChange) {
            wchar_t localized[96]{};
            std::swprintf(localized,std::size(localized),eco::ui_zh::waterFeedbackFormat,result.before,result.after,
                          result.limited?eco::ui_zh::limited:L"");
            feedback=localized;
        }
        commandSave=Clock::now()+std::chrono::seconds(1);
        view.update(world.snapshot(),0);
    }
    void act(eco::Input input,Vec2 point={.5F,.12F}) {
        apply(eco::controlInput(input,world.snapshot().state(),point));
    }
    void resetEnvironment() {
        if (world.snapshot().state().lastCommand.sequence>std::numeric_limits<std::uint64_t>::max()-2) {
            feedback=eco::ui_zh::controlError(eco::ControlError::Sequence);
            return;
        }
        act(eco::Input::LightDefault);
        act(eco::Input::FlowDefault);
        feedback=eco::ui_zh::resetEnvironment;
    }
    void selectPage(eco::PanelPage page) {
        const auto mode=static_cast<std::uint8_t>(page);
        if (savedPage==mode) return;
        savedPage=mode;
        dirty=true;
    }
    void selected() {
        history.mark(eco::EventKind::Switched,eco::EventSource::User,world.snapshot().state().tick);
        dirty=true;
    }
    unsigned update(double elapsed,bool interpolate=true) {
        const auto before=world.snapshot().state();
        eco::ResourceLedger ledger;
        const auto ticks=world.advance(elapsed,&ledger);
        dirty|=ticks!=0;
        if (ticks) previous=before;
        const auto current=world.snapshot();
        if (ticks) history.observe(current.state(),&ledger);
        view.update(current,ticks,interpolate ? world.renderFraction():1.F,&previous);
        return ticks;
    }
    void autosave(Clock::time_point now) {
        if (!store || !dirty || now<lastAttempt+std::chrono::seconds(5)) return;
        const bool due=commandSave!=Clock::time_point{} && now>=commandSave;
        if (due || now>=lastAttempt+std::chrono::seconds(30)) (void)save();
    }
    eco::SaveError save(eco::EventSource source=eco::EventSource::Storage) {
        if (!store || (!dirty && source!=eco::EventSource::User)) return eco::SaveError::None;
        lastAttempt=Clock::now();
        commandSave={};
        auto state=world.snapshot().state();
        const auto now=std::time(nullptr);
        state.lastSavedAt=now>0 ? static_cast<std::uint64_t>(now):0;
        std::uint64_t generation{};
        const auto result=store->save(state,&generation);
        if (result==eco::SaveError::None) history.flush(state.tick);
        history.mark(result==eco::SaveError::None?eco::EventKind::Saved:eco::EventKind::SaveFailed,
                     source,state.tick,static_cast<std::uint8_t>(result));
        status=result==eco::SaveError::None ? "Saved":eco::describe(result);
        if (result==eco::SaveError::None) {
            const auto notes=store->saveObservations({state,generation},history,savedPage);
            dirty=notes!=eco::SaveError::None;
            if (dirty) status=std::string("World saved; event history: ")+eco::describe(notes);
        }
        return result;
    }
    void scripted() {
        const auto food=world.snapshot().state().settings.food;
        apply({K::Feed,food,{.48F,.29F},.62F});
        apply({K::Flow,food,{.38F,-.07F}});
        apply({K::Light,food,{},.87F,.25F});
    }
    eco::Ecosystem world;
    eco::Presentation view;
    eco::LoadOutcome load;
    eco::Monitor history;
    eco::SaveError sidecar{eco::SaveError::Missing};
    std::size_t loadedHistory{};
    std::uint8_t savedPage{};
    std::string status{"Temporary preview"};
    std::wstring feedback{eco::ui_zh::clickFeed};
private:
    std::unique_ptr<eco::LocalStore> store;
    eco::EcosystemState previous{};
    bool dirty{};
    Clock::time_point lastAttempt{Clock::now()},commandSave{};
};

int probe(const Options& options,eco::HabitatType habitat) {
    Session s(habitat,options.saveDir);
    const auto initial=s.world.snapshot().state();
    if (s.load.status!=eco::SaveError::None && s.load.status!=eco::SaveError::Missing) {
        std::cerr<<"load_error="<<eco::describe(s.load.status)<<'\n';
        return 1;
    }
    if (options.scripted) s.scripted();
    if (options.panelSet) s.selectPage(options.panel);
    for (unsigned i=0;i<options.frames;++i) s.update(eco::SimulationClock::step);
    const auto end=s.world.snapshot().state();
    if (s.save()!=eco::SaveError::None) {
        std::cerr<<"save_error="<<s.status<<'\n';
        return 1;
    }
    std::cout<<"initial_tick="<<initial.tick<<" end_tick="<<end.tick<<" initial_rng="<<initial.rng
             <<" end_rng="<<end.rng<<" recovered="<<s.load.recovered
             <<" command_sequence="<<end.lastCommand.sequence<<" history_loaded="<<s.loadedHistory
             <<" sidecar="<<static_cast<unsigned>(s.sidecar)<<" panel="<<static_cast<unsigned>(s.savedPage)
             <<" save="<<s.status<<'\n';
    return 0;
}

void key(Session& s,SDL_Keycode key) {
    using I=eco::Input;
    switch (key) {
        case SDLK_f: s.act(I::Feed); break;
        case SDLK_z: s.act(I::ToggleFood); break;
        case SDLK_MINUS: s.act(I::DoseDown); break;
        case SDLK_EQUALS: s.act(I::DoseUp); break;
        case SDLK_LEFTBRACKET: s.act(I::LightDown); break;
        case SDLK_RIGHTBRACKET: s.act(I::LightUp); break;
        case SDLK_0: s.act(I::LightAuto); break;
        case SDLK_1: s.act(I::LightDawn); break;
        case SDLK_2: s.act(I::LightDay); break;
        case SDLK_3: s.act(I::LightDusk); break;
        case SDLK_4: s.act(I::LightNight); break;
        case SDLK_LEFT: s.act(I::FlowLeft); break;
        case SDLK_RIGHT: s.act(I::FlowRight); break;
        case SDLK_UP: s.act(I::FlowUp); break;
        case SDLK_DOWN: s.act(I::FlowDown); break;
        case SDLK_t: s.act(I::FlowStop); break;
        case SDLK_w: s.act(I::WaterChange); break;
        case SDLK_SPACE: s.act(I::PauseToggle); break;
        case SDLK_COMMA: s.act(I::SpeedDown); break;
        case SDLK_PERIOD: s.act(I::SpeedUp); break;
        case SDLK_s: (void)s.save(eco::EventSource::User); break;
    }
}
std::string utf8(const std::wstring& value) {
    if(value.empty()) return {};
    const int bytes=WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),nullptr,0,nullptr,nullptr);
    if(bytes<=0) return eco::ui_zh::appTitleUtf8;
    std::string result(static_cast<std::size_t>(bytes),'\0');
    WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),result.data(),bytes,nullptr,nullptr);
    return result;
}
void title(SDL_Window* window,const Session& session,bool workbench) {
    const auto s=session.world.snapshot().state();
    wchar_t message[256]{};
    const auto habitat=s.habitat==eco::HabitatType::Marine?eco::ui_zh::marine:eco::ui_zh::freshwater;
    if(workbench) {
        std::swprintf(message,std::size(message),eco::ui_zh::titleWorkbenchFormat,
            eco::ui_zh::appTitle,habitat,static_cast<unsigned long long>(s.tick),eco::ui_zh::oxygen,
            s.environment.oxygen,s.environment.flow.length(),eco::ui_zh::clarity,s.environment.clarity);
    } else {
        std::swprintf(message,std::size(message),eco::ui_zh::titleAquariumFormat,
            eco::ui_zh::appTitle,habitat,s.tick/double(eco::ticksPerSecond),
            s.settings.paused?eco::ui_zh::paused:eco::ui_zh::running,s.settings.speed,s.settings.amount*100);
    }
    SDL_SetWindowTitle(window,utf8(message).c_str());
}
bool capture(SDL_Renderer* renderer,const std::string& file) {
    int w{},h{};
    if (SDL_GetRendererOutputSize(renderer,&w,&h)) return false;
    std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> pixels(
        SDL_CreateRGBSurfaceWithFormat(0,w,h,24,SDL_PIXELFORMAT_RGB24),SDL_FreeSurface);
    return pixels && SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_RGB24,pixels->pixels,pixels->pitch)==0 &&
        SDL_SaveBMP(pixels.get(),file.c_str())==0;
}
std::size_t workingSet() {
    PROCESS_MEMORY_COUNTERS memory{};
    return GetProcessMemoryInfo(GetCurrentProcess(),&memory,sizeof(memory)) ? memory.WorkingSetSize:0;
}
int failUiTest(int line) { std::cerr<<"UI test failed at source line "<<line<<'\n'; return 5; }

int present(const Options& options,const std::filesystem::path& base) {
    const bool measured=!options.benchmark.empty(), screenshot=!options.capture.empty();
    const bool offline=measured || screenshot || options.uiTest;
    const auto saveDir=offline ? std::filesystem::path{} :
        options.saveDir.empty() ? base/"ecosystem-saves":options.saveDir;
    eco::UiPreferences uiPreferences{};
    std::unique_ptr<eco::UiPreferenceStore> uiPreferenceStore;
    if(!saveDir.empty()) {
        uiPreferenceStore=std::make_unique<eco::UiPreferenceStore>(saveDir/"desktop-ui-v1.cfui");
        const auto result=uiPreferenceStore->load(uiPreferences);
        if(result!=eco::UiPreferenceResult::Loaded) uiPreferences={};
    }
    Session fresh(eco::HabitatType::Freshwater,saveDir), marine(eco::HabitatType::Marine,saveDir);
    Session* active=options.marine ? &marine:&fresh;
    eco::VisualSystem visuals;
    visuals.setPreset(options.visualSet?options.visual:static_cast<eco::VisualPreset>(uiPreferences.visual));
    visuals.setQuality(options.qualitySet?options.quality:static_cast<eco::VisualQuality>(uiPreferences.quality));
    bool hudVisible=uiPreferences.hud;
    if (options.scripted) active->scripted();

    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow(eco::ui_zh::appTitleUtf8,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,1180,790,
                         offline?SDL_WINDOW_HIDDEN:SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI),SDL_DestroyWindow);
    if (!window) return 2;
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window.get(),-1,offline?SDL_RENDERER_SOFTWARE:
                           SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC),SDL_DestroyRenderer);
    if (!renderer) renderer.reset(SDL_CreateRenderer(window.get(),-1,SDL_RENDERER_SOFTWARE));
    if (!renderer) return 2;
    SDL_SetRenderDrawBlendMode(renderer.get(),SDL_BLENDMODE_BLEND);
    AquariumView aquarium(renderer.get(),base/"assets",true);
    eco::ControlPanel panel(renderer.get());
    if (!aquarium.ready()) {
        std::cerr<<"Aquarium art could not be decoded at "<<(base/"assets")<<'\n';
        return 3;
    }
    if (!offline) std::cout<<utf8(eco::ui_zh::consoleHelp)<<'\n';
    std::ofstream metrics;
    if (measured) {
        metrics.open(options.benchmark);
        if (!metrics) return 4;
        metrics<<"frame,steps,simulation_ms,render_ms,present_ms,frame_ms,working_set_bytes\n";
    }
    if (screenshot) {
        const bool showInterventions=options.scripted && options.panel!=eco::PanelPage::Closed;
        for (unsigned i=0;i<options.frames;++i) {
            if (showInterventions && i==35) active->act(eco::Input::DoseLarge);
            if (showInterventions && i==100) active->act(eco::Input::Feed,{.62F,.35F});
            if (showInterventions && i==180) active->act(eco::Input::WaterChange);
            if (showInterventions && i==300) active->act(eco::Input::LightAuto);
            active->update(eco::SimulationClock::step,false);
        }
    }
    auto last=Clock::now();
    auto nextTitle=last;
    eco::PanelPage page=eco::PanelPage::Closed;
    eco::DesktopUiState ui;
    int focus=-1;
    unsigned eventOffset=0;
    auto setPage=[&](eco::PanelPage pick) {
        page=pick; focus=-1; eventOffset=0;
        ui.show(pick==eco::PanelPage::Closed?eco::DesktopPage::Aquarium:
            pick==eco::PanelPage::Controls?eco::DesktopPage::Controls:
            pick==eco::PanelPage::Events?eco::DesktopPage::Events:eco::DesktopPage::Trends);
        active->selectPage(pick);
        SDL_RenderSetLogicalSize(renderer.get(),page==eco::PanelPage::Closed?0:eco::panelWidth,
                                 page==eco::PanelPage::Closed?0:eco::panelHeight);
        nextTitle=Clock::time_point{};
    };
    setPage(options.panelSet?options.panel:static_cast<eco::PanelPage>(active->savedPage));
    auto setMode=[&](eco::DesktopMode mode) {
        ui.show(mode==eco::DesktopMode::Workbench?eco::DesktopPage::Workbench:eco::DesktopPage::Aquarium);
        page=eco::PanelPage::Closed; focus=-1; eventOffset=0;
        SDL_RenderSetLogicalSize(renderer.get(),mode==eco::DesktopMode::Workbench?eco::panelWidth:0,
                                 mode==eco::DesktopMode::Workbench?eco::panelHeight:0);
        nextTitle=Clock::time_point{};
    };
    setMode(options.modeSet?options.mode:static_cast<eco::DesktopMode>(uiPreferences.mode));
    auto persistUiPreferences=[&]() {
        if(!uiPreferenceStore)return;
        uiPreferences.mode=static_cast<std::uint8_t>(ui.mode()==eco::DesktopMode::Workbench);
        uiPreferences.visual=static_cast<std::uint8_t>(visuals.preset());
        uiPreferences.quality=static_cast<std::uint8_t>(visuals.quality());
        uiPreferences.hud=hudVisible;
        if(uiPreferenceStore->save(uiPreferences)!=eco::UiPreferenceResult::Loaded)
            std::cerr<<"CFUI preference sidecar write failed\n";
    };
    title(window.get(),*active,ui.mode()==eco::DesktopMode::Workbench);
    auto switchHabitat=[&] {
        (void)active->save();
        active=active==&fresh ? &marine:&fresh;
        active->selected();
        active->selectPage(page);
        eventOffset=0;
        nextTitle=Clock::time_point{};
    };
    auto activate=[&](int index) {
        if(ui.page()==eco::DesktopPage::Workbench) {
            const int selected=index<0?focus:index;
            if(selected==0) { setPage(eco::PanelPage::Controls); return false; }
            if(selected==1) { setPage(eco::PanelPage::Events); return false; }
            if(selected==2) { setPage(eco::PanelPage::Trends); return false; }
            return false;
        }
        if (index<0 || static_cast<unsigned>(index)>=std::size(eco::panelButtons)) return false;
        const auto& button=eco::panelButtons[index];
        if (button.special==eco::PanelSpecial::Switch) { switchHabitat(); return true; }
        if (button.special==eco::PanelSpecial::Reset) active->resetEnvironment();
        else active->act(button.action);
        return false;
    };
    auto handleKey=[&](SDL_Keycode k) {
        if(k==SDLK_F1) { setMode(ui.mode()==eco::DesktopMode::Aquarium?eco::DesktopMode::Workbench:eco::DesktopMode::Aquarium); persistUiPreferences(); return false; }
        else if(k==SDLK_v) { visuals.nextPreset(); persistUiPreferences(); return false; }
        else if(k==SDLK_q) { visuals.nextQuality(); persistUiPreferences(); return false; }
        else if(k==SDLK_h) { hudVisible=!hudVisible; persistUiPreferences(); return false; }
        else if (k==SDLK_F2) setPage(page==eco::PanelPage::Controls?eco::PanelPage::Closed:eco::PanelPage::Controls);
        else if (k==SDLK_F3) setPage(page==eco::PanelPage::Events?eco::PanelPage::Closed:eco::PanelPage::Events);
        else if (k==SDLK_F5) setPage(page==eco::PanelPage::Trends?eco::PanelPage::Closed:eco::PanelPage::Trends);
        else if (k==SDLK_TAB) { switchHabitat(); return true; }
        else if (k==SDLK_F11) { const auto flags=SDL_GetWindowFlags(window.get()); SDL_SetWindowFullscreen(window.get(),(flags&SDL_WINDOW_FULLSCREEN_DESKTOP)?0:SDL_WINDOW_FULLSCREEN_DESKTOP); }
        else if (page==eco::PanelPage::Events && k==SDLK_PAGEDOWN)
            eventOffset=std::min(eventOffset+9,static_cast<unsigned>(active->history.events() ? active->history.events()-1 : 0));
        else if (page==eco::PanelPage::Events && k==SDLK_PAGEUP) eventOffset=eventOffset>9?eventOffset-9:0;
        else if (page==eco::PanelPage::Controls && k==SDLK_F4) focus=(focus+1)%static_cast<int>(std::size(eco::panelButtons));
        else if (page==eco::PanelPage::Controls && k==SDLK_RETURN) return activate(focus);
        else if (ui.page()==eco::DesktopPage::Workbench && k==SDLK_F4) focus=(focus+1)%3;
        else if (ui.page()==eco::DesktopPage::Workbench && k==SDLK_RETURN) return activate(focus);
        else key(*active,k);
        return false;
    };
    auto handleClick=[&](int x,int y) {
        const bool drawer=ui.mode()==eco::DesktopMode::Workbench;
        int w{},h{},rw{},rh{};
        SDL_GetRendererOutputSize(renderer.get(),&rw,&rh);
        if(drawer) {
            float lx{},ly{}; SDL_RenderWindowToLogical(renderer.get(),x,y,&lx,&ly);
            x=static_cast<int>(lx); y=static_cast<int>(ly); w=eco::panelWidth; h=eco::panelHeight;
        } else {
            SDL_GetWindowSize(window.get(),&w,&h);
            if(w>0&&h>0){x=x*rw/w;y=y*rh/h;}
        }
        const auto tank=eco::tankRect(drawer,w,h);
        const SDL_Point point{x,y};
        if (tank.w>0 && tank.h>0 && SDL_PointInRect(&point,&tank)) {
            active->act(eco::Input::Feed,{float(x-tank.x)/tank.w,float(y-tank.y)/tank.h});
        } else if (page==eco::PanelPage::Controls) {
            focus=eco::panelHit(x,y);
            return activate(focus);
        } else if(ui.page()==eco::DesktopPage::Workbench) {
            focus=eco::homeHit(x,y); if(focus>=0) activate(focus);
        }
        return false;
    };
    if (options.uiTest) {
        handleKey(SDLK_F2);
        if (page!=eco::PanelPage::Controls) return failUiTest(__LINE__);
        handleClick(1060,144);
        handleClick(350,200);
        auto tested=fresh.world.snapshot().state();
        if (tested.settings.amount!=.60F || tested.resources.feed[0].amount<.59F) return failUiTest(__LINE__);
        if (fresh.update(.05)!=1) return failUiTest(__LINE__);
        handleKey(SDLK_SPACE);
        if (fresh.update(.25)!=0) return failUiTest(__LINE__);
        handleKey(SDLK_SPACE);
        handleClick(903,433);
        if (fresh.world.snapshot().state().settings.pendingWaterChange<.34F) return failUiTest(__LINE__);
        handleKey(SDLK_4);
        handleClick(1030,436);
        if (fresh.world.snapshot().state().settings.targetPhase!=-1.F) return failUiTest(__LINE__);
        if (!handleKey(SDLK_TAB) || active!=&marine || marine.world.snapshot().state().lastCommand.sequence) return failUiTest(__LINE__);
        handleKey(SDLK_F3);
        if (page!=eco::PanelPage::Events) return failUiTest(__LINE__);
        handleKey(SDLK_F5);
        if (page!=eco::PanelPage::Trends || marine.history.trends()!=1) return failUiTest(__LINE__);
        const auto worldTick=fresh.world.snapshot().state().tick;
        handleKey(SDLK_F1);
        if(ui.page()!=eco::DesktopPage::Aquarium || page!=eco::PanelPage::Closed) return failUiTest(__LINE__);
        if(fresh.update(.05)!=1 || fresh.world.snapshot().state().tick!=worldTick+1) return failUiTest(__LINE__);
        handleKey(SDLK_F1);
        if(ui.page()!=eco::DesktopPage::Workbench || fresh.world.snapshot().state().tick!=worldTick+1) return failUiTest(__LINE__);
        handleKey(SDLK_F1);
        if(ui.page()!=eco::DesktopPage::Aquarium) return failUiTest(__LINE__);
        handleKey(SDLK_F1);
        if(eco::homeHit(900,255)!=0) return failUiTest(__LINE__);
        handleKey(SDLK_F4);
        handleKey(SDLK_RETURN);
        if(page!=eco::PanelPage::Controls) return failUiTest(__LINE__);
        const auto preVisual=fresh.world.snapshot().state();
        handleKey(SDLK_v); handleKey(SDLK_q);
        const auto postVisual=fresh.world.snapshot().state();
        if(preVisual.tick!=postVisual.tick || preVisual.rng!=postVisual.rng ||
           preVisual.resources.nutrients!=postVisual.resources.nutrients) return failUiTest(__LINE__);
        handleKey(SDLK_F1);
        handleKey(SDLK_F1);
        handleClick(900,255);
        if(page!=eco::PanelPage::Controls) return failUiTest(__LINE__);
        std::cout<<"PASS: SDL controls, modes, shared running world, habitat isolation and navigation\n";
        return 0;
    }
    bool running=true;
    unsigned frame=0;
    while (running) {
        const auto start=Clock::now();
        double elapsed=std::chrono::duration<double>(start-last).count();
        last=start;
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (offline) continue;
            if (ev.type==SDL_QUIT) running=false;
            if (ev.type==SDL_KEYDOWN && !ev.key.repeat) {
                if (ev.key.keysym.sym==SDLK_ESCAPE) running=false;
                else if (handleKey(ev.key.keysym.sym)) elapsed=0;
            }
            if (ev.type==SDL_MOUSEBUTTONDOWN && ev.button.button==SDL_BUTTON_LEFT) {
                if (handleClick(ev.button.x,ev.button.y)) elapsed=0;
            }
        }
        if (!running) break;
        if (measured) elapsed=1./60;
        const auto steps=screenshot ? 0u : active->update(elapsed);
        const auto advanced=Clock::now();
        int w{},h{};
        SDL_GetRendererOutputSize(renderer.get(),&w,&h);
        SDL_SetRenderDrawColor(renderer.get(),4,11,15,255);
        SDL_RenderClear(renderer.get());
        const bool drawer=ui.mode()==eco::DesktopMode::Workbench;
        const auto tank=eco::tankRect(drawer,drawer?eco::panelWidth:w,drawer?eco::panelHeight:h);
        aquarium.drawActors(tank,active->view.background(),active->view.time(),active->view.actors());
        const auto style=visuals.style();
        if(style.tint.a) {
            SDL_SetRenderDrawColor(renderer.get(),style.tint.r,style.tint.g,style.tint.b,style.tint.a);
            const int band=std::min<int>(style.edgeBandPixels,tank.h/4);
            SDL_Rect top{tank.x,tank.y,tank.w,band},bottom{tank.x,tank.y+tank.h-band,tank.w,band};
            SDL_RenderFillRect(renderer.get(),&top); SDL_RenderFillRect(renderer.get(),&bottom);
        }
        if(style.horizontalLayers) {
            const auto layers=static_cast<int>(style.horizontalLayers);
            SDL_SetRenderDrawColor(renderer.get(),138,210,190,92);
            for(int i=1;i<layers;++i) {
                const int y=tank.y+tank.h*i/layers;
                SDL_RenderDrawLine(renderer.get(),tank.x+8,y,tank.x+tank.w-8,y);
            }
            if(hudVisible) panel.text(14,tank.y+12,eco::VisualSystem::presetName(visuals.preset()),14,{188,230,210,235});
        }
        if(hudVisible&&ui.mode()==eco::DesktopMode::Aquarium) {
            wchar_t badge[96]{};
            std::swprintf(badge,std::size(badge),eco::ui_zh::visualHudFormat,
                eco::VisualSystem::presetName(visuals.preset()),eco::VisualSystem::qualityName(visuals.quality()));
            panel.text(14,tank.y+12,badge,14,{188,230,210,225});
        }
        if(ui.page()==eco::DesktopPage::Workbench) panel.workbench(active->world.snapshot().state(),focus);
        if (page==eco::PanelPage::Controls) panel.controls(active->world.snapshot().state(),focus,active->feedback);
        if (page==eco::PanelPage::Events) panel.events(active->world.snapshot().state(),active->history,eventOffset);
        if (page==eco::PanelPage::Trends) panel.trends(active->world.snapshot().state(),active->history);
        const auto drawn=Clock::now();
        if (screenshot) return capture(renderer.get(),options.capture) ? 0:4;
        SDL_RenderPresent(renderer.get());
        const auto shown=Clock::now();
        if (measured) {
            const auto ms=[](auto d){return std::chrono::duration<double,std::milli>(d).count();};
            metrics<<frame<<','<<steps<<','<<ms(advanced-start)<<','<<ms(drawn-advanced)<<','
                <<ms(shown-drawn)<<','<<ms(shown-start)<<','<<workingSet()<<'\n';
            if (++frame>=options.frames) return metrics ? 0:4;
        } else {
            fresh.autosave(shown);
            marine.autosave(shown);
            if (shown>=nextTitle) {
                title(window.get(),*active,ui.mode()==eco::DesktopMode::Workbench);
                nextTitle=shown+std::chrono::milliseconds(150);
            }
            SDL_Delay(1);
        }
    }
    const auto a=fresh.save(), b=marine.save();
    if (a!=eco::SaveError::None || b!=eco::SaveError::None) {
        const auto message=utf8(eco::ui_zh::saveFailure);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING,eco::ui_zh::appTitleUtf8,message.c_str(),window.get());
        return 1;
    }
    persistUiPreferences();
    return 0;
}
}
int main(int argc,char** argv) {
    Options options;
    if (!parse(argc,argv,options)) {
        std::cerr<<"Usage: CyberFishEcosystem [--marine] [--save-dir PATH] [--probe|--capture BMP|--benchmark CSV] "
                   "[--scripted] [--frames N] [--panel closed|controls|events|trends] [--visual natural|cinematic|artistic|scientific] [--quality balanced|high|performance] [--ui-test]\n";
        return 2;
    }
    if (options.probe) return probe(options,options.marine?eco::HabitatType::Marine:eco::HabitatType::Freshwater);
    const HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if (FAILED(com)) {
        std::cerr<<"Windows imaging initialization failed: "<<std::hex<<com<<'\n';
        return 2;
    }
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)) {
        std::cerr<<SDL_GetError()<<'\n';
        CoUninitialize();
        return 2;
    }
    std::unique_ptr<char,decltype(&SDL_free)> root(SDL_GetBasePath(),SDL_free);
    const auto result=root ? present(options,std::filesystem::path(reinterpret_cast<const char8_t*>(root.get()))):2;
    SDL_Quit();
    CoUninitialize();
    return result;
}
