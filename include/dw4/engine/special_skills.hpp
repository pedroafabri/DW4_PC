#pragma once

// This fork's special skills: each hit a player lands on an enemy fills a
// gauge; the special skill key (pad_button::skill) empties the full one for
// the Digimon's own attack. Agumon breathes his Baby Flame at the enemies
// ahead, V-mon spins with Veemon Punch and hits everyone around.
//
// Offline and on LAN, simulation only; the bar is game/hud_skill_bar.hpp's
// and the flame game/skill_flames.hpp's. The state is Engine::special().
#include "dw4/engine/engine.hpp"
#include "dw4/engine/managers.hpp"

#include <cstdint>
#include <string_view>

namespace dw4::engine {

namespace special {

enum Skill { none, baby_flame, veemon_punch };
inline constexpr int kFull = 100, kPerHit = 5;
// Bullet kinds, of the disc's group of special attacks (combat.cpp, PCSA).
inline constexpr int kFlameKind = 39900, kPunchKind = 39901;
inline constexpr bool is_kind(int kind) { return kind == kFlameKind || kind == kPunchKind; }
// The flame rolls ahead between these ages; the punches fall between those.
inline constexpr int kFlameFirst = 7, kFlameLast = 34, kFlameEnd = 64;
inline constexpr int kPunchFirst = 8, kPunchLast = 54, kPunchGap = 16, kPunchEnd = 66;
inline constexpr float kFlameReach = 62; // from Agumon's feet to the end of the flame

Skill skill_of(std::string_view model); // none: this Digimon has no skill yet
const char* name_of(Skill skill);
bool allowed(const Engine& engine); // not on online servers, not in a lobby
// The flame's middle at an age, and half its width.
Vec3f flame_at(const SpecialState::Cast& cast, float age);
float flame_width(float age);

// A hit of the player's own on an enemy fills the gauge.
void charge(Engine& engine, int slot, int kind);
// The key: true when the skill began.
bool press(Engine& engine, ModelCtrlManager::ModelRam& player);
// While the spin of a skill runs, the hitboxes of the sequence it borrows are none.
bool borrows(const Engine& engine, const ModelCtrlManager::ModelRam& player);
// The damage of a skill's hit from the weapon's (elements: the flame is fire).
int damage(Engine& engine, int weapon_damage, int kind, int enemy_record);
void update(Engine& engine);

} // namespace special
} // namespace dw4::engine
