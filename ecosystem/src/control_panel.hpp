#pragma once
#include "cyberfish/ecosystem_observations.hpp"
#include "desktop_ui.hpp"
#include "ui_strings_zh.hpp"
#include "labels.hpp"
#include <array>
#include <cstdio>
#include <cwchar>
#include <memory>
#include <string>

namespace cyberfish::eco {
enum class PanelPage : std::uint8_t { Closed, Controls, Events, Trends };
enum class PanelSpecial { None, Switch, Reset };
struct PanelButton { SDL_Rect rect; const wchar_t* label; Input action{Input::Feed}; PanelSpecial special{PanelSpecial::None}; };
inline constexpr int panelWidth=1180,panelHeight=790,drawerLeft=840;
inline constexpr PanelButton panelButtons[]{
    {{858,129,79,29},ui_zh::doseSmall,Input::DoseSmall}, {{946,129,79,29},ui_zh::doseMedium,Input::DoseMedium},
    {{1034,129,128,29},ui_zh::doseLarge,Input::DoseLarge},
    {{858,163,145,29},ui_zh::feedNow,Input::Feed}, {{1011,163,151,29},ui_zh::toggleFood,Input::ToggleFood},
    {{858,256,60,28},ui_zh::autoPhase,Input::LightAuto}, {{921,256,57,28},ui_zh::dawn,Input::LightDawn},
    {{981,256,55,28},ui_zh::day,Input::LightDay}, {{1039,256,55,28},ui_zh::dusk,Input::LightDusk},
    {{1098,256,64,28},ui_zh::night,Input::LightNight},
    {{858,290,147,27},ui_zh::dim,Input::LightDown}, {{1013,290,149,27},ui_zh::brighten,Input::LightUp},
    {{858,385,57,28},ui_zh::flowLeft,Input::FlowLeft}, {{920,385,57,28},ui_zh::flowRight,Input::FlowRight},
    {{982,385,57,28},ui_zh::flowUp,Input::FlowUp}, {{1044,385,57,28},ui_zh::flowDown,Input::FlowDown},
    {{1106,385,56,28},ui_zh::flowStop,Input::FlowStop},
    {{858,420,145,28},ui_zh::waterChange,Input::WaterChange},
    {{1011,420,151,28},ui_zh::resetEnv,Input::FlowDefault,PanelSpecial::Reset},
    {{858,499,72,29},ui_zh::slower,Input::SpeedDown}, {{937,499,72,29},ui_zh::faster,Input::SpeedUp},
    {{1016,499,146,29},ui_zh::pauseResume,Input::PauseToggle},
    {{858,534,304,29},ui_zh::switchHabitatButton,Input::Feed,PanelSpecial::Switch},
};
inline constexpr SDL_Rect homeButtons[]={{858,238,304,44},{858,296,304,44},{858,354,304,44}};
inline SDL_Rect tankRect(PanelPage page,int w,int h) noexcept {
    return page==PanelPage::Closed ? SDL_Rect{0,0,w,h}:SDL_Rect{0,0,drawerLeft,panelHeight};
}
inline SDL_Rect tankRect(bool workbench,int w,int h) noexcept {
    return workbench ? SDL_Rect{0,0,drawerLeft,panelHeight}:SDL_Rect{0,0,w,h};
}
inline int panelHit(int x,int y) noexcept {
    for(unsigned i=0;i<std::size(panelButtons);++i){ SDL_Point p{x,y}; if(SDL_PointInRect(&p,&panelButtons[i].rect)) return static_cast<int>(i); }
    return -1;
}
inline int homeHit(int x,int y) noexcept {
    for(unsigned i=0;i<std::size(homeButtons);++i){ SDL_Point p{x,y}; if(SDL_PointInRect(&p,&homeButtons[i])) return static_cast<int>(i); }
    return -1;
}

class ControlPanel {
public:
    explicit ControlPanel(SDL_Renderer* renderer):renderer_(renderer){}
    void fill(SDL_Rect at,SDL_Color color) const { SDL_SetRenderDrawColor(renderer_,color.r,color.g,color.b,255); SDL_RenderFillRect(renderer_,&at); }
    void text(int x,int y,const std::wstring& value,int size,SDL_Color color,bool bold=false) {
        if(!labels_) labels_=std::make_unique<Labels>(renderer_);
        labels_->draw(x,y,value,size,color,false,bold);
    }
    void text(int x,int y,const wchar_t* value,int size,SDL_Color color,bool bold=false) { text(x,y,std::wstring(value),size,color,bold); }
    void begin(PanelPage page,const EcosystemState& state) {
        fill({drawerLeft,0,panelWidth-drawerLeft,panelHeight},{13,28,32,255}); fill({drawerLeft,0,1,panelHeight},{63,103,100,255});
        const wchar_t* heading=page==PanelPage::Controls?ui_zh::controls:page==PanelPage::Events?ui_zh::events:ui_zh::trends;
        text(858,23,heading,25,paper,true); text(858,55,state.habitat==HabitatType::Marine?ui_zh::marine:ui_zh::freshwater,15,quiet);
    }
    void workbench(const EcosystemState& state,int focus) {
        fill({drawerLeft,0,panelWidth-drawerLeft,panelHeight},{13,28,32,255}); fill({drawerLeft,0,1,panelHeight},{63,103,100,255});
        text(858,22,ui_zh::workbench,26,paper,true); text(858,57,state.habitat==HabitatType::Marine?ui_zh::marine:ui_zh::freshwater,16,mint);
        text(858,84,ui_zh::sharedWorld,14,quiet);
        const auto reading=readEcology(state); wchar_t line[128]{};
        fill({858,118,304,96},{20,42,46,255});
        std::swprintf(line,std::size(line),ui_zh::workbenchActivityFormat,state.settings.paused?ui_zh::paused:ui_zh::running,
                     double(state.tick)/ticksPerSecond,state.settings.speed);
        text(870,130,line,16,paper,true);
        std::swprintf(line,std::size(line),ui_zh::workbenchPopulationFormat,unsigned(reading.population),reading.meanEnergy);
        text(870,160,line,14,quiet);
        std::swprintf(line,std::size(line),ui_zh::workbenchWaterFormat,reading.oxygen,reading.clarity);
        text(870,184,line,13,quiet);
        const wchar_t* nav[]{ui_zh::openControls,ui_zh::openEvents,ui_zh::openTrends};
        for(unsigned i=0;i<std::size(homeButtons);++i){
            fill(homeButtons[i],static_cast<int>(i)==focus?SDL_Color{40,91,82,255}:SDL_Color{24,54,57,255});
            if(static_cast<int>(i)==focus){SDL_SetRenderDrawColor(renderer_,147,217,185,255);SDL_RenderDrawRect(renderer_,&homeButtons[i]);}
            text(873,homeButtons[i].y+12,nav[i],16,paper,true);
        }
        if(state.habitat==HabitatType::Freshwater) text(858,432,ui_zh::plantPreview,13,quiet);
        text(858,486,ui_zh::unavailableMeasurement,13,quiet);
        text(858,548,ui_zh::switchMode,14,mint); text(858,581,ui_zh::switchHabitat,14,quiet);
        text(858,750,ui_zh::openHint,13,quiet);
    }
    void controls(const EcosystemState& state,int focus,const std::wstring& message) {
        begin(PanelPage::Controls,state); const auto& s=state.settings; const auto& e=state.environment; const auto& r=state.resources; wchar_t line[120]{};
        text(858,82,ui_zh::feeding,18,paper,true);
        std::swprintf(line,std::size(line),ui_zh::feedStockFormat,s.food==FoodType::Pellets?ui_zh::pellets:ui_zh::plankton,s.amount*100,r.feed[static_cast<unsigned>(s.food)].amount);
        text(858,105,line,14,quiet); if(s.amount>=.60F) text(858,197,ui_zh::warningDose,13,warn);
        text(858,215,ui_zh::lightPhase,18,paper,true);
        std::swprintf(line,std::size(line),ui_zh::lightSettingFormat,e.light,s.lightLevel,s.targetPhase<0?ui_zh::autoPhase:ui_zh::phaseLocked);
        text(858,235,line,14,quiet); text(858,332,ui_zh::currentWater,18,paper,true);
        std::swprintf(line,std::size(line),ui_zh::flowSettingFormat,e.flow.length(),s.targetFlow.x,s.targetFlow.y);
        text(858,358,line,14,quiet);
        std::swprintf(line,std::size(line),ui_zh::runSettingFormat,s.paused?ui_zh::paused:ui_zh::running,s.speed,s.pendingWaterChange);
        text(858,471,line,15,paper,true);
        for(unsigned i=0;i<std::size(panelButtons);++i){const auto& b=panelButtons[i];const bool sel=static_cast<int>(i)==focus;fill(b.rect,sel?SDL_Color{40,91,82,255}:SDL_Color{24,54,57,255});if(sel){SDL_SetRenderDrawColor(renderer_,147,217,185,255);SDL_RenderDrawRect(renderer_,&b.rect);}text(b.rect.x+8,b.rect.y+5,b.label,14,paper);}
        text(858,576,message.substr(0,40),14,mint); fill({858,614,304,82},{20,42,46,255});
        std::swprintf(line,std::size(line),ui_zh::statusWaterFormat,readEcology(state).oxygen,readEcology(state).clarity);
        text(867,626,line,14,paper,true);
        std::swprintf(line,std::size(line),ui_zh::statusActivityFormat,readEcology(state).meanEnergy,unsigned(readEcology(state).foraging),unsigned(readEcology(state).population));
        text(867,651,line,13,quiet); text(867,674,ui_zh::normalized,12,quiet); text(858,726,ui_zh::controlHelp,12,quiet);
    }
    void events(const EcosystemState& state,const Monitor& history,unsigned offset) {
        begin(PanelPage::Events,state); wchar_t line[100]{}; std::swprintf(line,std::size(line),ui_zh::eventCountFormat,history.events(),ui_zh::retainedNewest); text(858,85,line,14,quiet);
        if(!history.events()) text(858,135,ui_zh::waitingEvents,14,paper);
        for(unsigned i=0;i<9 && i+offset<history.events();++i){const auto e=history.recent(i+offset);const int y=117+68*static_cast<int>(i);fill({858,y,304,63},{22,44,48,255});
            std::swprintf(line,std::size(line),ui_zh::eventTimeFormat,ui_zh::eventSource(e.source),double(e.tick)/ticksPerSecond);text(867,y+3,line,12,quiet);
            text(867,y+19,ui_zh::eventTitle(e),14,paper,true);text(867,y+40,eventDetails(e),12,(e.flags&1)?warn:mint);}
        text(858,751,ui_zh::eventPageHelp,12,quiet);
    }
    void trends(const EcosystemState& state,const Monitor& history) {
        begin(PanelPage::Trends,state); text(858,86,ui_zh::lastSamples,12,quiet); text(858,108,ui_zh::normalized,13,quiet);
        chart(141,ui_zh::water,history,&EcologyReadout::oxygen,&EcologyReadout::clarity,nullptr,ui_zh::trendWaterLegend);
        chart(302,ui_zh::resource,history,&EcologyReadout::pellets,&EcologyReadout::plankton,&EcologyReadout::biofilm,ui_zh::trendResourcesLegend);
        chart(463,ui_zh::group,history,&EcologyReadout::meanEnergy,&EcologyReadout::activity,&EcologyReadout::minEnergy,ui_zh::trendGroupLegend);
        const auto reading=readEcology(state);wchar_t line[100]{};std::swprintf(line,std::size(line),ui_zh::nutrientsReadoutFormat,reading.nutrients,reading.debris);text(858,640,line,14,paper);
        text(858,667,ui_zh::trendWaterMarkHelp,12,quiet);text(858,751,ui_zh::trendsHelp,12,quiet);
    }
    inline static constexpr SDL_Color paper{227,242,235,255},quiet{166,198,193,255},mint{155,218,184,255},warn{252,194,124,255};
private:
    void chart(int top,const wchar_t* name,const Monitor& history,float EcologyReadout::*a,float EcologyReadout::*b,float EcologyReadout::*c,const wchar_t* legend){
        text(858,top,name,17,paper,true);constexpr int left=887,width=266,height=82;const int y=top+26;fill({left,y,width,height},{20,42,46,255});
        text(860,y-3,ui_zh::axisOne,12,quiet);text(860,y+height-15,ui_zh::axisZero,12,quiet);for(int i=0;i<3;++i)fill({left,y+i*(height-1)/2,width,1},{43,70,70,255});
        const auto count=history.trends();if(count>1){const auto oldest=history.trend(count-1).tick,newest=history.trend(0).tick;const auto x=[&](std::uint64_t tick){return left+static_cast<int>((width-1)*double(tick-oldest)/double(newest-oldest));};
            for(std::size_t i=0;i<history.events();++i){const auto e=history.recent(i);if(e.tick<oldest)break;if(e.tick>newest)continue;const wchar_t* mark=nullptr;
                if(e.kind==EventKind::Command&&e.detail==static_cast<unsigned>(CommandKind::Feed))mark=ui_zh::markFeed;
                if(e.kind==EventKind::Command&&e.detail==static_cast<unsigned>(CommandKind::WaterChange))mark=ui_zh::markWater;
                if(e.kind==EventKind::OxygenLow||e.kind==EventKind::OxygenRecovered)mark=ui_zh::markOxygen;if(!mark)continue;int px=x(e.tick);fill({px,y+3,1,height-3},{94,112,102,255});text(std::min(px+1,left+width-10),y+3,mark,12,quiet);}
            const auto line=[&](float EcologyReadout::*m,SDL_Color color,unsigned stride){if(!m)return;SDL_SetRenderDrawColor(renderer_,color.r,color.g,color.b,255);for(std::size_t i=1;i<count;++i){if(stride&&i%stride==0)continue;const auto& older=history.trend(i);const auto& newer=history.trend(i-1);const auto row=[&](const TrendPoint&p){return y+height-1-static_cast<int>((height-1)*p.reading.*m);};SDL_RenderDrawLine(renderer_,x(older.tick),row(older),x(newer.tick),row(newer));}};
            line(a,mint,0);line(b,{130,191,241,255},3);line(c,warn,2);
        } else text(left+7,y+31,ui_zh::collecting,13,quiet);text(858,top+115,legend,12,quiet);
    }
    static std::wstring eventDetails(const EcologyEvent&e){wchar_t line[120]{};if(e.kind==EventKind::Rejected)return ui_zh::controlError(static_cast<ControlError>(e.detail));
        if(e.kind==EventKind::Command){auto kind=static_cast<CommandKind>(e.detail);if(kind==CommandKind::Flow)std::swprintf(line,std::size(line),ui_zh::flowEventFormat,e.values[0],e.values[2],e.values[1],e.values[3]);
            else if(kind==CommandKind::Light)std::swprintf(line,std::size(line),ui_zh::lightEventFormat,e.values[0],e.values[1],e.values[3]<0?ui_zh::autoLighting:ui_zh::phaseLocked);
            else if(kind==CommandKind::Pause)return e.values[1]>0?ui_zh::timeStopped:ui_zh::timeAdvancing;
            else std::swprintf(line,std::size(line),ui_zh::valueChangeFormat,e.values[0],e.values[1],e.flags&1?ui_zh::limited:L"");}
        else if(e.kind==EventKind::Consumption||e.kind==EventKind::WaterExchanged)std::swprintf(line,std::size(line),ui_zh::ledgerValueFormat,ui_zh::resourceLedger,e.values[1]);
        else if(e.kind==EventKind::OxygenLow||e.kind==EventKind::OxygenRecovered||e.kind==EventKind::EnergyLow||e.kind==EventKind::EnergyRecovered)std::swprintf(line,std::size(line),ui_zh::uncertainCauseFormat,e.values[0],e.values[1],ui_zh::causeUncertain);
        else if(e.source==EventSource::Model)std::swprintf(line,std::size(line),ui_zh::observedValueFormat,ui_zh::observed,e.values[0],e.values[1]);return line;}
    SDL_Renderer* renderer_;std::unique_ptr<Labels> labels_;
};
} // namespace cyberfish::eco
