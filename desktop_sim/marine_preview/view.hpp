#pragma once
#include "scene.hpp"
#include "aquarium_view.hpp"
#include "labels.hpp"

namespace m2 {
inline constexpr int width = 960, tankHeight = 470, height = 580;
class View {
public:
    View(SDL_Renderer* renderer, std::filesystem::path assets)
        : renderer_(renderer), assets_(std::move(assets)), labels_(renderer) {}
    void draw(const Scene& scene, bool bounds);
private:
    SDL_Renderer* renderer_;
    std::filesystem::path assets_;
    Labels labels_;
    std::unique_ptr<AquariumView> jellyArt_;
};
} // namespace m2
