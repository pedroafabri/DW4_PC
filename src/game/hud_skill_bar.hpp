#pragma once

// The special skill's bar beside the portrait ring, above the place of the
// charge bar: how full the gauge is, and at full a bright bar that pulses.
// One for each player whose Digimon has a skill (special_skills.hpp).
//
// Presentation only (hud_insert.hpp).
#include "hud_insert.hpp"
#include "hud_panel_items.hpp"

#include <array>
#include <vector>

namespace dw4::game {

struct SkillBarPart {
    PanelBox box;
    engine::Vec4f colour;
    bool empty() const { return !(box.right > box.left && box.top > box.bottom); }
};
// The frame's four sides, the full part and the rest, in the panel's space
// (hud_charge_bar.hpp). `share` 0..1; `pulse` 0..1 only counts at full.
std::array<SkillBarPart, 6> skill_bar_parts(float share, float pulse);

class SkillBarHud {
public:
    void collect(const HudContext& hud, std::vector<HudInsert>& inserts);
    int shown() const { return shown_; } // bars in the last picture

private:
    int shown_{};
};

} // namespace dw4::game
