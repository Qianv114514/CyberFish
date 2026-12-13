#include "desktop_ui.hpp"
#include "ui_strings_zh.hpp"
#include <windows.h>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace cyberfish::eco;
void check(bool value,const char* label){if(!value){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}}
int main(){
    DesktopUiState ui;
    check(ui.mode()==DesktopMode::Aquarium && ui.page()==DesktopPage::Aquarium,"starts in aquarium view");
    ui.toggleMode(); check(ui.mode()==DesktopMode::Workbench && ui.page()==DesktopPage::Workbench,"F1 opens workbench");
    ui.togglePanel(DesktopPage::Controls); check(ui.mode()==DesktopMode::Workbench && ui.page()==DesktopPage::Controls,"F2 opens controls in workbench");
    ui.togglePanel(DesktopPage::Controls); check(ui.mode()==DesktopMode::Aquarium && ui.page()==DesktopPage::Aquarium,"F2 retains close behavior");
    ui.togglePanel(DesktopPage::Events); check(ui.mode()==DesktopMode::Workbench && ui.page()==DesktopPage::Events,"F3 opens events");
    ui.togglePanel(DesktopPage::Events); check(ui.page()==DesktopPage::Aquarium,"F3 retains close behavior");
    ui.togglePanel(DesktopPage::Trends); check(ui.mode()==DesktopMode::Workbench && ui.page()==DesktopPage::Trends,"F5 opens trends");
    ui.togglePanel(DesktopPage::Trends); check(ui.page()==DesktopPage::Aquarium,"F5 retains close behavior");
    ui.toggleMode(); check(ui.page()==DesktopPage::Workbench,"F1 returns to workbench overview");
    check(std::wstring_view(ui_zh::workbench).find(L'生')!=std::wstring_view::npos,"Chinese workbench label");
    check(ui_zh::eventSource(EventSource::Model)==L"生态模型","localized event source");
    check(ui_zh::eventTitle({0,0,EventKind::OxygenLow,EventSource::Model,0,0,{}})==L"溶解氧模拟值偏低","localized event title");
    check(ui_zh::controlError(ControlError::Flow)==L"水流方向设置无效","localized control error");
    HDC dc=CreateCompatibleDC(nullptr);
    HFONT font=CreateFontW(-18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
    check(dc&&font,"system Chinese font available");
    HGDIOBJ old=SelectObject(dc,font);
    const wchar_t* sample=L"生态工作台环境控制溶解氧模拟值水体清澈度趋势观察";
    const int length=static_cast<int>(std::wcslen(sample));
    std::vector<WORD> glyphs(static_cast<std::size_t>(length));
    check(GetGlyphIndicesW(dc,sample,length,glyphs.data(),GGI_MARK_NONEXISTING_GLYPHS)!=GDI_ERROR,"GDI glyph lookup succeeds");
    for(WORD glyph:glyphs) check(glyph!=0xffff,"Chinese UI glyph exists in installed font");
    SelectObject(dc,old); DeleteObject(font); DeleteDC(dc);
    std::cout<<"PASS: desktop navigation and Chinese UI strings\n";
}
