#pragma once
#include <cstdint>

namespace cyberfish::eco {
enum class DesktopMode : std::uint8_t { Aquarium, Workbench };
enum class DesktopPage : std::uint8_t { Aquarium, Workbench, Controls, Events, Trends };

class DesktopUiState {
public:
    [[nodiscard]] DesktopMode mode() const noexcept {
        return page_==DesktopPage::Aquarium ? DesktopMode::Aquarium : DesktopMode::Workbench;
    }
    [[nodiscard]] DesktopPage page() const noexcept { return page_; }
    void show(DesktopPage page) noexcept { page_=page; }
    void toggleMode() noexcept {
        page_=mode()==DesktopMode::Aquarium ? DesktopPage::Workbench:DesktopPage::Aquarium;
    }
    void togglePanel(DesktopPage page) noexcept {
        page_=page_==page ? DesktopPage::Aquarium:page;
    }
private:
    DesktopPage page_{DesktopPage::Aquarium};
};
} // namespace cyberfish::eco
