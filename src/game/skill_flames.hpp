#pragma once

// The picture of the special skills (dw4/engine/special_skills.hpp): the
// rolling flame of Baby Flame and the light round Veemon Punch. Presentation
// only, every puff's place follows from the age of the cast alone.
#include "flame_puffs.hpp"

namespace dw4::engine {
class Engine;
}

namespace dw4::game {

class SkillFlames {
public:
    void add(const engine::Engine& engine, std::vector<engine::DrawItem>& items, const engine::FrameCamera& camera);
    int puffs() const { return shown_; } // in the last picture

private:
    FlamePuffs puffs_;
    int shown_{};
};

} // namespace dw4::game
