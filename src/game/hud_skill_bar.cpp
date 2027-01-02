#include "hud_skill_bar.hpp"

#include "dw4/engine/engine.hpp"
#include "dw4/engine/managers.hpp"
#include "dw4/engine/special_skills.hpp"

#include <algorithm>
#include <cmath>

namespace dw4::game {

std::array<SkillBarPart, 6> skill_bar_parts(float share, float pulse) {
    constexpr PanelBox in{43, 2, 103, 6}, out{42, 1, 104, 7}; // left, bottom, right, top
    share = std::clamp(share, 0.0f, 1.0f);
    const bool full = share >= 1.0f;
    const engine::Vec4f edge = full ? engine::Vec4f{1, 0.95f, 0.75f, 1} : engine::Vec4f{0.85f, 0.88f, 0.89f, 1};
    const engine::Vec4f fill = full ? engine::Vec4f{1, 0.55f + 0.4f * pulse, 0.15f + 0.6f * pulse, 1} : engine::Vec4f{0.93f, 0.42f, 0.16f, 1};
    const float mark = in.left + (in.right - in.left) * share;
    return {{{{out.left, in.top, out.right, out.top}, edge},
             {{out.left, out.bottom, out.right, in.bottom}, edge},
             {{out.left, in.bottom, in.left, in.top}, edge},
             {{in.right, in.bottom, out.right, in.top}, edge},
             {{in.left, in.bottom, mark, in.top}, fill},
             {{mark, in.bottom, in.right, in.top}, {0, 0, 0, 0.6f}}}};
}

void SkillBarHud::collect(const HudContext& hud, std::vector<HudInsert>& inserts) {
    shown_ = 0;
    if (!engine::special::allowed(hud.engine)) return;
    const auto* models = hud.engine.get<engine::ModelCtrlManager>();
    const auto* numbers = hud.engine.get<engine::NumberCtrlManager>();
    if (!models || !numbers) return;
    for (int slot = 0; slot < 4; ++slot) {
        const auto* model = models->player(slot);
        if (!model || model->panel_open || engine::special::skill_of(model->info_name) == engine::special::none) continue;
        const engine::Node* node = numbers->geometry_node("hpnm", slot);
        const engine::DrawItem* anchor = drawn_item(hud.items, node);
        if (!anchor) continue;
        const float share = float(hud.engine.special().gauge[std::size_t(slot)]) / float(engine::special::kFull);
        const float pulse = float(0.5 + 0.5 * std::sin(hud.now * 7));
        std::uint64_t part_number = 0x534B494C4C303000ull; // ("SKILL00": the bar's own placements)
        for (const auto& part : skill_bar_parts(share, pulse)) {
            ++part_number;
            if (!part.empty()) inserts.push_back({node, panel_rect(*anchor, part.box, part.colour, part_number)});
        }
        ++shown_;
    }
}

} // namespace dw4::game
