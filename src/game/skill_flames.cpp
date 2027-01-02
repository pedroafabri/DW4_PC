#include "skill_flames.hpp"

#include "dw4/engine/engine.hpp"
#include "dw4/engine/managers.hpp"
#include "dw4/engine/special_skills.hpp"

#include <algorithm>
#include <cmath>

namespace dw4::game {
namespace special = engine::special;
using engine::Vec3f;

void SkillFlames::add(const engine::Engine& engine, std::vector<engine::DrawItem>& items, const engine::FrameCamera& camera) {
    shown_ = 0;
    const auto& casts = engine.special().casts;
    if (std::none_of(casts.begin(), casts.end(), [](const auto& cast) { return cast.skill != special::none; })) return;
    const auto* models = engine.get<engine::ModelCtrlManager>();
    if (!models) return;
    puffs_.begin(camera);
    const engine::DrawItem* like = nullptr;
    for (int slot = 0; slot < 4; ++slot) {
        const auto& cast = casts[std::size_t(slot)];
        const auto* player = models->player(slot);
        if (cast.skill == special::none || !player || !player->node) continue;
        const auto own = std::find_if(items.begin(), items.end(), [&](const engine::DrawItem& item) { return item.owner == player->node; });
        if (own == items.end()) continue;
        like = &*own;
        const auto noise = [&](int seed) { return FlamePuffs::noise(seed + slot * 7919); };
        const Vec3f side{cast.ahead.z, 0, -cast.ahead.x};
        if (cast.skill == special::baby_flame) {
            // Puffs leave the mouth one after the other and roll ahead with the strike.
            constexpr int life = 30, each = 5;
            for (int born = special::kFlameFirst - 2; born <= std::min(cast.age, special::kFlameLast - 8); ++born)
                for (int n = 0; n < each; ++n) {
                    const int seed = born * 31 + n * 7;
                    const float t = (float(cast.age - born) + noise(seed)) / float(life);
                    if (t > 1) continue;
                    const float far = 4 + (special::kFlameReach - 8) * t * (0.82f + 0.3f * noise(seed + 1));
                    const float wide = (noise(seed + 2) - 0.5f) * (2 + 24 * t), high = 5.5f + (noise(seed + 3) - 0.4f) * 9 * t;
                    const Vec3f at = Vec3f{cast.from.x, cast.from.y + high, cast.from.z} + cast.ahead * far + side * wide;
                    const float light = t < 0.7f ? 1.0f : (1 - t) / 0.3f;
                    puffs_.flame(at, 1.8f + 8.5f * std::sqrt(t) * (0.7f + 0.6f * noise(seed + 4)), noise(seed + 5) * 6.28f + t * 2,
                                 1 - 0.9f * t + (noise(seed + 6) - 0.5f) * 0.5f, 0.85f * light);
                }
        } else {
            // Two fists' tails round him, white to blue.
            const auto& m = player->node->matrix;
            const float in = std::clamp(float(cast.age) / 8, 0.0f, 1.0f), out = std::clamp(float(special::kPunchEnd - cast.age) / 14, 0.0f, 1.0f);
            for (int arm = 0; arm < 2; ++arm)
                for (int k = 0; k < 20; ++k) {
                    const float back = float(k) / 20, angle = float(cast.age) * 0.62f + float(arm) * 3.1416f - back * 2.4f;
                    const float reach = 11.5f + 1.5f * noise(k + arm * 50);
                    const Vec3f at{m(3, 0) + std::sin(angle) * reach, m(3, 1) + 5.5f + 1.6f * std::sin(angle * 0.5f + float(arm)), m(3, 2) + std::cos(angle) * reach};
                    puffs_.puff(at, (4.2f - 2.6f * back) * (0.6f + 0.4f * in), angle, {0.55f + 0.45f * (1 - back), 0.78f + 0.2f * (1 - back), 1, (1 - back) * 0.8f * in * out});
                }
        }
    }
    if (!like) return;
    shown_ = puffs_.count();
    const engine::DrawItem copy = *like;
    puffs_.draw(copy, items);
}

} // namespace dw4::game
