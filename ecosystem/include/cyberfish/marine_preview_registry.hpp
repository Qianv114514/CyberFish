#pragma once

#include <array>
#include <string_view>

namespace cyberfish::eco::marine_preview {

inline constexpr std::string_view rootId = "marine_m2";

struct Habitat {
    std::string_view id;
    std::string_view parentId;
    std::string_view stateDirectory; // Relative to a dedicated preview save root.
    std::string_view environmentKey;
};

inline constexpr std::array<Habitat, 4> habitats{{
    {"reef_tropical", rootId, "preview/marine_m2/reef_tropical", "tropical_reef"},
    {"open_pacific", rootId, "preview/marine_m2/open_pacific", "pacific_pelagic"},
    {"benthic_indopacific", rootId, "preview/marine_m2/benthic_indopacific", "indo_pacific_benthic"},
    {"jellyfish_habitat", rootId, "preview/marine_m2/jellyfish_habitat", "jellyfish_display"}
}};

// Candidate review status never grants a legacy SpeciesId or a default spawn.
enum class Status { PreviewNotIntegrated, ExistingBaseline };

struct Species {
    std::string_view id;
    std::string_view habitatId;
    std::string_view resourcePath; // Repository-relative reference only.
    std::string_view behavior;
    std::string_view animation;
    Status status;
};

inline constexpr std::array<Species, 8> species{{
    {"ocellaris_clownfish", "reef_tropical", "artifacts/plan09_20261203/animals/clownfish/model.glb",
     "host_area_patrol", "body_turn", Status::PreviewNotIntegrated},
    {"sea_anemone", "reef_tropical", "artifacts/plan09_20261203/animals/anemone/model.glb",
     "anchored_flow_response", "offset_tentacle_sway", Status::PreviewNotIntegrated},
    {"chromis_school", "reef_tropical", "artifacts/plan09_20261203/animals/chromis/model.glb",
     "local_school", "bank_and_turn", Status::PreviewNotIntegrated},
    {"pacific_sardine", "open_pacific", "artifacts/plan09_20261203/animals/sardine/model.glb",
     "pelagic_school", "school_compress_turn", Status::PreviewNotIntegrated},
    {"manta_ray", "open_pacific", "artifacts/plan09_20261203/animals/manta/model.glb",
     "inertial_glide", "pectoral_undulation", Status::PreviewNotIntegrated},
    {"hermit_crab", "benthic_indopacific", "artifacts/plan09_20261203/animals/hermit/model.glb",
     "bottom_explore", "leg_gait_and_shell", Status::PreviewNotIntegrated},
    {"blue_sea_star", "benthic_indopacific", "artifacts/plan09_20261203/animals/sea_star/model.glb",
     "substrate_crawl", "arm_variation", Status::PreviewNotIntegrated},
    {"moon_jelly", "jellyfish_habitat", "assets/habitats/moon.png",
     "pulse_drift", "bell_and_tentacles", Status::ExistingBaseline}
}};

[[nodiscard]] constexpr const Habitat* findHabitat(std::string_view id) noexcept {
    for (const auto& habitat : habitats) {
        if (habitat.id == id) return &habitat;
    }
    return nullptr;
}

[[nodiscard]] constexpr const Species* findSpecies(std::string_view id) noexcept {
    for (const auto& entry : species) {
        if (entry.id == id) return &entry;
    }
    return nullptr;
}

} // namespace cyberfish::eco::marine_preview
