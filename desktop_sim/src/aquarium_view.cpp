#include "aquarium_view.hpp"

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace {
using cyberfish::Vec2;
using Microsoft::WRL::ComPtr;
constexpr float tau = 6.283185307F;
constexpr float worldSize = 240.0F;

SDL_Texture* loadPng(SDL_Renderer* renderer, const std::filesystem::path& path) {
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(factory.GetAddressOf())))) return nullptr;
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                   WICDecodeMetadataCacheOnLoad, &decoder))) return nullptr;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(decoder->GetFrame(0, &frame)) || FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
            WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return nullptr;
    UINT width{}, height{};
    if (FAILED(converter->GetSize(&width, &height)) || width == 0 || height == 0 ||
        width > 4096 || height > 4096) return nullptr;
    std::vector<BYTE> pixels(width * height * 4U);
    if (FAILED(converter->CopyPixels(nullptr, width * 4U, static_cast<UINT>(pixels.size()),
                                    pixels.data()))) return nullptr;
    auto* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                      static_cast<int>(width), static_cast<int>(height));
    if (texture && SDL_UpdateTexture(texture, nullptr, pixels.data(), static_cast<int>(width * 4U)) != 0) {
        SDL_DestroyTexture(texture);
        return nullptr;
    }
    if (texture) {
        SDL_SetTextureScaleMode(texture, SDL_ScaleModeLinear);
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    }
    return texture;
}

SDL_FPoint tankPoint(SDL_Rect tank, float u, float v) {
    return {tank.x + u * tank.w, tank.y + v * tank.h};
}

SDL_FPoint worldPoint(SDL_Rect tank, Vec2 p) {
    return tankPoint(tank, p.x / worldSize, p.y / worldSize);
}

float depthFor(std::uint32_t id) {
    return static_cast<float>((id * 37U) % 101U) / 100.0F;
}

Uint8 channel(float value) {
    return static_cast<Uint8>(std::clamp(value, 0.0F, 255.0F));
}

void setColor(SDL_Renderer* renderer, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
}

void ellipse(SDL_Renderer* renderer, SDL_FPoint p, float rx, float ry, SDL_Color color) {
    std::array<SDL_FPoint, 33> outline{};
    for (std::size_t i = 0; i < outline.size(); ++i) {
        const float angle = static_cast<float>(i) * tau / (outline.size() - 1);
        outline[i] = {p.x + rx * std::cos(angle), p.y + ry * std::sin(angle)};
    }
    setColor(renderer, color);
    SDL_RenderDrawLinesF(renderer, outline.data(), static_cast<int>(outline.size()));
}

void glow(SDL_Renderer* renderer, SDL_FPoint position, float rx, float ry, SDL_Color color) {
    std::array<SDL_Vertex, 10> vertices{};
    std::array<int, 24> indices{};
    vertices[0] = {position, color, {}};
    color.a = 0;
    for (int i = 0; i < 8; ++i) {
        const float angle = i * tau / 8;
        vertices[i + 1] = {{position.x + rx * std::cos(angle), position.y + ry * std::sin(angle)}, color, {}};
        indices[3 * i] = 0;
        indices[3 * i + 1] = i + 1;
        indices[3 * i + 2] = i + 2;
    }
    vertices.back() = vertices[1];
    SDL_RenderGeometry(renderer, nullptr, vertices.data(), static_cast<int>(vertices.size()),
                       indices.data(), static_cast<int>(indices.size()));
}


}

AquariumView::AquariumView(SDL_Renderer* renderer, const std::filesystem::path& assetRoot, bool habitats)
    : renderer_(renderer), backdrop_(loadPng(renderer, assetRoot / "backgrounds" / "aquascape.png"), SDL_DestroyTexture),
      habitats_(habitats) {
    const std::array names{"tetra.png", "clownfish.png", "guppy.png"};
    const std::array plantNames{"ribbon.png", "fern.png", "broadleaf.png"};
    for (std::size_t i = 0; i < fish_.size(); ++i) {
        plants_[i].reset(loadPng(renderer, assetRoot / "plants" / plantNames[i]));
        fish_[i].texture.reset(loadPng(renderer, assetRoot / "fish" / names[i]));
        int width{}, height{};
        if (fish_[i].texture && SDL_QueryTexture(fish_[i].texture.get(), nullptr, nullptr, &width, &height) == 0) {
            fish_[i].aspect = static_cast<float>(height) / width;
        }
    }
    if (!habitats_) return;
    const auto dir = assetRoot / "habitats";
    ocean_.reset(loadPng(renderer, dir / "ocean.png"));
    constexpr std::array files{"blue_dream.png","river_snail.png","moon.png"};
    for (std::size_t i=0; i<animals_.size(); ++i) {
        auto& atlas = animals_[i];
        atlas.texture.reset(loadPng(renderer,dir/files[i]));
        int width{},height{};
        if (atlas.texture && SDL_QueryTexture(atlas.texture.get(),nullptr,nullptr,&width,&height) == 0 &&
            width%6 == 0 && height%3 == 0) {
            atlas.frameWidth = width/6;
            atlas.frameHeight = height/3;
        }
    }
}

bool AquariumView::ready() const noexcept {
    return (!habitats_ || (ocean_ && std::all_of(animals_.begin(),animals_.end(),[](const auto& atlas) {
               return atlas.frameWidth > 0 && atlas.frameHeight > 0;
           }))) &&
           backdrop_ && std::all_of(fish_.begin(), fish_.end(), [](const auto& fish) { return !!fish.texture; }) &&
           std::all_of(plants_.begin(), plants_.end(), [](const auto& plant) { return !!plant; });
}

void AquariumView::drawWater(SDL_Rect tank, const cyberfish::SimulationWorld& world, float time) {
    const auto environment = world.environment().sample();
    const float caustics = world.effects().caustics ? environment.caustics : 0.0F;
    constexpr int columns = 32;
    constexpr int rows = 18;
    std::array<SDL_Vertex, (columns + 1) * (rows + 1)> mesh{};
    std::array<int, columns * rows * 6> indices{};
    int width{}, height{};
    SDL_QueryTexture(backdrop_.get(), nullptr, nullptr, &width, &height);
    const float imageAspect = static_cast<float>(width) / height;
    const float tankAspect = static_cast<float>(tank.w) / tank.h;
    const float cropX = std::min(1.0F, tankAspect / imageAspect) * 0.970F;
    const float cropY = std::min(1.0F, imageAspect / tankAspect) * 0.970F;
    std::array<const cyberfish::AmbientParticle*, 32> ripples{};
    std::size_t rippleCount = 0;
    for (const auto& particle : world.particles().particles()) {
        if (rippleCount < ripples.size() && particle.active && particle.kind == cyberfish::ParticleKind::Ripple)
            ripples[rippleCount++] = &particle;
    }
    for (int y = 0; y <= rows; ++y) {
        const float v = static_cast<float>(y) / rows;
        for (int x = 0; x <= columns; ++x) {
            const float u = static_cast<float>(x) / columns;
            const float wave = std::sin(26.0F * u + 13.0F * v - 2.7F * time);
            const float ripple = std::sin(39.0F * u - 21.0F * v + 1.9F * time);
            const float surface = 0.12F + 0.88F * std::exp(-11.0F * v);
            Vec2 refraction{(wave + 0.34F * ripple) * surface * 0.007F, ripple * surface * 0.003F};
            const Vec2 point{u * worldSize, v * worldSize};
            for (std::size_t r = 0; r < rippleCount; ++r) {
                const auto& particle = *ripples[r];
                const Vec2 offset = point - particle.position;
                const float distance = offset.length();
                const float envelope = std::max(0.0F, 1.0F - std::abs(distance - particle.radius) / 14.0F);
                if (distance > 0.1F && envelope > 0.0F)
                    refraction += offset * (envelope * std::sin(0.58F * (distance - particle.radius)) * 0.015F /
                                            ((1.0F + 2.0F * particle.age) * distance));
            }
            const float light = (246.0F + caustics * (4.2F * wave + 3.0F * ripple)) * environment.ambient;
            const int i = y * (columns + 1) + x;
            mesh[i] = {tankPoint(tank, u, v), {channel(light * environment.red),
                       channel(light * environment.green), channel((light + 4.0F) * environment.blue), 255},
                       {std::clamp(0.5F + (u - 0.5F) * cropX + refraction.x, 0.0F, 1.0F),
                        std::clamp(0.5F + (v - 0.5F) * cropY + refraction.y, 0.0F, 1.0F)}};
            if (x < columns && y < rows) {
                const int next = i + columns + 1;
                const int cell[] = {i, i+1, next, i+1, next+1, next};
                std::copy(std::begin(cell), std::end(cell), indices.begin() + (y * columns + x) * 6);
            }
        }
    }
    SDL_RenderGeometry(renderer_, backdrop_.get(), mesh.data(), static_cast<int>(mesh.size()),
                       indices.data(), static_cast<int>(indices.size()));

    // Soft moving shafts and projected light on the bottom follow the surface wave.
    if (caustics <= 0.0F) return;
    const int tier = static_cast<int>(world.quality());
    for (int i = 0; i < 1 + 2 * tier; ++i) {
        const float phase = time * 0.54F + i * 1.28F;
        const float origin = 0.09F + i * 0.059F + 0.016F * std::sin(phase);
        const float spread = 0.047F + i * 0.008F;
        const SDL_Color center{channel(255 * environment.red), channel(231 * environment.green),
                               channel(152 * environment.blue), channel(caustics * (17.0F + 8.0F * std::cos(phase)))};
        const SDL_Color fade{center.r, center.g, center.b, 0};
        const std::array<SDL_Vertex, 6> shaft{{
            {tankPoint(tank, origin - 0.018F, 0.0F), fade, {}},
            {tankPoint(tank, origin, 0.0F), center, {}},
            {tankPoint(tank, origin + 0.018F, 0.0F), fade, {}},
            {tankPoint(tank, origin + 0.14F - spread, 0.73F), fade, {}},
            {tankPoint(tank, origin + 0.14F, 0.73F), fade, {}},
            {tankPoint(tank, origin + 0.14F + spread, 0.73F), fade, {}}
        }};
        constexpr int triangles[]{0,1,3,1,4,3,1,2,4,2,5,4};
        SDL_RenderGeometry(renderer_, nullptr, shaft.data(), static_cast<int>(shaft.size()), triangles, 12);
    }
    for (int i = 0; i < 3 + 3 * tier; ++i) {
        const float phase = time * 0.86F + i * 1.52F;
        const float y = 0.82F + 0.021F * i;
        glow(renderer_, tankPoint(tank, 0.51F + 0.11F * std::sin(phase), y),
             tank.w * (y - 0.72F) * 0.52F, tank.h * 0.009F,
             {channel(255 * environment.red), channel(222 * environment.green),
              channel(151 * environment.blue), channel(caustics * (16.0F + 9.0F * std::sin(phase * 1.2F)))});
    }
}

void AquariumView::drawFish(SDL_Rect tank, const cyberfish::Fish& fish, float depth, float time,
                            const cyberfish::EnvironmentLight& environment) {
    const auto species = static_cast<std::size_t>(fish.species);
    const auto& art = fish_[species];
    constexpr std::array lengths{0.106F, 0.121F, 0.116F};
    const float width = tank.h * lengths[species] * (0.78F + 0.46F * depth);
    const float height = width * art.aspect;
    const float speed = fish.velocity.length();
    const float phase = time * (8.5F + 0.19F * cyberfish::speciesProfile(fish.species).maxSpeed)
                        + fish.id * 2.39996F;
    const float dx = fish.velocity.x * tank.w;
    const float dy = fish.velocity.y * tank.h;
    const float magnitude = std::hypot(dx, dy);
    const float cosAngle = magnitude > 0.001F ? dx / magnitude : 1.0F;
    const float sinAngle = magnitude > 0.001F ? dy / magnitude : 0.0F;
    // Keep the dorsal fin above the fish after a turn, including when swimming to the left.
    const float facing = dx < 0.0F ? -1.0F : 1.0F;
    auto position = worldPoint(tank, fish.position);
    const float margin = width * 0.56F;
    position.x = std::clamp(position.x, tank.x + margin, tank.x + tank.w - margin);
    position.y = std::clamp(position.y, tank.y + margin, tank.y + tank.h - margin);

    constexpr int strips = 14;
    constexpr int levels = 4;
    std::array<SDL_Vertex, (strips + 1) * (levels + 1)> mesh{};
    std::array<int, strips * levels * 6> indices{};
    for (int x = 0; x <= strips; ++x) {
        const float u = static_cast<float>(x) / strips;
        const float tail = (1.0F - u) * (1.0F - u);
        const float undulation = std::sin(phase - u * 4.4F);
        const float length = (u - 0.5F) * width + width * tail * 0.08F * undulation;
        for (int y = 0; y <= levels; ++y) {
            const float v = static_cast<float>(y) / levels;
            const float thickness = height * (0.92F + tail * 0.15F * std::cos(phase - 1.5F * u));
            const float side = facing * ((v - 0.5F) * thickness +
                width * tail * (0.062F + speed * 0.00095F) * undulation);
            const float sun = (1.0F - v) * 6.0F * std::sin(time * 2.0F + fish.position.x * 0.07F + u * 4.0F);
            const float lighting = 0.72F + 0.28F * environment.ambient;
            const float light = (181.0F + depth * 68.0F - 10.0F * v + sun * environment.caustics) * lighting;
            const int i = x * (levels + 1) + y;
            mesh[i] = {{position.x + length * cosAngle - side * sinAngle,
                        position.y + length * sinAngle + side * cosAngle},
                       {channel(light), channel(light + 4.0F), channel(light + 7.0F), 255}, {u, v}};
            if (x < strips && y < levels) {
                const int next = i + levels + 1;
                const int cell[] = {i, next, i+1, i+1, next, next+1};
                std::copy(std::begin(cell), std::end(cell), indices.begin() + (x * levels + y) * 6);
            }
        }
    }
    SDL_RenderGeometry(renderer_, art.texture.get(), mesh.data(), static_cast<int>(mesh.size()),
                       indices.data(), static_cast<int>(indices.size()));
}

void AquariumView::drawPlants(SDL_Rect tank, const cyberfish::SimulationWorld& world, float time, bool foreground) {
    const auto environment = world.environment().sample();
    const float motion = world.effects().plantMotion ? 1.0F : 0.0F;
    enum class Kind { Ribbon, Fern, Broadleaf };
    struct Plant {
        float x, y, height, widthRatio, anchor;
        Kind kind;
        bool foreground, mirror;
    };
    constexpr std::array plants{
        Plant{0.027F,0.82F,0.31F,0.67F,0.18F,Kind::Ribbon,false,false},
        Plant{0.912F,0.846F,0.27F,0.78F,0.43F,Kind::Fern,false,false},
        Plant{0.985F,0.91F,0.32F,0.67F,0.18F,Kind::Ribbon,true,true},
        Plant{0.935F,1.025F,0.29F,0.78F,0.43F,Kind::Fern,true,false},
        Plant{0.088F,1.012F,0.20F,1.05F,0.43F,Kind::Broadleaf,true,false},
        Plant{0.795F,1.018F,0.125F,1.05F,0.43F,Kind::Broadleaf,true,true}
    };
    constexpr int columns = 10, rows = 13;
    for (std::size_t p = 0; p < plants.size(); ++p) {
        const auto& plant = plants[p];
        if (plant.foreground != foreground) continue;
        const auto root = tankPoint(tank, plant.x, plant.y);
        const float height = tank.h * plant.height;
        const float width = height * plant.widthRatio;
        const float current = world.flow().sample({plant.x * worldSize, plant.y * worldSize}).x;
        const float drift = std::clamp(current * 0.0030F, -0.13F, 0.13F);
        const float phase = time * (0.85F + 0.10F * (p % 3)) + p * 2.40F;
        std::array<SDL_Vertex, (columns+1)*(rows+1)> mesh{};
        std::array<int, columns*rows*6> indices{};
        for (int y = 0; y <= rows; ++y) {
            const float v = static_cast<float>(y) / rows;
            const float tip = 1.0F - v;
            for (int x = 0; x <= columns; ++x) {
                const float u = static_cast<float>(x) / columns;
                const float sway = motion * (0.075F * std::sin(phase + u*2.4F - v*3.1F) + drift) * tip * tip;
                const float lift = motion * 0.021F * std::cos(phase*1.17F + u*4.4F) * tip;
                const float localX = (plant.mirror ? 1.0F-u : u) - (plant.mirror ? 1.0F-plant.anchor : plant.anchor);
                const float illumination = (0.25F + 0.75F * environment.ambient) *
                    ((foreground ? 213.0F : 175.0F) + 21.0F * tip +
                     10.0F * std::sin(time*1.1F + u*6.0F + v*7.0F) * tip);
                const int i = y*(columns+1)+x;
                mesh[i] = {{root.x + localX*width + sway*height, root.y - (tip + lift)*height},
                           {channel(illumination * environment.red),
                            channel((illumination + 11.0F) * environment.green),
                            channel(illumination * environment.blue), 255}, {u,v}};
                if (x < columns && y < rows) {
                    const int next = i+columns+1;
                    const int cell[]{i,i+1,next,i+1,next+1,next};
                    std::copy(std::begin(cell),std::end(cell),indices.begin()+(y*columns+x)*6);
                }
            }
        }
        SDL_RenderGeometry(renderer_,plants_[static_cast<std::size_t>(plant.kind)].get(),mesh.data(),
                           static_cast<int>(mesh.size()),indices.data(),static_cast<int>(indices.size()));
    }
}

void AquariumView::drawParticles(SDL_Rect tank, const cyberfish::SimulationWorld& world, float time) {
    const float scale = tank.h / 640.0F;
    const int farSilt = world.effects().silt ? 7 + static_cast<int>(world.quality()) * 16 : 0;
    for (int i = 0; i < farSilt; ++i) {
        const float seed = i * 2.39996F;
        const float u = std::fmod(1.0F + (i * 39 % 101) / 101.0F + std::sin(time * 0.33F + seed) * 0.024F, 1.0F);
        const float v = 1.0F - std::fmod((i * 29 % 103) / 103.0F + time * (0.011F + i % 4 * 0.004F), 1.0F);
        const float radius = scale * (0.8F + (i % 6) * 0.42F);
        glow(renderer_, tankPoint(tank, u, v), radius, radius,
             {190, 226, 204, channel(59.0F + 30.0F * std::sin(seed + time * 1.3F))});
    }
    for (const auto& particle : world.particles().particles()) {
        if (!particle.active) continue;
        const auto at = worldPoint(tank, particle.position);
        const float radius = std::max(1.0F, particle.radius * tank.h / worldSize);
        const float fade = std::clamp(1.0F - particle.age / particle.lifetime, 0.0F, 1.0F);
        if (particle.kind == cyberfish::ParticleKind::Bubble) {
            if (!world.effects().bubbles) continue;
            const float growth = radius * (1.0F + 0.24F * (1.0F - fade));
            ellipse(renderer_, at, growth * 0.93F, growth, {152, 211, 196, channel(79.0F * fade)});
            glow(renderer_, {at.x - growth * 0.33F, at.y - growth * 0.48F}, growth * 0.56F,
                 growth * 0.40F, {237, 255, 229, channel(169.0F * fade)});
        } else if (particle.kind == cyberfish::ParticleKind::Ripple) {
            ellipse(renderer_, at, radius * tank.w / tank.h, radius,
                    {204, 233, 207, channel(72.0F * fade)});
        } else if (particle.kind == cyberfish::ParticleKind::Silt) {
            if (world.effects().silt)
                glow(renderer_, at, radius * 0.58F, radius * 0.58F, {196, 220, 184, channel(92.0F * fade)});
        } else {
            glow(renderer_, at, radius * 0.72F, radius * 0.72F,
                 {203, 221, 155, channel(110.0F * fade)});
        }
    }
    for (std::size_t index = 0; index < world.food().capacity(); ++index) {
        const auto& food = world.food().particle(index);
        if (!food.active) continue;
        const auto at = worldPoint(tank, food.position);
        glow(renderer_, at, 4.7F * scale, 4.0F * scale, {231, 137, 55, 232});
        glow(renderer_, {at.x - scale, at.y - scale}, 2.4F * scale, 2.2F * scale, {255, 224, 142, 255});
    }
}

void AquariumView::drawOcean(SDL_Rect tank, const cyberfish::SimulationWorld& world, float time) {
    const auto light = world.environment().sample();
    const float brightness = .62F + .38F * light.ambient;
    SDL_SetTextureColorMod(ocean_.get(),channel(232*brightness),channel(246*brightness),channel(255*brightness));
    SDL_RenderCopy(renderer_,ocean_.get(),nullptr,&tank);
    if (world.effects().caustics) {
        for (int i=0; i<6; ++i) {
            const float x = .05F + .135F*i + .025F*std::sin(time*.32F+i*.86F);
            const SDL_Color shine{92,194,229,channel(light.caustics*24.0F)};
            const SDL_Color fade{92,194,229,0};
            const SDL_Color middle{92,194,229,channel(light.caustics*8.0F)};
            const SDL_Vertex vertices[]{
                {tankPoint(tank,x-.021F,0),fade,{}},{tankPoint(tank,x,0),shine,{}},
                {tankPoint(tank,x+.025F,0),fade,{}},{tankPoint(tank,x+.095F,.4F),fade,{}},
                {tankPoint(tank,x+.130F,.4F),middle,{}},{tankPoint(tank,x+.182F,.4F),fade,{}},
                {tankPoint(tank,x+.17F,.92F),fade,{}},{tankPoint(tank,x+.22F,.92F),fade,{}},
                {tankPoint(tank,x+.32F,.92F),fade,{}}
            };
            constexpr int triangles[]{0,1,4,0,4,3,1,2,5,1,5,4,3,4,7,3,7,6,4,5,8,4,8,7};
            SDL_RenderGeometry(renderer_,nullptr,vertices,9,triangles,24);
        }
    }
    if (!world.effects().silt) return;
    const int dots = 18 + 14 * static_cast<int>(world.quality());
    for (int i=0; i<dots; ++i) {
        const float rawX = ((i*79+43)%211)/211.0F + time*(.005F+.002F*(i%3));
        const float rawY = ((i*43+19)%193)/193.0F + time*.002F;
        const SDL_FPoint pos = tankPoint(tank,rawX-std::floor(rawX),rawY-std::floor(rawY));
        const float radius = .8F + .43F*(i%4);
        const Uint8 alpha = channel(16+31*(.5F+.5F*std::sin(time*.53F+i)));
        const SDL_FRect fleck{pos.x,pos.y,radius,radius};
        SDL_SetRenderDrawColor(renderer_,151,216,235,alpha);
        SDL_RenderFillRectF(renderer_,&fleck);
    }
}

void AquariumView::drawHabitatAnimals(SDL_Rect tank, const cyberfish::SimulationWorld& world,
                                     cyberfish::ArrayView<const cyberfish::HabitatAnimal> animals) {
    const auto light = world.environment().sample();
    for (const auto& animal : animals) {
        const auto& atlas = animals_[static_cast<std::size_t>(animal.species)];
        const int frame = std::clamp(static_cast<int>(animal.animation*18),0,17);
        const SDL_Rect slice{frame%6*atlas.frameWidth,frame/6*atlas.frameHeight,atlas.frameWidth,atlas.frameHeight};
        const auto center = tankPoint(tank,animal.position.x/world.config().width,
                                          animal.position.y/world.config().height);
        const float w = tank.w * animal.width;
        const float h = w * atlas.frameHeight / atlas.frameWidth;
        const SDL_FRect dest{center.x-w*.5F,center.y-h*.5F,w,h};
        const bool marine = animal.species == cyberfish::HabitatSpecies::MoonJellyfish;
        const float intensity = (marine ? .60F : .46F) + (marine ? .40F : .54F)*light.ambient;
        SDL_SetTextureColorMod(atlas.texture.get(),channel(255*intensity*(marine?.88F:1.0F)),
                              channel(255*intensity),channel(255*intensity));
        SDL_RenderCopyExF(renderer_,atlas.texture.get(),&slice,&dest,0.0,nullptr,
                          animal.facesRight ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    }
}

void AquariumView::draw(SDL_Rect viewport, const cyberfish::SimulationWorld& world, float time) {
    drawActors(viewport,world,time,{world.fish().fish(),world.habitatLife().animals()});
}

void AquariumView::drawActors(SDL_Rect viewport,const cyberfish::SimulationWorld& world,float time,
                              const cyberfish::SceneActors& actors) {
    SDL_RenderSetClipRect(renderer_, &viewport);
    const bool marine=world.config().habitat == cyberfish::Habitat::Marine;
    if (marine) {
        drawOcean(viewport,world,time);
    } else {
        drawWater(viewport,world,time);
        drawPlants(viewport,world,time,false);
    }
    auto environment = world.environment().sample();
    if (!world.effects().caustics) environment.caustics = 0.0F;
    const auto fish = actors.fish;
    // Small bounded school. Draw farther fish before nearby fish without allocating a copy.
    std::array<const cyberfish::Fish*, 64> ordered{};
    const auto count = std::min(fish.size(), ordered.size());
    for (std::size_t i = 0; i < count; ++i) ordered[i] = &fish[i];
    std::sort(ordered.begin(), ordered.begin() + count, [](auto a, auto b) {
        return depthFor(a->id) < depthFor(b->id);
    });
    for (std::size_t i = 0; i < count; ++i) {
        drawFish(viewport, *ordered[i], depthFor(ordered[i]->id), time, environment);
    }
    if (marine) drawHabitatAnimals(viewport,world,actors.animals);
    drawParticles(viewport, world, time);
    if (!marine) {
        drawHabitatAnimals(viewport,world,actors.animals);
        drawPlants(viewport,world,time,true);
    }
    for (const auto& food:actors.food) {
        const auto p=tankPoint(viewport,food.position.x/world.config().width,food.position.y/world.config().height);
        SDL_SetRenderDrawColor(renderer_,food.plankton?145:246,food.plankton?223:178,food.plankton?220:96,210);
        SDL_FRect dot{p.x,p.y,3,3};
        SDL_RenderFillRectF(renderer_,&dot);
    }
    if (actors.clarity<1.F) {
        SDL_SetRenderDrawColor(renderer_,56,82,58,channel((1-actors.clarity)*95));
        SDL_RenderFillRect(renderer_,&viewport);
    }
    if (actors.brightness<1.F) {
        SDL_SetRenderDrawColor(renderer_,5,17,28,channel((1-actors.brightness)*175));
        SDL_RenderFillRect(renderer_,&viewport);
    }
    SDL_RenderSetClipRect(renderer_, nullptr);
}
