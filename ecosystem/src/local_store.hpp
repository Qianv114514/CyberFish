#pragma once
#include "cyberfish/ecosystem_save.hpp"
#include "observation_store.hpp"

#include <filesystem>
#include <windows.h>

namespace cyberfish::eco {
struct LoadOutcome {
    SaveError status{SaveError::Missing};
    SaveError primaryIssue{SaveError::Missing};
    bool recovered{};
};

class LocalStore {
public:
    explicit LocalStore(std::filesystem::path path,HabitatType habitat);
    ~LocalStore();
    LocalStore(const LocalStore&)=delete;
    LocalStore& operator=(const LocalStore&)=delete;
    [[nodiscard]] LoadOutcome load(SavedWorld& record) const;
    [[nodiscard]] SaveError save(const EcosystemState& state,std::uint64_t* generation=nullptr) const;
    [[nodiscard]] SaveError loadObservations(const SavedWorld& core,Monitor& monitor,std::uint8_t& page) const;
    [[nodiscard]] SaveError saveObservations(const SavedWorld& core,const Monitor& monitor,std::uint8_t page) const;
private:
    [[nodiscard]] std::filesystem::path observationsPath(std::uint64_t generation) const;
    std::filesystem::path primary_, backup_;
    HabitatType habitat_;
    HANDLE lock_{INVALID_HANDLE_VALUE};
};
} // namespace cyberfish::eco
