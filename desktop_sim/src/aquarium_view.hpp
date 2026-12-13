#pragma once

#include <SDL.h>

#include "cyberfish/world.hpp"
#include "cyberfish/scene_actors.hpp"

#include <array>
#include <filesystem>
#include <memory>

class AquariumView {
public:
    AquariumView(SDL_Renderer* renderer, const std::filesystem::path& assetRoot, bool habitats = false);
    bool ready() const noexcept;
    void draw(SDL_Rect viewport, const cyberfish::SimulationWorld& world, float time);
    void drawActors(SDL_Rect viewport, const cyberfish::SimulationWorld& world, float time,
                    const cyberfish::SceneActors& actors);

private:
    using Texture = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;
    struct FishArt {
        Texture texture{nullptr, SDL_DestroyTexture};
        float aspect{1.0F};
    };
    struct HabitatArt {
        Texture texture{nullptr, SDL_DestroyTexture};
        int frameWidth{};
        int frameHeight{};
    };

    SDL_Renderer* renderer_;
    Texture backdrop_{nullptr, SDL_DestroyTexture};
    Texture ocean_{nullptr, SDL_DestroyTexture};
    std::array<HabitatArt,3> animals_{};
    bool habitats_{};
    std::array<FishArt, 3> fish_{};
    std::array<Texture, 3> plants_{{{nullptr, SDL_DestroyTexture}, {nullptr, SDL_DestroyTexture},
                                    {nullptr, SDL_DestroyTexture}}};

    void drawWater(SDL_Rect tank, const cyberfish::SimulationWorld& world, float time);
    void drawFish(SDL_Rect tank, const cyberfish::Fish& fish, float depth, float time,
                  const cyberfish::EnvironmentLight& light);
    void drawPlants(SDL_Rect tank, const cyberfish::SimulationWorld& world, float time, bool foreground);
    void drawParticles(SDL_Rect tank, const cyberfish::SimulationWorld& world, float time);
    void drawOcean(SDL_Rect tank, const cyberfish::SimulationWorld& world, float time);
    void drawHabitatAnimals(SDL_Rect tank, const cyberfish::SimulationWorld& world,
                            cyberfish::ArrayView<const cyberfish::HabitatAnimal> animals);
};
