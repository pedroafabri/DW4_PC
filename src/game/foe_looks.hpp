#pragma once

// How the enemies of the further dungeons look (dw4/engine/expeditions.hpp):
// - recoloured families of the disc: SnowGoburimon, Shamamon, Hyogamon,
//   Fugamon, Geremon and Akatorimon are the disc's textures in other hues;
// - SkullMammothmon: Mammothmon's mask in gold and his tusks, on a skeleton
//   made here that hangs between the bones of his pose;
// - Pagumon: made here from nothing - mesh, picture and motion. He stands on
//   a Goburimon of the simulation, whose steps and blows he acts out.
//
// Presentation only: it reads the simulation and changes the picture's list.
#include "dw4/engine/expeditions.hpp"
#include "dw4/engine/scene_graph.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace dw4::game {

class FoeLooks {
public:
    FoeLooks();
    // The picture Engine::render has just made.
    void replace(const engine::Engine& engine, std::vector<engine::DrawItem>& items, engine::ShadowFrame& shadow);
    // In the last picture.
    int recoloured() const { return recoloured_; }
    int pagumon() const { return pagumon_; }
    int skeletons() const { return skeletons_; }

    enum Shape { long_bone, vertebra, rib, foot, body, ear, kShapes };

private:
    static constexpr int kLooks = 8, kParts = 96;
    std::array<engine::GeometryData, kShapes> shapes_;
    engine::GeometryData mask_; // Mammothmon's head, without the rest of him
    // (Kept as long as the window: the renderer knows a picture by its place.)
    std::array<std::unique_ptr<engine::FormImage>, kLooks> images_;
    engine::FormImage face_;
    // One node for each part of each enemy, never moved (smooth motion).
    std::map<int, std::vector<std::unique_ptr<engine::Node>>> nodes_;
    struct Motion {
        std::uint64_t serial{};
        std::uint64_t since{};
    };
    std::map<int, Motion> motions_; // when the sequence of an enemy began
    int recoloured_{}, pagumon_{}, skeletons_{};

    const engine::FormImage* image(engine::expeditions::Look look, const engine::DrawItem& like);
    const engine::Node* node(int index, int part);
};

// A colour of the disc's texture in a look (0..255 each).
std::array<std::uint8_t, 3> foe_colour(engine::expeditions::Look look, std::array<std::uint8_t, 3> from);

} // namespace dw4::game
