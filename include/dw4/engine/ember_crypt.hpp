#pragma once

// This fork's second dungeon, the Ember Crypt: the east wing of Sand Labyrinth
// B2 (dng204b2), a passage with two waves and the round hall behind it. Agumon
// opens it from his list of quests (platinum_vault.hpp).
//
// ToyAgumon is a Goburimon of the disc (its walk, its body) that also throws
// Sukamon's fireball; both come from their own stages like the randomizer's
// guests. SkullGreymon is the disc's, with a breath of flames in place of the
// ring of fire round him. How the two look is game/monster_models.hpp's.
//
// Offline and on LAN. The visit's state is Engine::vault() with quest 1.
#include "dw4/engine/managers.hpp"
#include "dw4/engine/math.hpp"
#include "dw4/engine/platinum_vault.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dw4::engine {

class Engine;

namespace ember_crypt {

inline constexpr const char* kStage = "dng204b2";
inline constexpr const char* kTitle = "Ember Crypt";
inline constexpr int kQuest = 1;  // VaultState::quest
inline constexpr int kLevel = 20;    // every member's
inline constexpr int kEntry = 78; // the player point that means the crypt

inline constexpr int kSeenFlag = 301; // the story's: the floor's opening scene was seen

inline constexpr const char* kToyModel = "e_goburi";
inline constexpr const char* kBossModel = "e_skulgrey";
// Rows behind the disc's enemy table, by difficulty.
inline constexpr int kToy = 1020, kBoss = 1030;
inline constexpr bool is_toy(int record) { return record >= kToy && record < kToy + 3; }
inline constexpr bool is_boss(int record) { return record >= kBoss && record < kBoss + 3; }

// The breath, in steps from the start of his SQ_ATCK2, and its flames in his
// own space (x to his left, z ahead).
inline constexpr int kBreathFirst = 36, kBreathLast = 150;
inline constexpr Vec3f kMouth{0, 17, 19};
inline constexpr float kBreathReach = 62;
float breath_turn(int clock); // radians, to his left
// The running breath's step, 0 for none.
int breath(const Engine& engine);

bool active(const Engine& engine);
std::optional<platinum_vault::Cell> enemy_cell(int row, std::string_view column);
// The families the floor lacks, by the stage they come from.
const std::map<std::string, std::vector<std::string>>& donors();
std::optional<Mat4> entry_matrix(int player);

void place(Engine& engine);                           // after the floor's start.lua
bool script(Engine& engine, std::string_view name);   // true when `name` was the crypt's
bool takes_sequence(Engine& engine, std::string_view model, int index, std::string_view sequence);
// False for an effect of an ACTION the crypt leaves out.
bool wants_effect(const Engine& engine, const ModelCtrlManager::ModelRam& ram, std::string_view effect);
void update(Engine& engine);
std::optional<platinum_vault::Wave> wave(const Engine& engine, std::string_view generator, int players);
std::vector<Vec3f> places(const Engine& engine, std::string_view generator); // empty: the generator's own

} // namespace ember_crypt
} // namespace dw4::engine
