#include "dw4/engine/special_skills.hpp"

#include "dw4/engine/engine.hpp"
#include "dw4/pad.hpp"

#include <algorithm>
#include <string>

namespace dw4::engine::special {
namespace {
using ModelRam = ModelCtrlManager::ModelRam;

// One strike of a box at every enemy in it that this cast may hit now.
void strike(Engine& e, const ModelRam& player, SpecialState::Cast& cast, int kind, const Vec3f& middle, const Vec3f& half, int gap) {
    auto* models = e.get<ModelCtrlManager>();
    if (!models || !player.node) return;
    const auto& rams = models->rams();
    // (A hit script may add models to the list: the count and the names first.)
    const std::size_t count = rams.size();
    for (std::size_t i = 0; i < count; ++i) {
        const auto& ram = *rams[i];
        if (ram.category != "ENEMY" || !ram.generated || !ram.node) continue;
        const auto last = cast.struck.find(int(i));
        if (last != cast.struck.end() && (gap == 0 || cast.age - last->second < gap)) continue;
        Packet packet;
        packet.ints = {kind, player.index};
        packet.vectors = {Vec3f{middle.x - half.x, middle.y - half.y, middle.z - half.z}, Vec3f{middle.x + half.x, middle.y + half.y, middle.z + half.z}};
        packet.matrices.push_back(player.node->matrix);
        packet.strings.emplace_back(player.info_name);
        const std::string name = ram.info_name;
        e.messenger().send(e, "MODELCTRL", name, ram.index, "CHKBULLET", packet);
        if (!packet.bools.empty()) cast.struck[int(i)] = cast.age;
    }
}
} // namespace

Skill skill_of(std::string_view model) { return model == "p_agumon" ? baby_flame : model == "p_vmon" ? veemon_punch : none; }
const char* name_of(Skill skill) { return skill == baby_flame ? "Baby Flame" : skill == veemon_punch ? "Veemon Punch" : ""; }
bool allowed(const Engine& e) { return !e.online().enabled && !e.main_lobby(); }

Vec3f flame_at(const SpecialState::Cast& cast, float age) {
    const float share = std::clamp((age - float(kFlameFirst)) / float(kFlameLast - kFlameFirst), 0.0f, 1.0f);
    const float far = 9 + (kFlameReach - 21) * share;
    return {cast.from.x + cast.ahead.x * far, cast.from.y + 6, cast.from.z + cast.ahead.z * far};
}
float flame_width(float age) {
    return 5 + 9 * std::clamp((age - float(kFlameFirst)) / float(kFlameLast - kFlameFirst), 0.0f, 1.0f);
}

void charge(Engine& e, int slot, int kind) {
    if (slot < 0 || slot > 3 || is_kind(kind) || !allowed(e)) return;
    const auto* models = e.get<ModelCtrlManager>();
    const auto* player = models ? models->player(slot) : nullptr;
    if (!player || skill_of(player->info_name) == none) return;
    auto& gauge = e.special().gauge[std::size_t(slot)];
    gauge = std::min(kFull, gauge + kPerHit);
}

bool press(Engine& e, ModelRam& player) {
    const auto skill = skill_of(player.info_name);
    const auto slot = std::size_t(std::clamp(player.index, 0, 3));
    auto& state = e.special();
    if (skill == none || !allowed(e) || !player.node || player.hp <= 0 || state.gauge[slot] < kFull) return false;
    state.gauge[slot] = 0;
    auto& cast = state.casts[slot];
    cast = {};
    cast.skill = skill;
    const auto& m = player.node->matrix;
    cast.from = {m(3, 0), m(3, 1), m(3, 2)};
    cast.ahead = {m(2, 0), 0, m(2, 2)};
    const char* sequence = skill == baby_flame ? "SQ_WAZA" : "SQ_ATCK2";
    if (skill == baby_flame) {
        Packet pose; // (of the disc's own fire technique)
        pose.strings = {"SQ_WAZA", "fire5"};
        e.messenger().send(e, "MODELCTRL", player.info_name, player.index, "SETLABEL", pose);
    }
    Packet start;
    e.messenger().send(e, "MODELCTRL", player.info_name, player.index, sequence, start);
    e.log("special skill: player " + std::to_string(player.index + 1) + " " + name_of(skill));
    return true;
}

bool borrows(const Engine& e, const ModelRam& player) {
    return player.is_player && player.index >= 0 && player.index < 4 && e.special().casts[std::size_t(player.index)].skill == veemon_punch;
}

int damage(Engine& e, int weapon_damage, int kind, int enemy_record) {
    if (weapon_damage <= 0) return weapon_damage;
    if (kind == kPunchKind) return std::clamp(weapon_damage * 3 / 2, 1, 99999);
    // The flame: three times the weapon's hit, more or less by the enemy's
    // resistance to fire (none 4.5 times, the most 1.5 times).
    const auto* db = e.get<DatabaseManager>();
    const int resist = std::clamp(db ? db->number("enemy", enemy_record, "RES_FIRE").value_or(500) : 500, 0, 1000);
    return int(std::clamp<std::int64_t>(std::int64_t(weapon_damage) * 3 * (1500 - resist) / 1000, 1, 99999));
}

void update(Engine& e) {
    auto& state = e.special();
    auto* models = e.get<ModelCtrlManager>();
    if (!models || e.loading() || !e.stage_active() || !(e.system_step() > 0)) return;
    for (int slot = 0; slot < 4; ++slot) {
        auto& cast = state.casts[std::size_t(slot)];
        if (cast.skill == none) continue;
        const auto* seen = models->player(slot);
        auto* player = seen ? models->find(seen->info_name, slot) : nullptr;
        ++cast.age;
        const bool punch = cast.skill == veemon_punch;
        // A knocked down player's spin is over; a flame on its way is not.
        if (!player || !player->node || cast.age >= (punch ? kPunchEnd : kFlameEnd) || (punch && cast.age > 1 && player->seq_name != "SQ_ATCK2") ||
            (!punch && cast.age < kFlameFirst && player->seq_name != "SQ_WAZA")) {
            cast = {};
            continue;
        }
        // Nothing hurts or stuns him in his skill: a full gauge is not lost to a small blow.
        if (player->muteki >= 0 && (punch || player->seq_name == "SQ_WAZA")) player->muteki = std::max(player->muteki, 2.0f);
        if (punch) {
            if (cast.age < kPunchFirst || cast.age > kPunchLast) continue;
            const auto& m = player->node->matrix;
            strike(e, *player, cast, kPunchKind, {m(3, 0), m(3, 1) + 5, m(3, 2)}, {17, 8, 17}, kPunchGap);
        } else if (cast.age >= kFlameFirst && cast.age <= kFlameLast) {
            const float width = flame_width(float(cast.age));
            strike(e, *player, cast, kFlameKind, flame_at(cast, float(cast.age)), {width, 9, width}, 0);
        }
    }
}

} // namespace dw4::engine::special
