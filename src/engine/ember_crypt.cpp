#include "dw4/engine/ember_crypt.hpp"

#include "own_dungeon.hpp"
#include "dw4/sim_math.hpp"

#include <array>
#include <cmath>

namespace dw4::engine::ember_crypt {
namespace {
using keeper::living;
using own_dungeon::anybody_lives;
using own_dungeon::command;
using own_dungeon::difficulty;

// VaultState in the crypt: `calls` counts the waves begun, `flinch_hp` is the
// breath's clock, `wins` as in the vault.
constexpr const char* kWaves[] = {"GENE-12", "GENE-11"};
constexpr const char* kBossGenerator = "GENE-13";
constexpr int kBeaten = 140, kWavesDone = 139; // the floor's flags, the visit's own values

struct Row {
    std::string_view column;
    std::array<int, 3> toy, boss;
};
// Goburimon's and SkullGreymon's rows of the disc by difficulty.
constexpr std::array<int, 3> kToyBase{2, 7, 11}, kBossBase{187, 190, 193};
constexpr Row kRows[] = {
    {"HPMAX", {230, 1350, 5000}, {1600, 6000, 21000}},
    {"EXP", {60, 280, 760}, {800, 3400, 9000}},
    {"TSUYOSA", {72, 2000, 22900}, {185, 4700, 24700}},
    {"MAMORI", {94, 136, 194}, {98, 148, 204}},
    {"KASHIKOSA", {50, 1400, 16000}, {260, 4600, 24000}},
    {"SEISHIN", {88, 160, 236}, {155, 230, 305}},
    {"SUBAYASA", {180, 400, 690}, {220, 450, 730}},
    // Plastic melts, bones that breathe fire do not; both dislike the cold.
    {"RES_FIRE", {350, 400, 450}, {850, 900, 950}},
    {"RES_ICE", {300, 350, 400}, {150, 200, 250}},
};

constexpr const char* kFireball = "x_005eblst01a"; // Sukamon's
constexpr const char* kFireRing = "x_015eblst01b"; // SkullGreymon's
constexpr const char* kGlow = "y_015eblst01a";     // the light round him with it: here only the warning before the breath
constexpr std::int32_t kFlameKind = 70032;         // the ring's attack: fire, on wisdom
constexpr float kThrowReach = 130;

Vec3f position(const ModelCtrlManager::ModelRam& ram) { return {ram.node->matrix(3, 0), ram.node->matrix(3, 1), ram.node->matrix(3, 2)}; }

void start(Engine& e, const char* generator) {
    Packet p;
    p.strings.emplace_back(generator);
    e.messenger().send(e, "GENERATER", std::nullopt, -1, "START", p);
}
bool beaten(const Engine& e, std::string_view generator) {
    const auto* generators = e.get<GeneraterManager>();
    if (!generators) return false;
    const auto all = generators->cleared();
    return std::any_of(all.begin(), all.end(), [&](const auto& one) { return one.first == generator && one.second; });
}
void hall_door(Engine& e, bool open) {
    command(e, "MODELCTRL", "g_d2door", 14, open ? "SQ_SWON" : "SQ_SWOF");
    command(e, "HITLANDMODEL", "doorwall15", 0, open ? "OFFHIT" : "ONHIT");
}
void positions(keeper::Talk& t) {
    static constexpr const char* places[4] = {"V<450,10,470>/V<0,90,0>", "V<450,10,450>/V<0,90,0>", "V<460,10,490>/V<0,90,0>", "V<460,10,430>/V<0,90,0>"};
    for (int slot = 0; slot < 4; ++slot) t.set("PLAYER", std::nullopt, slot, "MOVETRANS", places[slot]);
}

// The floor's matg12.lua with the crypt's own words.
void meet(Engine& e) {
    keeper::Talk t{kBossModel, 0, 0};
    command(e, "PLAYER", std::nullopt, -1, "OFCTRL");
    t.set("SOUND", std::nullopt, -1, "VOLUMECTL2", "DG_CAVE2/F<1.0>/F<0.0>/F<30>");
    t.set("SOUND", std::nullopt, -1, "BGMSTOP", "DG_CAVE2", 31);
    t.set("SOUND", std::nullopt, -1, "PLAYatPAUSE", "BT_SBOSS", 32);
    t.until_true("SOUND", "", -1, "ISREADY", "BT_SBOSS");
    t.work->records.back().name.reset();
    t.set("CAMERA", std::nullopt, -1, "SETDEMOCAMERA", "sbossbefore");
    t.until_true("CAMERA", "", -1, "ISDEMOCAMERA");
    t.work->records.back().name.reset();
    positions(t);
    t.set("HITLANDMODEL", "doorwall15", 0, "ONHIT");
    t.set("MODELCTRL", "g_d2door", 14, "SQ_SWOF");
    t.set("SOUND", std::nullopt, -1, "PAUSEOFF", "BT_SBOSS", 60);
    t.set("GENERATER", std::nullopt, -1, "START", kBossGenerator, 90);
    t.until_true("MODELCTRL", kBossModel, -1, "ISRUN");
    t.set("ENEMY", kBossModel, -1, "OFCTRL");
    own_dungeon::introduce(t, {"SkullGreymon", "Keeper of the Embers", "Ember Breath", "Stay out of the flames and\nstrike from the side."});
    t.set("LAYERCTL", std::nullopt, -1, "SWITCH", "WN00/SET");
    t.set("LAYERCTL", std::nullopt, -1, "SWITCH", "WN01/SET");
    t.set("CAMERA", std::nullopt, -1, "SETBOXCAMERA");
    t.set("ENEMY", kBossModel, -1, "ONCTRL", std::nullopt, 20);
    t.set("MODELCTRL", "i_bosshp12", 0, "GENERATE", "V<0,205,0>/SQ_OPEN", 20);
    t.set("METERCTRL", "bshp12", 0, "SETMODELHP", std::string(kBossModel) + "/I<0>", 30);
    t.set("PLAYER", std::nullopt, -1, "ONCTRL", std::nullopt, 20);
    e.demo().start(std::move(t.work));
}

// The floor's ded_e_skulgrey.lua, and the reward.
void falls(Engine& e) {
    auto& state = e.vault();
    if (living(e, "i_bosshp12", 0)) command(e, "MODELCTRL", "i_bosshp12", 0, "SQ_CLOSE");
    if (!anybody_lives(e) || state.wins++ != 0) return;
    const auto told = own_dungeon::hand_out(e);
    keeper::Talk t{kBossModel, 0, 0};
    command(e, "MODELCTRL", std::nullopt, -1, "OFCTRL");
    t.set("CAMERA", std::nullopt, -1, "SETDEMOCAMERA", "sbossafter");
    t.until_true("CAMERA", "", -1, "ISDEMOCAMERA");
    t.work->records.back().name.reset();
    t.set("MODELCTRL", kBossModel, 0, "MOVETRANS", "V<520,10,460>/V<0,-90,0>");
    positions(t);
    t.set("SOUND", std::nullopt, -1, "PLAY", "BT_WIN03", 200);
    t.set("PLAYER", std::nullopt, -1, "SQ_ENJOY", std::nullopt, 240);
    for (const auto& [door, wall] : {std::pair{14, "doorwall15"}, std::pair{15, "doorwall16"}}) {
        t.set("MODELCTRL", "g_d2door", door, "SQ_SWON", std::nullopt, 370);
        t.set("HITLANDMODEL", wall, 0, "OFFHIT", std::nullopt, 385);
    }
    t.while_true("CAMERA", "", -1, "ISDEMOCAMERA");
    t.work->records.back().name.reset();
    t.set("CAMERA", std::nullopt, -1, "SETBOXCAMERA");
    t.set("MODELCTRL", std::nullopt, -1, "ONCTRL");
    t.set("SOUND", std::nullopt, -1, "PLAY", "DG_CAVE2", 60);
    e.demo().start(std::move(t.work));
    for (std::size_t i = 0; i < told.size(); ++i) e.port_event({PortEvent::Kind::vault_reward, int(i), 0, 0, told[i]});
    e.flags()[kBeaten] = 1;
}

// Sukamon's fireball out of a toy's mouth, now and then, at a player ahead.
void throw_fire(Engine& e, ModelCtrlManager& models, ModelCtrlManager::ModelRam& toy) {
    if ((e.frame() + std::uint64_t(toy.index) * 37) % 105 != 0) return;
    if (toy.hp <= 0 || !toy.control_enabled || (toy.seq_name != "SQ_WAIT" && toy.seq_name != "SQ_WALK")) return;
    const auto at = position(toy);
    const auto& m = toy.node->matrix;
    bool seen = false;
    for (int slot = 0; slot < 4 && !seen; ++slot) {
        const auto* player = models.player(slot);
        if (!player || !player->node || player->hp <= 0) continue;
        const auto to = position(*player) - at;
        const float far = std::sqrt(to.x * to.x + to.z * to.z);
        seen = far < kThrowReach && to.x * m(2, 0) + to.z * m(2, 2) > 0.9f * far;
    }
    if (!seen) return;
    Packet p;
    e.messenger().send(e, "MODELCTRL", toy.info_name, toy.index, "SQ_ATCK1", p);
    ModelCtrlManager::ModelRam::Effect fire;
    fire.model = kFireball;
    fire.sequence = "SQ_BLST";
    fire.offset = {0, 7, 5};
    fire.delay = 14;
    toy.effects.push_back(fire);
}

void breathe(Engine& e, ModelCtrlManager::ModelRam& boss) {
    auto& clock = e.vault().flinch_hp;
    if (boss.seq_name != "SQ_ATCK2" || boss.hp <= 0) {
        clock = 0;
        return;
    }
    ++clock;
    if (clock < kBreathFirst || clock > kBreathLast || (clock - kBreathFirst) % 10 != 0) return;
    // Three boxes along the flames, down to the floor. A hit player is safe
    // for a moment (the game's own rule), so this is no hit at every step.
    const float turn = breath_turn(clock);
    for (int i = 0; i < 3; ++i) {
        const float far = 10 + kBreathReach * (float(i) + 0.5f) / 3, wide = 14 + 4 * float(i);
        ModelCtrlManager::ModelRam::Hitbox box;
        box.kind = kFlameKind;
        box.end = 6;
        box.offset = {dw4::sim::sin(turn) * far, 9, kMouth.z - 10 + dw4::sim::cos(turn) * far};
        box.size = {wide, 18, wide};
        boss.hitboxes.push_back(box);
    }
}

} // namespace

bool active(const Engine& e) { return e.vault().active && e.vault().quest == kQuest; }
int breath(const Engine& e) { return active(e) ? e.vault().flinch_hp : 0; }
float breath_turn(int clock) { return 0.42f * dw4::sim::sin(float(clock - kBreathFirst) * 0.065f); }

std::optional<platinum_vault::Cell> enemy_cell(int row, std::string_view column) {
    if (!is_toy(row) && !is_boss(row)) return std::nullopt;
    const auto at = std::size_t(is_boss(row) ? row - kBoss : row - kToy);
    const int base = is_boss(row) ? kBossBase[at] : kToyBase[at];
    for (const auto& cell : kRows)
        if (cell.column == column) return platinum_vault::Cell{base, is_boss(row) ? cell.boss[at] : cell.toy[at]};
    return platinum_vault::Cell{base, std::nullopt};
}

const std::map<std::string, std::vector<std::string>>& donors() {
    static const std::map<std::string, std::vector<std::string>> from{{"stag0001", {kToyModel}}, {"dng102b1", {"e_scum"}}};
    return from;
}

std::optional<Mat4> entry_matrix(int player) {
    if (player < 0 || player > 3) return std::nullopt;
    static constexpr float along[4] = {52, 44, 60, 36};
    static constexpr float across[4] = {464, 452, 452, 464};
    Mat4 m; // (facing east)
    m(0, 0) = m(2, 2) = 0;
    m(0, 2) = -1;
    m(2, 0) = 1;
    m(3, 0) = along[player];
    m(3, 1) = 10;
    m(3, 2) = across[player];
    return m;
}

void place(Engine& e) {
    if (!active(e)) return;
    hall_door(e, false);
    const auto* sys = e.get<GameSystem>();
    if (sys && sys->light_mode != 0) {
        // The glow of embers in place of the desert's light.
        command(e, "LIGHTCTRL", std::nullopt, -1, "SETCOLOR", {"Z0101Light0Shape1/V<0.0,0.0,0.0>/V<1.2,0.85,0.6>/V<1.2,0.9,0.7>"});
        command(e, "LIGHTCTRL", std::nullopt, -1, "SETCOLOR", {"Z0101Light0Shape2/V<0.34,0.17,0.12>/V<0.0,0.0,0.0>/V<0.0,0.0,0.0>"});
    }
}

bool script(Engine& e, std::string_view name) {
    if (name == "matg12.lua") {
        if (!e.flag_on(kWavesDone) || !own_dungeon::everybody_on(e)) return true;
        if (anybody_lives(e) && !e.flag_on(kBeaten)) {
            meet(e);
            own_dungeon::mat_off(e);
        }
        return true;
    }
    if (name == "gene12.lua") return true; // (update starts the second wave)
    if (name == "gene11.lua") {
        e.flags()[kWavesDone] = 1;
        hall_door(e, true);
        return true;
    }
    if (name == "ded_e_skulgrey.lua") {
        falls(e);
        return true;
    }
    // Nothing else of the floor starts, and no way leads into the story's.
    if (name == "matz01.lua") return e.run_script("matz02.lua");
    return name == "matc02.lua" || name.starts_with("matg");
}

bool takes_sequence(Engine& e, std::string_view model, int, std::string_view sequence) {
    // The breath goes on through small blows.
    if (!active(e) || model != kBossModel || breath(e) == 0) return true;
    return sequence != "SQ_SDMG" && sequence != "SQ_MDMG" && sequence != "SQ_GUARD";
}

bool wants_effect(const Engine& e, const ModelCtrlManager::ModelRam& ram, std::string_view effect) {
    if (!active(e) || ram.info_name != kBossModel) return true;
    return effect != kFireRing && (effect != kGlow || breath(e) + 10 < kBreathFirst);
}

void update(Engine& e) {
    if (!active(e)) return;
    auto* models = e.get<ModelCtrlManager>();
    if (!models || e.loading() || !e.stage_active()) return;
    auto& state = e.vault();
    // The first wave once somebody can move, the second when the first is beaten.
    if (state.calls < int(std::size(kWaves)) && !e.demo().running()) {
        bool ready = false;
        for (int slot = 0; slot < 4; ++slot) {
            const auto* player = models->player(slot);
            ready = ready || (player && player->generated && player->node && player->control_enabled && player->seq_name != "SQ_DEMOWAIT");
        }
        const bool toys = std::any_of(models->rams().begin(), models->rams().end(), [](const auto& ram) { return ram->generated && is_toy(ram->record) && ram->info_name == kToyModel; });
        if (ready && !toys && (state.calls == 0 || beaten(e, kWaves[state.calls - 1]))) start(e, kWaves[state.calls++]);
    }
    for (const auto& ram : models->rams()) {
        if (!ram->generated || !ram->node) continue;
        if (ram->info_name == kToyModel && is_toy(ram->record)) throw_fire(e, *models, *ram);
        else if (ram->info_name == kBossModel && is_boss(ram->record)) breathe(e, *ram);
    }
}

std::optional<platinum_vault::Wave> wave(const Engine& e, std::string_view generator, int players) {
    const int grade = difficulty(e), extra = std::clamp(players, 1, 4) - 1;
    if (generator == kWaves[0]) return platinum_vault::Wave{kToy + grade, 4 + 2 * extra, 3};
    if (generator == kWaves[1]) return platinum_vault::Wave{kToy + grade, 6 + 3 * extra, 4};
    if (generator == kBossGenerator) return platinum_vault::Wave{kBoss + grade, 1, 1};
    return std::nullopt;
}

std::vector<Vec3f> places(const Engine& e, std::string_view generator) {
    if (!active(e)) return {};
    if (generator == kWaves[0]) return {{170, 10, 455}, {200, 10, 465}, {230, 10, 455}, {260, 10, 465}};
    if (generator == kWaves[1]) return {{335, 10, 430}, {335, 10, 490}, {375, 10, 430}, {375, 10, 490}};
    return {};
}

} // namespace dw4::engine::ember_crypt
