#pragma once
#include "cyberfish/math.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace cyberfish::eco {
inline constexpr std::uint16_t schemaVersion = 1;
inline constexpr std::size_t maxOrganisms = 12;
inline constexpr unsigned ticksPerSecond = 20;

enum class HabitatType : std::uint8_t { Freshwater=1, Marine };
enum class Profile : std::uint8_t { Desktop, Embedded };
enum class SpeciesId : std::uint8_t { Tetra=1, Guppy, Clownfish, BlueDream, RiverSnail, Moon };
enum class Diet : std::uint8_t { Omnivore, Grazer, Filter };
enum class Behavior : std::uint8_t { Move, Forage, Rest, Shelter, Startled, Drift };
enum class FoodType : std::uint8_t { Pellets, Plankton };
enum class CommandKind : std::uint8_t { Feed, Light, Flow, WaterChange, Pause, Speed, FeedPreference };

struct SpeciesDefinition {
    SpeciesId id;
    const char* name;
    HabitatType habitat;
    Diet diet;
    float cruise, preferredLight, preferredTemperature, lowOxygen;
    const char* desktopArt;
    const char* embeddedArt;
    const char* assetCredit;
    std::uint16_t artRevision;
};
struct HabitatProfile {
    HabitatType type;
    float daySeconds, clarity, oxygen, temperature;
    Vec2 flow;
    float biofilm, nutrients;
};
[[nodiscard]] const HabitatProfile* habitatProfile(HabitatType type) noexcept;
[[nodiscard]] const SpeciesDefinition* definition(SpeciesId id) noexcept;
[[nodiscard]] bool canInhabit(SpeciesId id, HabitatType type) noexcept;

struct EnvironmentState {
    float phase{.25F}, light{1};
    Vec2 flow{};
    float clarity{}, oxygen{}, temperature{};
};
struct FeedPool { float amount{}; Vec2 center{.5F,.18F}; };
struct ResourcePools {
    std::array<FeedPool,2> feed{};
    float biofilm{}, debris{}, nutrients{};
};
enum class ResourcePool : std::uint8_t { Pellets, Plankton, Biofilm, Debris, Nutrients, Outside };
inline constexpr std::size_t resourceCount=static_cast<std::size_t>(ResourcePool::Outside);
inline constexpr std::size_t ledgerCount=resourceCount+1;
// Optional host diagnostics. Neither the ledger nor its lifetime is part of the save format.
struct ResourceLedger {
    std::array<std::array<double,ledgerCount>,ledgerCount> transfers{};
    std::array<double,resourceCount> rounding{};
    std::array<double,resourceCount> maintenanceOut{};
    std::array<double,2> rejectedFeed{};
    double maintenanceNutrientsIn{}, habitatNutrientsIn{}, habitatNutrientsOut{};
    [[nodiscard]] double net(ResourcePool pool) const noexcept;
};
[[nodiscard]] float amount(const ResourcePools& pools,ResourcePool pool) noexcept;
struct OrganismState {
    std::uint32_t id{};
    SpeciesId species{};
    std::uint16_t artRevision{};
    Behavior behavior{Behavior::Move};
    Vec2 position{}, velocity{};
    float energy{.75F}, hunger{.32F}, health{1}, behaviorSeconds{}, phase{};
    std::uint8_t group{};
};
struct Settings {
    float lightLevel{1}, targetPhase{-1};
    Vec2 targetFlow{};
    float pendingWaterChange{}, speed{1};
    bool paused{};
    FoodType food{FoodType::Pellets};
    float amount{.24F};
};
struct InteractionCommand {
    CommandKind kind{CommandKind::Feed};
    FoodType food{FoodType::Pellets};
    Vec2 point{};
    float value{}, phase{-1};
};
struct CommandRecord {
    std::uint64_t sequence{}, tick{};
    InteractionCommand command{};
};
struct EcosystemState {
    std::uint64_t worldId{};
    HabitatType habitat{};
    Profile profile{};
    std::uint64_t tick{}, seed{}, rng{};
    EnvironmentState environment{};
    ResourcePools resources{};
    std::array<OrganismState,maxOrganisms> organisms{};
    std::uint8_t size{};
    Settings settings{};
    CommandRecord lastCommand{};
    std::uint64_t lastSavedAt{};
};
enum class StateError { None, Invalid, IncompatibleSpecies, UnknownSpecies, MissingResource };
[[nodiscard]] bool validCommand(const InteractionCommand& command) noexcept;
[[nodiscard]] StateError validate(const EcosystemState& state) noexcept;

class SimulationClock {
public:
    static constexpr double step=1.0/ticksPerSecond;
    static constexpr unsigned maxSteps=20;
    unsigned consume(double elapsed, float speed) noexcept;
    [[nodiscard]] float fraction() const noexcept { return static_cast<float>(remainder_/step); }
    void clear() noexcept { remainder_=0; }
private:
    double remainder_{};
};
class WorldSnapshot {
public:
    explicit WorldSnapshot(const EcosystemState& state) noexcept : state_(state) {}
    [[nodiscard]] const EcosystemState& state() const & noexcept { return state_; }
    [[nodiscard]] EcosystemState state() const && noexcept { return state_; }
private:
    EcosystemState state_;
};
struct NutrientCycle;
class Ecosystem {
    friend class LivingTank;
public:
    explicit Ecosystem(HabitatType habitat, Profile profile=Profile::Desktop,
                       std::uint64_t seed=0xC0FFEEULL) noexcept;
    [[nodiscard]] WorldSnapshot snapshot() const noexcept { return WorldSnapshot(state_); }
    [[nodiscard]] float renderFraction() const noexcept { return state_.settings.paused ? 1.F:clock_.fraction(); }
    unsigned advance(double elapsed,ResourceLedger* audit=nullptr) noexcept;
    [[nodiscard]] bool apply(InteractionCommand command,ResourceLedger* audit=nullptr) noexcept;
    [[nodiscard]] bool replay(const CommandRecord& record) noexcept;
    [[nodiscard]] StateError restore(const EcosystemState& state) noexcept;
private:
    void updateEnvironment(float exchanged) noexcept;
    float updateResources(ResourceLedger* audit) noexcept;
    void updateOrganisms(ResourceLedger* audit,NutrientCycle* closed=nullptr) noexcept;
    void add(SpeciesId species, Vec2 position) noexcept;
    float randomUnit() noexcept;
    EcosystemState state_{};
    SimulationClock clock_;
};
} // namespace cyberfish::eco
