#pragma once

#include "cyberfish/math.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace cyberfish::eco {

// Isolated freshwater desktop prototype. Biomass is a normalized visual/model
// index, not grams; nutrient/debris are the existing normalized stock units.
inline constexpr std::size_t maxPlants=8;
inline constexpr unsigned plantTicksPerSecond=20;
enum class PlantKind : std::uint8_t { StemCanopy, RootRosette };
enum class PlantHabitat : std::uint8_t { FreshwaterOnly };
enum class PlantStage : std::uint8_t { Establishing, Growing, Stable, Stressed, Declining };
enum class PlantCause : std::uint8_t { None, LowLight, LowNutrients, HighFlow, Capacity };

struct PlantDefinition {
    PlantKind kind{};
    const char* displayName{};
    PlantHabitat habitat{PlantHabitat::FreshwaterOnly};
    float lightMinimum{},lightPreferred{},lightTolerance{};
    float nutrientPerHour{},maxBiomassRatePerHour{},biomassCapacity{};
    float rootShare{},flowSensitivity{},shadeFactor{},spaceRadius{};
};

struct PlantState {
    PlantKind kind{};
    Vec2 root{};
    float biomass{},rootBiomass{},canopyBiomass{},rootCondition{1},canopyCondition{1},health{1};
    PlantStage stage{PlantStage::Establishing};
    PlantCause cause{PlantCause::None};
    float lightExposure{},nutrientAccess{},flowLoad{};
    std::uint32_t stageChanges{};
};

struct PlantResources {
    float nutrients{},debris{},light{1},flow{};
};

struct PlantDiagnostics {
    double nutrientUptake{},biomassProduced{},biomassSenesced{},debrisProduced{};
    double nutrientResidual{};
};

class PlantEcology {
public:
    static constexpr unsigned ticksPerSecond=plantTicksPerSecond;
    static constexpr std::size_t capacity=maxPlants;
    static constexpr float fixedStepSeconds=1.0F/static_cast<float>(plantTicksPerSecond);

    PlantEcology() noexcept {
        add(PlantKind::StemCanopy,{.25F,.88F},.35F);
        add(PlantKind::RootRosette,{.48F,.89F},.28F);
    }

    [[nodiscard]] static const PlantDefinition& definition(PlantKind kind) noexcept {
        static constexpr std::array<PlantDefinition,2> defs{{
            {PlantKind::StemCanopy,"茎叶型水草",PlantHabitat::FreshwaterOnly,.34F,.72F,.18F,
             .018F,.018F,.90F,.24F,.72F,.44F,.14F},
            {PlantKind::RootRosette,"根生型水草",PlantHabitat::FreshwaterOnly,.18F,.48F,.23F,
             .010F,.010F,.72F,.48F,.38F,.24F,.12F}
        }};
        return defs[static_cast<std::size_t>(kind)];
    }

    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] const std::array<PlantState,capacity>& snapshot() const noexcept { return plants_; }
    [[nodiscard]] const PlantDiagnostics& diagnostics() const noexcept { return diagnostics_; }

    // One deterministic 1/20 simulated-second update; all storage is bounded.
    void tick(PlantResources& resources) noexcept {
        resources.nutrients=unit(resources.nutrients);
        resources.debris=unit(resources.debris);
        if(++ticksInSecond_<ticksPerSecond)return;
        ticksInSecond_=0;
        const double nutrientsBefore=resources.nutrients;
        double uptakeThisSecond=0;
        constexpr float hourFraction=1.0F/3600.0F;
        const float light=unit(resources.light),flow=unit(resources.flow);
        for(std::size_t i=0;i<size_;++i) {
            auto& plant=plants_[i];
            const auto& def=definition(plant.kind);
            float shade=0;
            for(std::size_t j=0;j<size_;++j) {
                if(i==j) continue;
                const auto& other=plants_[j];
                const float dx=other.root.x-plant.root.x,dy=other.root.y-plant.root.y;
                if(dy<0 && dx*dx+dy*dy<def.spaceRadius*def.spaceRadius)
                    shade=std::max(shade,other.biomass*definition(other.kind).shadeFactor);
            }
            plant.lightExposure=unit(light*(1.0F-std::min(.72F,shade)));
            plant.flowLoad=unit(flow*def.flowSensitivity);
            const float lightFit=unit((plant.lightExposure-def.lightMinimum)/
                std::max(.01F,def.lightPreferred-def.lightMinimum));
            plant.nutrientAccess=resources.nutrients>1e-5F ? unit(resources.nutrients/.18F):0;
            const float space=unit((def.biomassCapacity-plant.biomass)/def.biomassCapacity);
            const float grossProduction=def.maxBiomassRatePerHour*hourFraction*plant.biomass*
                lightFit*plant.nutrientAccess*space*(1.0F-.30F*plant.flowLoad);
            const float respiration=plant.biomass*.001F*hourFraction;
            const float proposed=std::max(0.0F,grossProduction-respiration);
            const float nutrientNeed=proposed*def.nutrientPerHour/
                std::max(def.maxBiomassRatePerHour,1e-6F);
            const float requestedUptake=std::min({nutrientNeed,resources.nutrients,def.nutrientPerHour*hourFraction});
            const float nutrientsBeforePlant=resources.nutrients;
            resources.nutrients=unit(resources.nutrients-requestedUptake);
            const float uptake=nutrientsBeforePlant-resources.nutrients;
            diagnostics_.nutrientUptake+=uptake;
            uptakeThisSecond+=uptake;
            const float produced=nutrientNeed>1e-12F?proposed*(uptake/nutrientNeed):0;
            plant.biomass=std::min(def.biomassCapacity,plant.biomass+produced);
            plant.rootBiomass=plant.biomass*def.rootShare;
            plant.canopyBiomass=plant.biomass-plant.rootBiomass;
            plant.rootCondition=approach(plant.rootCondition,plant.nutrientAccess,.0004F);
            plant.canopyCondition=approach(plant.canopyCondition,plant.lightExposure,.0004F);
            const float stress=std::max(unit((def.lightMinimum-def.lightTolerance-plant.lightExposure)*1.3F),
                                        unit((.12F-plant.nutrientAccess)*2.0F));
            plant.health=unit(plant.health-(stress*.08F+plant.flowLoad*.006F)*hourFraction);
            const float senescence=std::min(plant.biomass,(stress*.004F)*hourFraction*plant.biomass);
            plant.biomass-=senescence;
            const float intoDebris=std::min(senescence*.8F,1.0F-resources.debris);
            resources.debris=unit(resources.debris+intoDebris);
            diagnostics_.biomassProduced+=produced;
            diagnostics_.biomassSenesced+=senescence;
            diagnostics_.debrisProduced+=intoDebris;
            const auto oldStage=plant.stage;
            plant.cause=plant.health<.60F?PlantCause::LowLight:
                (plant.nutrientAccess<.12F?PlantCause::LowNutrients:
                 (plant.biomass>=def.biomassCapacity*.995F?PlantCause::Capacity:
                  (plant.flowLoad>.7F?PlantCause::HighFlow:PlantCause::None)));
            plant.stage=plant.health<.25F?PlantStage::Declining:
                (stress>.05F?PlantStage::Stressed:
                 (plant.biomass<.12F?PlantStage::Establishing:
                  (plant.biomass>def.biomassCapacity*.94F?PlantStage::Stable:PlantStage::Growing)));
            if(plant.stage!=oldStage) ++plant.stageChanges;
        }
        diagnostics_.nutrientResidual+=double(nutrientsBefore)-resources.nutrients-uptakeThisSecond;
    }

    // Read-only route helper for the two Plan13 root-zone preview paths.
    [[nodiscard]] static Vec2 habitatPoint(PlantKind kind,unsigned node) noexcept {
        static constexpr Vec2 stem[]{{.45F,.862F},{.29F,.854F},{.14F,.85F}};
        static constexpr Vec2 rosette[]{{.68F,.883F},{.79F,.877F},{.885F,.856F}};
        return kind==PlantKind::StemCanopy?stem[node%3]:rosette[node%3];
    }

private:
    static float unit(float v) noexcept { return std::isfinite(v)?std::clamp(v,0.0F,1.0F):0.0F; }
    static float approach(float a,float b,float f) noexcept { return a+(b-a)*f; }
    void add(PlantKind kind,Vec2 root,float biomass) noexcept {
        if(size_>=capacity) return;
        auto& p=plants_[size_++]; p.kind=kind;p.root=root;p.biomass=biomass;
        p.rootBiomass=biomass*definition(kind).rootShare;
        p.canopyBiomass=biomass-p.rootBiomass;
        p.stage=PlantStage::Growing;
    }
    std::array<PlantState,capacity> plants_{};
    std::size_t size_{};
    std::uint8_t ticksInSecond_{};
    PlantDiagnostics diagnostics_{};
};
} // namespace cyberfish::eco
