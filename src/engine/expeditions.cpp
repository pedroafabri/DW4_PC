#include "dw4/engine/expeditions.hpp"

#include "own_dungeon.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace dw4::engine::expeditions {
namespace {
using keeper::living;
using own_dungeon::anybody_lives;
using own_dungeon::command;
using own_dungeon::difficulty;
using Three = std::array<int, 3>;

constexpr const char *kGoburi = "e_goburi", *kOgre = "e_ogre", *kNume = "e_nume", *kCockatri = "e_cockatri", *kMammoth = "e_mammos";
constexpr const char* kFireball = "x_005eblst01a"; // Sukamon's
// The disc's strongest rows of the families, by difficulty.
constexpr Three kGoburiRows{2, 6, 10}, kOgreRows{35, 38, 41}, kNumeRows{15, 19, 23}, kCockatriRows{91, 93, 95}, kMammothRows{97, 100, 103};

enum Kind {
    pagumon, shamamon, shaman_chief,            // Pagumon Burrow
    geremon, shaman_guard, akatorimon,          // Crimson Roost
    snow_scout, hyogamon, fugamon, hyoga_chief, fuga_chief, // Twin Horn Hold
    snow_guard, hyoga_guard, skull_mammothmon,  // Bone Glacier
};
constexpr Foe kFoes[] = {
    // name, family, look, size, boss, rows | HP, EXP, strength, defense | wisdom, spirit, speed | fire, ice, thunder, dark
    {"Pagumon", kGoburi, Look::pagumon, 1, false, kGoburiRows, {62, 600, 2420}, {14, 200, 600}, {22, 1230, 21150}, {90, 125, 180},
     {15, 860, 14800}, {72, 146, 221}, {105, 332, 612}, {300, 400, 500}, {300, 400, 500}, {250, 350, 450}, {600, 650, 700}},
    {"Shamamon", kGoburi, Look::shamamon, 1, false, kGoburiRows, {105, 660, 2550}, {26, 206, 606}, {30, 1400, 21500}, {92, 128, 183},
     {24, 980, 15050}, {78, 150, 226}, {118, 342, 622}, {600, 650, 700}, {150, 250, 350}, {300, 400, 500}, {400, 450, 500}},
    {"Shamamon Chief", kGoburi, Look::shamamon, 1.7f, true, kGoburiRows, {560, 3000, 10500}, {240, 1500, 3600}, {50, 2100, 22300}, {94, 138, 192},
     {60, 1700, 15700}, {110, 190, 280}, {135, 365, 650}, {650, 700, 750}, {150, 250, 350}, {350, 450, 550}, {500, 550, 600}},
    {"Geremon", kNume, Look::geremon, 1, false, kNumeRows, {185, 1250, 4700}, {52, 270, 740}, {60, 1950, 22700}, {93, 136, 194},
     {44, 1370, 15900}, {88, 160, 236}, {160, 380, 670}, {400, 450, 500}, {500, 550, 600}, {150, 250, 350}, {450, 500, 550}},
    {"Shamamon", kGoburi, Look::shamamon, 1.1f, false, kGoburiRows, {200, 1300, 4800}, {55, 275, 750}, {65, 2000, 22800}, {94, 136, 194},
     {46, 1400, 16000}, {88, 160, 236}, {165, 385, 675}, {650, 700, 750}, {150, 250, 350}, {300, 400, 500}, {450, 500, 550}},
    {"Akatorimon", kCockatri, Look::akatorimon, 1.6f, true, kCockatriRows, {1450, 5600, 19500}, {750, 3200, 8600}, {145, 3900, 24000}, {96, 150, 206},
     {190, 3400, 19500}, {145, 220, 300}, {200, 430, 715}, {850, 900, 950}, {100, 150, 200}, {350, 450, 550}, {500, 550, 600}},
    {"SnowGoburimon", kGoburi, Look::snow_goburimon, 1.1f, false, kGoburiRows, {270, 1500, 5300}, {72, 300, 800}, {82, 2200, 23100}, {95, 138, 196},
     {58, 1540, 16200}, {92, 166, 242}, {205, 420, 700}, {50, 100, 150}, {950, 950, 950}, {350, 450, 550}, {400, 450, 500}},
    {"Hyogamon", kOgre, Look::hyogamon, 1, false, kOgreRows, {330, 1700, 5900}, {86, 330, 850}, {94, 2400, 23400}, {97, 142, 204},
     {66, 1680, 16400}, {95, 170, 246}, {210, 430, 710}, {50, 100, 150}, {950, 950, 950}, {350, 450, 550}, {450, 500, 550}},
    {"Fugamon", kOgre, Look::fugamon, 1, false, kOgreRows, {320, 1650, 5800}, {86, 330, 850}, {98, 2500, 23500}, {96, 141, 202},
     {68, 1750, 16500}, {95, 170, 246}, {225, 445, 725}, {700, 750, 800}, {150, 200, 250}, {200, 300, 400}, {550, 600, 650}},
    {"Hyogamon", kOgre, Look::hyogamon, 1.45f, true, kOgreRows, {1250, 4600, 16000}, {520, 2300, 5800}, {160, 4200, 24200}, {98, 150, 210},
     {112, 2900, 17000}, {140, 220, 300}, {215, 440, 720}, {100, 150, 200}, {950, 950, 950}, {400, 500, 600}, {500, 550, 600}},
    {"Fugamon", kOgre, Look::fugamon, 1.45f, true, kOgreRows, {1250, 4600, 16000}, {520, 2300, 5800}, {168, 4300, 24300}, {97, 149, 209},
     {118, 3000, 17100}, {140, 220, 300}, {230, 455, 735}, {750, 800, 850}, {150, 200, 250}, {250, 350, 450}, {600, 650, 700}},
    {"SnowGoburimon", kGoburi, Look::snow_goburimon, 1.15f, false, kGoburiRows, {320, 1650, 5700}, {88, 330, 860}, {96, 2600, 23600}, {97, 141, 200},
     {67, 1820, 16500}, {96, 171, 248}, {230, 450, 730}, {50, 100, 150}, {950, 950, 950}, {350, 450, 550}, {400, 450, 500}},
    {"Hyogamon", kOgre, Look::hyogamon, 1.1f, false, kOgreRows, {390, 1900, 6400}, {104, 360, 910}, {110, 2850, 23900}, {99, 145, 208},
     {77, 2000, 16700}, {99, 176, 252}, {235, 460, 740}, {50, 100, 150}, {950, 950, 950}, {350, 450, 550}, {450, 500, 550}},
    {"SkullMammothmon", kMammoth, Look::skull_mammothmon, 1.25f, true, kMammothRows, {3000, 9800, 33000}, {1500, 5200, 13500}, {225, 5500, 25200}, {103, 162, 222},
     {210, 5000, 24000}, {175, 255, 335}, {245, 470, 750}, {150, 200, 250}, {900, 950, 950}, {400, 500, 600}, {800, 850, 900}},
};

const std::vector<Expedition>& table() {
    static const std::vector<Expedition> list{
        {"Pagumon Burrow", 5, "dng101b2",
         "Pagumon dug into the Humid Cave.\nThe Shamamon keep them there\nand teach them mischief.",
         "Send their chief away, and each of\nyou gets a rare item of your own.",
         {
             {"GENE-01", {pagumon}, 3, 1, 3, {{-635, 10, -65}, {-635, 10, -15}, {-660, 10, -40}}},
             {"GENE-02", {pagumon}, 5, 2, 3},
             {"GENE-03", {pagumon}, 2, 0, 2},
             {"GENE-04", {shamamon, pagumon}, 4, 2, 4},
             {"GENE-05", {shamamon}, 2, 0, 1},
             {"GENE-06", {pagumon}, 4, 2, 4},
             {"GENE-07", {shamamon, pagumon, pagumon, shamamon}, 5, 2, 4},
             {"GENE-08", {shaman_chief}, 1, 0, 1},
         },
         "matg08.lua", "gene08.lua", 119, "DG_CAVE1", "g_d1door", 4, 5,
         {"V<570,10,-230>/V<0,90,0>", "V<570,10,-250>/V<0,90,0>", "V<580,10,-210>/V<0,90,0>", "V<580,10,-270>/V<0,90,0>"},
         {640, 10, -240}, {"Shamamon Chief", "Demon Man Digimon", "Shaman Hammer", "He calls the Pagumon\nwhen the fight gets hot."},
         "10", pagumon, true,
         "Z0101Light0Shape1/V<0.0,0.0,0.0>/V<0.95,0.8,1.0>/V<1.0,0.9,1.0>", "Z0101Light0Shape2/V<0.26,0.18,0.3>/V<0.0,0.0,0.0>/V<0.0,0.0,0.0>",
         {{"stag0001", {kGoburi}}}},
        {"Crimson Roost", 15, "dng307b2",
         "A red crest was seen on the\nGeko Path. Akatorimon nests there,\nand Geremon guard the eggs.",
         "Pluck his feathers, and each of\nyou gets a rare item of your own.",
         {
             {"GENE-01", {geremon}, 2, 1, 2, {{-145, 10, -365}, {-95, 10, -365}, {-150, 10, -315}}},
             {"GENE-02", {shaman_guard}, 3, 1, 1, {{-130, 10, -180}, {-100, 10, -180}}},
             {"GENE-03", {geremon}, 4, 2, 4},
             {"GENE-04", {shaman_guard}, 2, 0, 1},
             {"GENE-05", {geremon, shaman_guard, geremon}, 3, 2, 3},
             {"GENE-06", {shaman_guard}, 3, 1, 3},
             {"GENE-07", {geremon, shaman_guard}, 4, 2, 4},
             {"GENE-08", {geremon}, 3, 1, 1, {{-130, 10, 140}, {-100, 10, 140}}},
             {"GENE-09", {shaman_guard}, 3, 1, 3},
             {"GENE-10", {geremon}, 1, 1, 1},
             {"GENE-11", {akatorimon}, 1, 0, 1},
         },
         "matg10.lua", "gene11.lua", 124, "DG_CAVE3", "g_d3door", 6, 7,
         {"V<-130,10,290>/V<0,-90,0>", "V<-130,10,310>/V<0,-90,0>", "V<-140,10,270>/V<0,-90,0>", "V<-140,10,330>/V<0,-90,0>"},
         {-200, 10, 300}, {"Akatorimon", "Giant Bird Digimon", "Scar-Red Eye", "Fire warms him.\nThe cold does not."},
         "14", geremon, false,
         "Z0101Light0Shape1/V<0.0,0.0,0.0>/V<1.25,0.85,0.75>/V<1.25,0.9,0.8>", "Z0101Light0Shape2/V<0.32,0.16,0.14>/V<0.0,0.0,0.0>/V<0.0,0.0,0.0>",
         {{"stag0001", {kNume, kGoburi, kCockatri}}}},
        {"Twin Horn Hold", 25, "dng308b3",
         "Two brothers share a hold under\nthe Vine Tunnel: Hyogamon of the\nice and Fugamon of the wind.",
         "Beat them both, and each of you\ngets a rare item of your own.",
         {
             {"GENE-01", {snow_scout}, 6, 2, 5},
             {"GENE-02", {hyogamon, snow_scout}, 4, 1, 4},
             {"GENE-03", {fugamon}, 2, 1, 2},
             {"GENE-04", {snow_scout, fugamon, snow_scout}, 7, 2, 4},
             {"GENE-05", {snow_scout}, 3, 1, 3},
             {"GENE-06", {snow_scout}, 3, 1, 1, {{100, 10, 520}, {60, 10, 520}}},
             {"GENE-07", {fugamon}, 2, 1, 1, {{-145, 10, 360}, {-90, 10, 360}}},
             {"GENE-08", {hyogamon}, 2, 1, 2},
             {"GENE-09", {fugamon, hyogamon}, 2, 1, 2},
             {"GENE-10", {snow_scout}, 5, 1, 5},
             {"GENE-11", {hyogamon, fugamon}, 4, 1, 4},
             {"GENE-12", {snow_scout, snow_scout, fugamon}, 8, 2, 4},
             {"GENE-13", {fugamon}, 3, 1, 3},
             {"GENE-14", {snow_scout}, 4, 1, 4},
             {"GENE-15", {hyogamon, fugamon}, 4, 2, 3},
             {"GENE-16", {snow_scout, hyogamon}, 3, 1, 3},
             {"GENE-17", {snow_scout}, 4, 1, 4},
             {"GENE-18", {snow_scout, fugamon}, 4, 1, 4},
             {"GENE-19", {hyoga_chief, fuga_chief}, 2, 0, 2},
         },
         "matg19.lua", "gene19.lua", 157, "DG_CAVE3", "g_d3door", 7, 8,
         {"V<-670,10,-330>/V<0,180,0>", "V<-690,10,-330>/V<0,180,0>", "V<-650,10,-340>/V<0,180,0>", "V<-710,10,-340>/V<0,180,0>"},
         {-680, 10, -400}, {"Hyogamon & Fugamon", "Evil Digimon Brothers", "Ice and Wind Bludgeon", "Fire hurts the blue one,\nthunder the red one."},
         nullptr, -1, false,
         "Z0101Light0Shape1/V<0.0,0.0,0.0>/V<0.8,0.95,1.2>/V<0.85,1.0,1.2>", "Z0101Light0Shape2/V<0.18,0.24,0.36>/V<0.0,0.0,0.0>/V<0.0,0.0,0.0>",
         {{"stag0001", {kGoburi, kOgre}}}},
        {"Bone Glacier", 30, "dng411b3",
         "The Mecha Nest froze over. Old\nbones stood up in the cold, and a\ngolden helmet shines on them.",
         "Lay the bones to rest, and each\nof you gets a rare item of your own.",
         {
             {"GENE-01", {snow_guard}, 2, 0, 1},
             {"GENE-02", {snow_guard}, 2, 0, 1},
             {"GENE-03", {hyoga_guard, snow_guard}, 4, 1, 4},
             {"GENE-04", {hyoga_guard}, 2, 0, 1},
             {"GENE-05", {snow_guard}, 1, 1, 1},
             {"GENE-06", {snow_guard}, 1, 1, 1},
             {"GENE-07", {hyoga_guard}, 2, 1, 2},
             {"GENE-08", {snow_guard}, 5, 2, 4},
             {"GENE-09", {hyoga_guard, snow_guard}, 4, 2, 4},
             {"GENE-10", {hyoga_guard}, 1, 1, 1},
             {"GENE-11", {snow_guard}, 2, 1, 2},
             {"GENE-12", {hyoga_guard}, 2, 1, 2},
             {"GENE-13", {snow_guard}, 2, 1, 2},
             {"GENE-14", {hyoga_guard}, 2, 1, 2},
             {"GENE-15", {snow_guard, hyoga_guard}, 4, 2, 4},
             {"GENE-16", {snow_guard}, 1, 1, 1},
             {"GENE-17", {hyoga_guard}, 2, 0, 1},
             {"GENE-18", {snow_guard}, 5, 2, 4},
             {"GENE-19", {snow_guard}, 1, 1, 1},
             {"GENE-20", {hyoga_guard, snow_guard}, 3, 1, 3},
             {"GENE-21", {hyoga_guard}, 2, 0, 1},
             {"GENE-22", {hyoga_guard, snow_guard}, 5, 2, 4},
             {"GENE-23", {skull_mammothmon}, 1, 0, 1},
         },
         "matg23.lua", "gene23.lua", 156, "DG_CAVE4", "g_d4door", 17, 18,
         {"V<-150,10,270>/V<0,90,0>", "V<-150,10,250>/V<0,90,0>", "V<-140,10,290>/V<0,90,0>", "V<-140,10,230>/V<0,90,0>"},
         {-80, 10, 260}, {"SkullMammothmon", "Undead Digimon", "Spiral Bone", "Only bones and a golden helmet,\nand still he charges."},
         "16", snow_guard, false,
         "Z0101Light0Shape1/V<0.0,0.0,0.0>/V<0.7,0.85,1.2>/V<0.75,0.9,1.25>", "Z0101Light0Shape2/V<0.14,0.2,0.36>/V<0.0,0.0,0.0>/V<0.0,0.0,0.0>",
         {{"stag0001", {kGoburi, kOgre}}, {"dng102b3", {kMammoth}}}},
    };
    return list;
}

const Wave* wave_of(const Expedition* quest, std::string_view generator) {
    if (!quest) return nullptr;
    const auto found = std::find_if(quest->waves.begin(), quest->waves.end(), [&](const Wave& w) { return w.generator == generator; });
    return found == quest->waves.end() ? nullptr : &*found;
}
std::string wall(int door) { return std::string(door + 1 < 10 ? "doorwall0" : "doorwall") + std::to_string(door + 1); }
bool is_boss(const ModelCtrlManager::ModelRam& ram) {
    const auto* kind = foe(ram.record);
    return ram.generated && kind && kind->boss && ram.info_name == kind->family;
}
const char* boss_family(const Expedition& quest) { return kFoes[quest.waves.back().foes.front()].family; }
void stand(keeper::Talk& t, const Expedition& quest) {
    for (int slot = 0; slot < 4; ++slot) t.set("PLAYER", std::nullopt, slot, "MOVETRANS", quest.stand[std::size_t(slot)]);
}

// The floor's own script of its boss room with the dungeon's boss.
void meet(Engine& e, const Expedition& quest) {
    const std::string family = boss_family(quest), song = quest.song;
    keeper::Talk t{family, 0, 0};
    command(e, "PLAYER", std::nullopt, -1, "OFCTRL");
    t.set("SOUND", std::nullopt, -1, "VOLUMECTL2", song + "/F<1.0>/F<0.0>/F<30>");
    t.set("SOUND", std::nullopt, -1, "BGMSTOP", song, 31);
    t.set("SOUND", std::nullopt, -1, "PLAYatPAUSE", "BT_SBOSS", 32);
    t.until_true("SOUND", "", -1, "ISREADY", "BT_SBOSS");
    t.work->records.back().name.reset();
    t.set("CAMERA", std::nullopt, -1, "SETDEMOCAMERA", "sbossbefore");
    t.until_true("CAMERA", "", -1, "ISDEMOCAMERA");
    t.work->records.back().name.reset();
    stand(t, quest);
    for (const auto& wave : quest.waves)
        if (&wave != &quest.waves.back()) t.set("GENERATER", std::nullopt, -1, "STOPREVERS", wave.generator);
    t.set("HITLANDMODEL", wall(quest.shut), 0, "ONHIT");
    t.set("MODELCTRL", quest.door, quest.shut, "SQ_SWOF");
    t.set("SOUND", std::nullopt, -1, "PAUSEOFF", "BT_SBOSS", 60);
    t.set("GENERATER", std::nullopt, -1, "START", quest.waves.back().generator, 90);
    t.until_true("MODELCTRL", family, -1, "ISRUN");
    t.set("ENEMY", family, -1, "OFCTRL");
    own_dungeon::introduce(t, {quest.words[0], quest.words[1], quest.words[2], quest.words[3]});
    t.set("LAYERCTL", std::nullopt, -1, "SWITCH", "WN00/SET");
    t.set("LAYERCTL", std::nullopt, -1, "SWITCH", "WN01/SET");
    t.set("CAMERA", std::nullopt, -1, "SETBOXCAMERA");
    t.set("ENEMY", family, -1, "ONCTRL", std::nullopt, 20);
    if (quest.meter) t.set("MODELCTRL", std::string("i_bosshp") + quest.meter, 0, "GENERATE", "V<0,205,0>/SQ_OPEN", 20);
    t.set("PLAYER", std::nullopt, -1, "ONCTRL", std::nullopt, 20);
    e.demo().start(std::move(t.work));
}

// The script after the floor's boss, and the reward.
void falls(Engine& e, const Expedition& quest) {
    auto& state = e.vault();
    if (auto* models = e.get<ModelCtrlManager>())
        for (const auto& ram : models->rams())
            if (ram->generated && foe(ram->record)) command(e, "MODELCTRL", ram->info_name, ram->index, "SQ_ERAS");
    if (quest.meter && living(e, std::string("i_bosshp") + quest.meter, 0)) command(e, "MODELCTRL", std::string("i_bosshp") + quest.meter, 0, "SQ_CLOSE");
    if (!anybody_lives(e) || state.wins++ != 0) return;
    const auto told = own_dungeon::hand_out(e);
    keeper::Talk t{boss_family(quest), 0, 0};
    command(e, "MODELCTRL", std::nullopt, -1, "OFCTRL");
    t.set("CAMERA", std::nullopt, -1, "SETDEMOCAMERA", "sbossafter");
    t.until_true("CAMERA", "", -1, "ISDEMOCAMERA");
    t.work->records.back().name.reset();
    stand(t, quest);
    t.set("SOUND", std::nullopt, -1, "PLAY", "BT_WIN03", 200);
    t.set("PLAYER", std::nullopt, -1, "SQ_ENJOY", std::nullopt, 240);
    for (const int door : {quest.shut, quest.behind}) {
        t.set("MODELCTRL", quest.door, door, "SQ_SWON", std::nullopt, 370);
        t.set("HITLANDMODEL", wall(door), 0, "OFFHIT", std::nullopt, 385);
    }
    t.while_true("CAMERA", "", -1, "ISDEMOCAMERA");
    t.work->records.back().name.reset();
    t.set("CAMERA", std::nullopt, -1, "SETBOXCAMERA");
    t.set("MODELCTRL", std::nullopt, -1, "ONCTRL");
    t.set("SOUND", std::nullopt, -1, "PLAY", quest.song, 60);
    e.demo().start(std::move(t.work));
    for (std::size_t i = 0; i < told.size(); ++i) e.port_event({PortEvent::Kind::vault_reward, int(i), 0, 0, told[i]});
    e.flags()[quest.beaten] = 1;
}

// At half his HP the boss calls one helper for each player, and one more.
void call_helpers(Engine& e, const Expedition& quest, const ModelCtrlManager::ModelRam& boss) {
    auto& state = e.vault();
    if (quest.helpers < 0 || state.calls > 0 || boss.hp <= 0 || boss.hp * 2 > boss.max_hp) return;
    ++state.calls;
    const auto* sys = e.get<GameSystem>();
    const auto* db = e.get<DatabaseManager>();
    if (!sys || !db) return;
    const int joined = int(std::count_if(sys->players.begin(), sys->players.end(), [](const auto& p) { return p.joined; }));
    const auto& kind = kFoes[quest.helpers];
    const int record = record_of(quest.helpers, difficulty(e));
    static constexpr float corners[4][2] = {{-48, -48}, {48, 48}, {-48, 48}, {48, -48}};
    for (int i = 0; i < 1 + joined && i < 4; ++i) {
        Packet find;
        e.messenger().send(e, "MODELCTRL", kind.family, -1, "FIND_SPACE", find);
        if (find.ints.empty()) return;
        Packet made;
        made.vectors = {Vec3f{quest.middle.x + corners[i][0], quest.middle.y, quest.middle.z + corners[i][1]}, Vec3f{0, 0, 0}};
        made.strings.emplace_back("SQ_ENTR");
        made.ints = {record, db->number("enemy", record, "HPMAX").value_or(1)};
        e.messenger().send(e, "MODELCTRL", kind.family, find.ints[0], "GENERATE", made);
    }
    e.log("expedition: the boss calls for help");
}

// Sukamon's fireball, now and then, at a player ahead.
void throw_fire(Engine& e, const ModelCtrlManager& models, ModelCtrlManager::ModelRam& boss) {
    if (e.frame() % 150 != 0 || boss.hp <= 0 || !boss.control_enabled || (boss.seq_name != "SQ_WAIT" && boss.seq_name != "SQ_WALK")) return;
    const auto& m = boss.node->matrix;
    bool seen = false;
    for (int slot = 0; slot < 4 && !seen; ++slot) {
        const auto* player = models.player(slot);
        if (!player || !player->node || player->hp <= 0) continue;
        const float x = player->node->matrix(3, 0) - m(3, 0), z = player->node->matrix(3, 2) - m(3, 2), far = std::sqrt(x * x + z * z);
        seen = far > 25 && far < 150 && x * m(2, 0) + z * m(2, 2) > 0.85f * far;
    }
    if (!seen) return;
    Packet p;
    e.messenger().send(e, "MODELCTRL", boss.info_name, boss.index, "SQ_ATCK1", p);
    ModelCtrlManager::ModelRam::Effect fire;
    fire.model = kFireball;
    fire.sequence = "SQ_BLST";
    fire.offset = {0, 9, 8};
    fire.delay = 14;
    boss.effects.push_back(fire);
}

} // namespace

std::span<const Foe> foes() { return kFoes; }
int record_of(int kind, int grade) { return kFirstRecord + kind * 4 + grade; }
const Foe* foe(int record) {
    const int at = record - kFirstRecord;
    return at >= 0 && at / 4 < int(std::size(kFoes)) && at % 4 < 3 ? &kFoes[at / 4] : nullptr;
}
std::span<const Expedition> all() { return table(); }

const Expedition* current(const Engine& e) {
    const auto& state = e.vault();
    const auto at = std::size_t(state.quest - kFirstQuest);
    return state.active && state.quest >= kFirstQuest && at < table().size() ? &table()[at] : nullptr;
}

int quest_at(const Engine& e, std::string_view stage, int point) {
    if (e.online().enabled || !is_entry(point)) return 0;
    const auto at = std::size_t(point - kFirstEntry);
    const std::string_view own = table()[at].stage;
    const bool same = own.size() == stage.size() && std::equal(own.begin(), own.end(), stage.begin(), [](char a, char b) { return a == std::tolower(static_cast<unsigned char>(b)); });
    return same ? kFirstQuest + int(at) : 0;
}

std::optional<platinum_vault::Cell> enemy_cell(int row, std::string_view column) {
    const auto* kind = foe(row);
    if (!kind) return std::nullopt;
    const auto grade = std::size_t((row - kFirstRecord) % 4);
    const std::pair<std::string_view, const Three*> own[] = {
        {"HPMAX", &kind->hp}, {"EXP", &kind->exp}, {"TSUYOSA", &kind->strength}, {"MAMORI", &kind->defense}, {"KASHIKOSA", &kind->wisdom},
        {"SEISHIN", &kind->spirit}, {"SUBAYASA", &kind->speed}, {"RES_FIRE", &kind->fire}, {"RES_ICE", &kind->ice},
        {"RES_THUNDER", &kind->thunder}, {"RES_DARK", &kind->dark},
    };
    for (const auto& [name, values] : own)
        if (name == column) return platinum_vault::Cell{kind->base[grade], (*values)[grade]};
    return platinum_vault::Cell{kind->base[grade], std::nullopt};
}

std::optional<platinum_vault::Wave> wave(const Engine& e, std::string_view generator, int players) {
    const auto* own = wave_of(current(e), generator);
    if (!own) return std::nullopt;
    return platinum_vault::Wave{record_of(own->foes.front(), difficulty(e)), own->total + own->more * (std::clamp(players, 1, 4) - 1), own->together};
}

std::vector<Vec3f> places(const Engine& e, std::string_view generator) {
    const auto* own = wave_of(current(e), generator);
    return own ? own->places : std::vector<Vec3f>{};
}

int record_at(const Engine& e, std::string_view generator, std::size_t place, int record) {
    const auto* own = wave_of(current(e), generator);
    return own && own->foes.size() > 1 ? record_of(own->foes[place % own->foes.size()], difficulty(e)) : record;
}

void place(Engine& e) {
    const auto* quest = current(e);
    const auto* sys = e.get<GameSystem>();
    if (!quest || !sys || sys->light_mode == 0) return;
    command(e, "LIGHTCTRL", std::nullopt, -1, "SETCOLOR", {quest->light1});
    command(e, "LIGHTCTRL", std::nullopt, -1, "SETCOLOR", {quest->light2});
}

bool script(Engine& e, std::string_view name) {
    const auto* quest = current(e);
    if (!quest) return false;
    if (name == quest->boss_mat) {
        if (own_dungeon::everybody_on(e) && anybody_lives(e) && !e.flag_on(quest->beaten)) {
            meet(e, *quest);
            own_dungeon::mat_off(e);
        }
        return true;
    }
    if (name == quest->boss_script) {
        falls(e, *quest);
        return true;
    }
    // The way back to the floor above leads home, and the Security Hole of the
    // arrival stays off: an Emergency Gate would lead to the story's floor.
    if (name == "matz01.lua") return e.run_script("matz02.lua");
    // (A family's end in its own stage is no end here.)
    return name == "matc01.lua" || name.starts_with("ded_e_");
}

bool takes_sequence(Engine& e, std::string_view model, int index, std::string_view sequence) {
    // A boss flinches only from a great blow.
    if (sequence != "SQ_SDMG" && sequence != "SQ_MDMG" && sequence != "SQ_PCKDMG" && sequence != "SQ_GUARDR" && sequence != "SQ_PUSHED") return true;
    if (!current(e)) return true;
    auto* models = e.get<ModelCtrlManager>();
    const auto* ram = models ? models->find(model, index) : nullptr;
    return !ram || !is_boss(*ram);
}

float scale(const ModelCtrlManager::ModelRam& ram) {
    const auto* kind = foe(ram.record);
    return kind && ram.info_name == kind->family ? kind->size : 1.0f;
}

void update(Engine& e) {
    const auto* quest = current(e);
    auto* models = e.get<ModelCtrlManager>();
    if (!quest || !models || e.loading() || !e.stage_active()) return;
    ModelCtrlManager::ModelRam* boss = nullptr;
    for (const auto& ram : models->rams()) {
        if (ram->category != "ENEMY" || !ram->node) continue;
        const float size = ram->generated ? scale(*ram) : 1.0f;
        if (size == 1.0f) ram->node->runtime_matrix.reset();
        else {
            // The picture's matrix alone: the motion works on the node's own.
            Mat4 m = ram->node->matrix;
            for (int row = 0; row < 3; ++row)
                for (int column = 0; column < 3; ++column) m(row, column) *= size;
            ram->node->runtime_matrix = m;
        }
        if (is_boss(*ram)) boss = ram.get();
    }
    if (!boss) return;
    if (quest->meter && living(e, std::string("i_bosshp") + quest->meter, 0)) {
        Packet p;
        p.floats.push_back(boss->max_hp > 0 ? float(std::max(boss->hp, 0)) * 100.0f / float(boss->max_hp) : 0.0f);
        e.messenger().send(e, "METERCTRL", std::string("bshp") + quest->meter, 0, "SETPERCENT", p);
    }
    if (e.demo().running()) return;
    call_helpers(e, *quest, *boss);
    if (quest->throws) throw_fire(e, *models, *boss);
}

} // namespace dw4::engine::expeditions
