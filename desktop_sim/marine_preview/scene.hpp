#pragma once
#include "cyberfish/ecosystem_presentation.hpp"
#include "cyberfish/marine_preview_registry.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

namespace m2 {
namespace eco = cyberfish::eco;
namespace registry = eco::marine_preview;

struct Bounds { float left, top, right, bottom; };
struct Water {
    std::string_view id;
    const char* label;
    Bounds bounds; // Normalized tank coordinates.
    int current;   // Millionths of one tracer orbit per simulation tick.
    float light;   // Relative surface illumination.
    int depthM;    // Reference depth for environment preview.
};
inline constexpr std::array<Water, 4> waters{{
    {"reef_tropical", "M1 Tropical reef", {.13F,.21F,.83F,.68F}, 1300, .95F, 8},
    {"open_pacific", "Open Pacific", {.03F,.10F,.97F,.84F}, 2600, .72F, 40},
    {"benthic_indopacific", "Indo-Pacific benthos", {.08F,.71F,.94F,.92F}, 420, .37F, 65},
    {"jellyfish_habitat", "Moon jelly habitat", {0.F,0.F,1.F,1.F}, 850, .65F, 20}
}};

struct Jellies {
    eco::Ecosystem world{eco::HabitatType::Marine, eco::Profile::Desktop};
    eco::Presentation view{eco::HabitatType::Marine, eco::Profile::Desktop};
};

class Scene {
public:
    explicit Scene(const std::filesystem::path& root, unsigned index);
    void advance(unsigned steps);
    void save();
    void trace(const char* event) const;
    const Water& water() const { return waters.at(index); }
    const unsigned index;
    std::uint64_t tick{};
    unsigned phase{};
    std::optional<Jellies> jellies;
private:
    std::filesystem::path file_;
    bool dirty_{true};
};

class Navigator {
public:
    explicit Navigator(std::filesystem::path root);
    ~Navigator();
    Navigator(const Navigator&) = delete;
    Navigator& operator=(const Navigator&) = delete;
    void select(unsigned index);
    Scene& current() { return *scene_; }
private:
    std::filesystem::path root_;
    void* lock_{};
    std::unique_ptr<Scene> scene_;
};

unsigned zoneIndex(std::string_view id);
} // namespace m2
