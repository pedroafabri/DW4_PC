#pragma once

// Glowing puffs that face the camera, drawn as one item over the world:
// SkullGreymon's breath (monster_models.hpp) and the special skills
// (skill_flames.hpp). Presentation only.
#include "dw4/engine/scene_graph.hpp"

#include <vector>

namespace dw4::game {

class FlamePuffs {
public:
    FlamePuffs();
    // A new picture: no puff yet.
    void begin(const engine::FrameCamera& camera);
    // `heat` 1 white-hot .. 0 dark red; `light` how much it covers, 0..1.
    void flame(const engine::Vec3f& at, float size, float spin, float heat, float light);
    void puff(const engine::Vec3f& at, float size, float spin, const engine::Vec4f& colour);
    // Behind everything of the world, before the panels. `like`: an item of
    // the world with an owner. False without a puff.
    bool draw(const engine::DrawItem& like, std::vector<engine::DrawItem>& items);
    int count() const { return int(mesh_.positions.size() / 4); }

    // 0..1, the same for the same seed.
    static float noise(int seed);

private:
    engine::GeometryData mesh_;
    engine::FormImage glow_;
    engine::Vec3f right_{}, up_{};
};

} // namespace dw4::game
