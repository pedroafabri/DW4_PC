#pragma once

// This fork's further dungeons, a table of whole floors of the disc: Pagumon
// Burrow (level 5), Crimson Roost (15), Twin Horn Hold (25) and Bone Glacier
// (30). Agumon opens them from his list of quests (platinum_vault.hpp).
//
// A floor keeps its doors, buttons, chests and the item lists of its waves;
// the enemies of every wave, the boss, the words and the light are the
// dungeon's own. All enemies move like a family of the disc; their colours,
// Pagumon's body and SkullMammothmon's bones are game/foe_looks.hpp's.
//
// Offline and on LAN. The visit's state is Engine::vault(), quests from
// kFirstQuest on: `calls` whether the boss called for help, `wins` as in the
// vault.
#include "dw4/engine/managers.hpp"
#include "dw4/engine/math.hpp"
#include "dw4/engine/platinum_vault.hpp"

#include <array>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dw4::engine {

class Engine;

namespace expeditions {

inline constexpr int kFirstQuest = 2; // VaultState::quest of the table's first line
inline constexpr int kFirstEntry = 79; // the player points that mean them, in the same order
inline constexpr int kSceneFlag = 300; // the story's: Humid Cave B2's opening scene was seen
inline constexpr int kGuardFlag = 303; // the story's: Mecha Nest B3's Raremon was introduced

// How an enemy looks (presentation only).
enum class Look { pagumon, shamamon, geremon, akatorimon, snow_goburimon, hyogamon, fugamon, skull_mammothmon };

// A kind of enemy, one row behind the disc's table for each difficulty.
struct Foe {
    const char* name;
    const char* family; // the disc's model it moves as
    Look look;
    float size;
    bool boss;
    std::array<int, 3> base; // the disc's rows for every other column
    std::array<int, 3> hp, exp, strength, defense, wisdom, spirit, speed, fire, ice, thunder, dark;
};
inline constexpr int kFirstRecord = 1100;
int record_of(int foe, int difficulty);
const Foe* foe(int record); // null: none of these
std::span<const Foe> foes();

struct Wave {
    const char* generator;
    std::vector<int> foes; // by the place they stand on, in turn
    int total, more, together; // `more` for each further player
    std::vector<Vec3f> places{}; // empty: the generator's own
};
struct Expedition {
    const char* title;
    int level;
    const char* stage;
    const char* story;
    const char* goal;
    std::vector<Wave> waves; // the last one is the boss
    const char* boss_mat;    // the floor's script of the boss room, and the one after its generator
    const char* boss_script;
    int beaten; // the floor's flag of a beaten boss
    const char* song;
    const char* door; // the model of the doors, the one shut in the fight and the one behind
    int shut, behind;
    std::array<const char*, 4> stand; // the players in both scenes
    Vec3f middle;                     // of the hall
    std::array<const char*, 4> words; // name, kind, attack, a line about him
    const char* meter; // "11" of i_bosshp11, null: none (two bosses)
    int helpers;       // the foe called at half his HP, -1 none
    bool throws;       // Sukamon's fireball, now and then
    const char* light1;
    const char* light2;
    std::map<std::string, std::vector<std::string>> donors; // the families the floor lacks, by the stage they come from
};
std::span<const Expedition> all();

const Expedition* current(const Engine& engine); // null: the visit is none of these
int quest_at(const Engine& engine, std::string_view stage, int point); // its quest, 0 none
inline constexpr bool is_entry(int point) { return point >= kFirstEntry && point < kFirstEntry + 4; }

std::optional<platinum_vault::Cell> enemy_cell(int row, std::string_view column);
std::optional<platinum_vault::Wave> wave(const Engine& engine, std::string_view generator, int players);
std::vector<Vec3f> places(const Engine& engine, std::string_view generator);
// The record of the enemy on a generator's n-th place; `record` where the wave has one kind only.
int record_at(const Engine& engine, std::string_view generator, std::size_t place, int record);
void place(Engine& engine);                         // after the floor's start.lua
bool script(Engine& engine, std::string_view name); // true when `name` was the dungeon's
bool takes_sequence(Engine& engine, std::string_view model, int index, std::string_view sequence);
float scale(const ModelCtrlManager::ModelRam& ram);
void update(Engine& engine);

} // namespace expeditions
} // namespace dw4::engine
