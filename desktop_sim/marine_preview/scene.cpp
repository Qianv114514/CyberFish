#include "scene.hpp"
#include "cyberfish/ecosystem_save.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace m2 {
namespace fs = std::filesystem;

unsigned zoneIndex(std::string_view id) {
    for (unsigned i = 0; i < waters.size(); ++i) if (waters[i].id == id) return i;
    throw std::runtime_error("Unknown M2 habitat: " + std::string(id));
}

Navigator::Navigator(fs::path root) : root_(std::move(root)) {
    const auto directory = root_ / "preview" / registry::rootId;
    fs::create_directories(directory);
    lock_ = CreateFileW((directory / "session.lock").c_str(), GENERIC_READ | GENERIC_WRITE,
                        0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (lock_ == INVALID_HANDLE_VALUE) throw std::runtime_error("Preview root is busy or inaccessible");
}

Navigator::~Navigator() { CloseHandle(lock_); }

void Navigator::select(unsigned index) {
    if (scene_ && scene_->index == index) return;
    if (scene_) scene_->save();
    // A rejected target leaves the current session in place.
    auto next = std::make_unique<Scene>(root_, index);
    scene_ = std::move(next);
}

Scene::Scene(const fs::path& root, unsigned selected) : index(selected) {
    const auto* habitat = registry::findHabitat(water().id);
    if (!habitat) throw std::logic_error("Missing P1 habitat registration");
    file_ = root / habitat->stateDirectory / "session.m2";
    if (water().id == "jellyfish_habitat") jellies.emplace();
    if (fs::exists(file_)) {
        if (fs::file_size(file_) > 2048) throw std::runtime_error("Oversized preview checkpoint");
        std::ifstream in(file_, std::ios::binary);
        std::string header, version, id, extra;
        std::getline(in, header);
        std::istringstream fields(header);
        if (!(fields >> version >> id >> tick >> phase) || version != "M2v1" || id != water().id ||
            phase >= 1000000 || tick > std::numeric_limits<std::uint64_t>::max()/2 ||
            (fields >> extra)) throw std::runtime_error("Invalid or foreign preview checkpoint");
        if (jellies) {
            eco::SaveBytes data;
            in.read(reinterpret_cast<char*>(data.bytes.data()), data.bytes.size());
            data.size = static_cast<std::size_t>(in.gcount());
            if (data.size == data.bytes.size() && in.peek() != EOF) throw std::runtime_error("Oversized jelly payload");
            eco::SavedWorld saved;
            if (eco::decode(data.view(), saved) != eco::SaveError::None || saved.state.tick != tick ||
                saved.state.size != 3 || saved.state.worldId != jellies->world.snapshot().state().worldId)
                throw std::runtime_error("Invalid jelly world");
            for (unsigned i = 0; i < 3; ++i) {
                if (saved.state.organisms[i].species != eco::SpeciesId::Moon)
                    throw std::runtime_error("Unexpected jelly habitat species");
            }
            if (jellies->world.restore(saved.state) != eco::StateError::None)
                throw std::runtime_error("Cannot restore jelly world");
        } else if (in.peek() != EOF) throw std::runtime_error("Unexpected environment payload");
        dirty_ = false;
    }
    if (jellies) jellies->view.update(jellies->world.snapshot(), 0);
}

void Scene::advance(unsigned steps) {
    for (unsigned i = 0; i < steps; ++i) {
        ++tick;
        phase = (phase + water().current) % 1000000;
        if (jellies) {
            jellies->world.advance(eco::SimulationClock::step);
            jellies->view.update(jellies->world.snapshot(), 1);
        }
    }
    if (steps) dirty_ = true;
}

void Scene::save() {
    if (!dirty_) return;
    fs::create_directories(file_.parent_path());
    auto temp = file_;
    temp += L".tmp";
    eco::SaveBytes data;
    if (jellies && eco::encode({jellies->world.snapshot().state(), 1}, data) != eco::SaveError::None)
        throw std::runtime_error("Cannot encode jelly world");
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << "M2v1 " << water().id << ' ' << tick << ' ' << phase << '\n';
    out.write(reinterpret_cast<const char*>(data.bytes.data()), data.size);
    out.close();
    if (!out || !MoveFileExW(temp.c_str(), file_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Cannot replace preview checkpoint");
    dirty_ = false;
}

void Scene::trace(const char* event) const {
    std::cout << event << ' ' << water().id << ' ' << tick << ' ' << phase << ' '
              << (jellies ? jellies->view.actors().animals.size() : 0) << std::setprecision(9);
    if (jellies) {
        for (const auto& actor : jellies->view.actors().animals)
            std::cout << ' ' << actor.position.x << ',' << actor.position.y << ',' << actor.animation;
    }
    std::cout << '\n';
}

} // namespace m2
