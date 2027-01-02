// This fork's second dungeon, the Ember Crypt: Agumon's list of quests, both
// waves, the breath, the reward, on all difficulties; and the player's own
// models on the disc's poses (game/monster_models.hpp).
#include "comfort_rig.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include "monster_models.hpp"

#include "dw4/engine/ember_crypt.hpp"

#include <map>
#include <set>

using namespace comfort;
using namespace dw4::engine;
namespace vault = dw4::engine::platinum_vault;
namespace crypt = dw4::engine::ember_crypt;

namespace {

void set_level(Rig& rig, int slot, int level) {
    auto& p = rig.player(slot);
    p.stats.level = level;
    p.stats.exp = GameSystem::level_start_exp(level);
    p.stats.next_exp = GameSystem::level_end_exp(level);
    p.hp = 0; // (filled up)
    rig.sys().prepare_player(*rig.engine, slot);
    if (const auto* own = rig.model(slot))
        if (auto* ram = rig.engine->get<ModelCtrlManager>()->find(own->info_name, slot)) ram->hp = p.hp, ram->max_hp = p.max_hp;
}
void go(Rig& rig, float x, float z, float yaw = 90, int slot = -1) {
    for (int i = 0; i < rig.players; ++i) {
        if (slot >= 0 && i != slot) continue;
        Packet p;
        p.vectors = {Vec3f{x, 12, z + float(i) * 4}, Vec3f{0, yaw, 0}};
        rig.engine->messenger().send(*rig.engine, "PLAYER", rig.model(i)->info_name, i, "MOVETRANS", p);
    }
}
std::vector<ModelCtrlManager::ModelRam*> living(Rig& rig, const char* model) {
    std::vector<ModelCtrlManager::ModelRam*> out;
    for (const auto& ram : rig.engine->get<ModelCtrlManager>()->rams())
        if (ram->generated && ram->node && ram->info_name == model && ram->hp > 0) out.push_back(ram.get());
    return out;
}
void fell(Rig& rig, ModelCtrlManager::ModelRam& ram) {
    ram.hp = 0;
    Packet p;
    rig.engine->messenger().send(*rig.engine, "MODELCTRL", ram.info_name, ram.index, "SQ_DDMG", p);
}
bool open(Rig& rig, float x) { // a door of the wing: somebody walks through where it stands
    const auto before = rig.position();
    go(rig, x - 14, 460, 90, 0);
    rig.idle(10);
    auto pads = rig.pads();
    // (Both rooms are seen from the south: east is to the right.)
    pads[0].left.x = 1.0f;
    for (int i = 0; i < 90; ++i) rig.step(pads);
    const bool through = rig.position().x > x + 6;
    go(rig, before.x, before.z, 90, 0);
    rig.idle(10);
    return through;
}
// Both waves. Counts what came by its record.
bool waves(Rig& rig, std::map<int, int>& met) {
    std::set<std::uint32_t> counted;
    for (int i = 0; i < 6000 && !rig.engine->flag_on(139); ++i) {
        rig.step();
        if (i % 60 != 59) continue;
        for (auto* toy : living(rig, crypt::kToyModel)) {
            ++met[toy->record];
            fell(rig, *toy);
        }
    }
    return rig.engine->flag_on(139);
}
ModelCtrlManager::ModelRam* boss(Rig& rig) {
    const auto all = living(rig, crypt::kBossModel);
    return all.empty() ? nullptr : all.front();
}
bool to_the_fight(Rig& rig) {
    go(rig, 470, 460);
    for (int i = 0; i < 2000 && !boss(rig); ++i) rig.step();
    for (int i = 0; i < 2000 && rig.engine->demo().running(); ++i) rig.step();
    rig.idle(30);
    return boss(rig) && !rig.engine->demo().running() && rig.model()->control_enabled && boss(rig)->control_enabled;
}

void run(const std::filesystem::path& data, int difficulty, int players) {
    const std::string who = "difficulty " + std::to_string(difficulty) + ", " + std::to_string(players) + " players: ";
    Rig rig(data, ("ember_" + std::to_string(difficulty)).c_str(), players);
    auto& flags = rig.engine->flags();
    flags.clear();
    flags[4] = flags[501] = flags[502] = 1;
    // The story: the floor's boss is beaten, its opening scene not seen.
    flags[139] = flags[140] = flags[292] = 1;
    rig.sys().difficulty = difficulty;
    if (!check(rig.enter("stagml11", travel::kFirstPoint + vault::kPlace), who + "the lobby")) return;
    // The list goes by level, three quests a page: 5, 10, 15 and "More...",
    // then the crypt, 25, 30 and "Not now.".
    const auto ask = [&](int line) {
        rig.press(b::a, 80);
        const bool talks = rig.engine->demo().running();
        rig.press(b::a, 80); // (his question, then the list)
        for (int k = 0; k < 3; ++k) rig.press(b::down, 12);
        rig.press(b::a, 90);
        for (int k = 0; k < line; ++k) rig.press(b::down, 12);
        for (int i = 0; i < 2400 && rig.engine->demo().running() && lower(rig.engine->stage_name()) == "stagml11"; ++i) rig.step(i % 50 < 3 ? b::a : 0u);
        return talks;
    };
    for (int slot = 0; slot < players; ++slot) set_level(rig, slot, crypt::kLevel);
    check(ask(3) && rig.settle() && lower(rig.engine->stage_name()) == "stagml11" && !rig.engine->vault().active, who + "\"Not now.\" stays in the lobby");
    set_level(rig, players - 1, crypt::kLevel - 1);
    check(ask(0) && rig.settle() && lower(rig.engine->stage_name()) == "stagml11", who + "one member a level too low keeps the door shut");
    for (int slot = 0; slot < players; ++slot) set_level(rig, slot, difficulty == 0 ? crypt::kLevel : difficulty == 1 ? 60 : 110);
    check(ask(0), who + "he asks again");
    for (int i = 0; i < 1200 && (rig.engine->loading() || lower(rig.engine->stage_name()) != crypt::kStage); ++i) rig.step();
    if (!check(lower(rig.engine->stage_name()) == crypt::kStage, who + "the crypt opens")) return;
    if (!check(rig.settle(), who + "everybody stands")) return;
    auto& e = *rig.engine;
    check(crypt::active(e) && !vault::active(e) && !e.flag_on(139) && !e.flag_on(140) && !e.flag_on(292), who + "the story's progress is put aside");
    bool hall = true;
    for (int slot = 0; slot < players; ++slot) hall = hall && rig.position(slot).x > 25 && rig.position(slot).x < 100 && std::fabs(rig.position(slot).z - 458) < 14;
    check(hall && std::string_view(vault::title(e)) == crypt::kTitle, who + "in the passage of the east wing");
    check(!open(rig, 420), who + "the hall is shut");

    // Fire from afar.
    int thrown = 0;
    for (int i = 0; i < 900 && !thrown; ++i) {
        rig.step();
        for (const auto& ram : e.get<ModelCtrlManager>()->rams()) thrown += ram->generated && ram->info_name == "x_005eblst01a";
    }
    check(thrown > 0, who + "ToyAgumon throws Sukamon's fireball");
    std::map<int, int> met;
    check(waves(rig, met), who + "both waves fall");
    check(met.size() == 1 && met[crypt::kToy + difficulty] >= 8, who + "ToyAgumon alone, " + std::to_string(met[crypt::kToy + difficulty]) + " of them");

    if (!check(to_the_fight(rig), who + "SkullGreymon enters, the fight begins")) return;
    const auto* db = e.get<DatabaseManager>();
    check(boss(rig)->record == crypt::kBoss + difficulty && boss(rig)->hp == db->number("enemy", crypt::kBoss + difficulty, "HPMAX"), who + "with his own HP");
    std::array<std::size_t, 4> before{};
    for (int slot = 0; slot < players; ++slot) before[std::size_t(slot)] = rig.player(slot).devices.size() + rig.player(slot).bank_devices.size();
    fell(rig, *boss(rig));
    int told = 0;
    for (int i = 0; i < 1500 && told < players; ++i) {
        rig.step();
        for (const auto& event : rig.events)
            if (event.kind == PortEvent::Kind::vault_reward) {
                ++told;
                std::cout << who << event.text << '\n';
            }
    }
    check(told == players, who + "everybody's reward is told");
    for (int slot = 0; slot < players; ++slot)
        check(rig.player(slot).devices.size() + rig.player(slot).bank_devices.size() == before[std::size_t(slot)] + 1, who + "one reward each");
    check(rig.settle(), who + "control is back");
    check(open(rig, 420) && open(rig, 620), who + "the doors are open, also the way to the chests and the gate home");

    // Home on foot, through the gate.
    for (int slot = 0; slot < players; ++slot) go(rig, 707 + float(slot % 2) * 6, 457 + float(slot / 2) * 6 - float(slot) * 4, 90, slot);
    for (int i = 0; i < 1500 && lower(e.stage_name()) != "stagml11"; ++i) rig.step(i > 120 && i % 60 < 3 ? b::a : 0u); // ("Go to the destination.")
    check(lower(e.stage_name()) == "stagml11" && rig.settle(), who + "the gate leads home");
    check(!e.vault().active && e.flag_on(139) && e.flag_on(140) && e.flag_on(292) && !e.flag_on(301), who + "the story's own progress is back, nothing of the crypt stays");
}

// Who stands in the flames is hurt, who stands beside or behind him is not.
void breath(const std::filesystem::path& data) {
    const auto fight = [&](float x, float z, const std::string& where, bool hurt) {
        Rig rig(data, ("ember_breath_" + std::to_string(int(z))).c_str());
        rig.engine->flags().clear();
        std::map<int, int> met;
        if (!check(rig.enter(crypt::kStage, crypt::kEntry) && waves(rig, met) && to_the_fight(rig), "breath: the fight")) return;
        auto& e = *rig.engine;
        e.cheats().god = false;
        auto* king = boss(rig);
        set_level(rig, 0, crypt::kLevel);
        const int full = rig.player().hp;
        rig.idle(60);
        go(rig, 520 + x, 460 + z, 90);
        Packet p;
        e.messenger().send(e, "MODELCTRL", king->info_name, king->index, "SQ_ATCK2", p);
        int first = 0, rings = 0, longest = 0, lowest = full, breaths = 0;
        for (int i = 0; i < 170; ++i) {
            // He looks west and stays where he is, whatever his mind says.
            Packet stay;
            stay.vectors = {Vec3f{520, 10, 460}, Vec3f{0, -90, 0}};
            e.messenger().send(e, "MODELCTRL", king->info_name, king->index, "MOVETRANS", stay);
            rig.step();
            longest = std::max(longest, crypt::breath(e));
            breaths += crypt::breath(e) == 1;
            lowest = std::min(lowest, rig.player().hp);
            if (rig.player().hp < full && !first) first = crypt::breath(e);
            for (const auto& ram : e.get<ModelCtrlManager>()->rams()) rings += ram->generated && ram->info_name == "x_015eblst01b";
        }
        std::cout << "breath, " << where << ": " << full << " HP, " << full - lowest << " lost at level " << rig.player().stats.level << ", first at step " << first << ", " << longest << " steps\n";
        check(longest >= crypt::kBreathLast && breaths == 1, "breath: it lasts, " + where);
        check(rings == 0, "breath: in place of the ring of fire, " + where);
        check(hurt ? lowest < full && first >= crypt::kBreathFirst : lowest == full, "breath: " + where);
        check(lowest > 0, "breath: level 20 lives through one, " + where);
    };
    fight(-42, 0, "in front of him", true);
    fight(4, 48, "beside him", false);
    fight(48, 2, "behind him", false);
}

void state(const std::filesystem::path& data) {
    Rig rig(data, "ember_state");
    rig.engine->flags().clear();
    for (const int flag : {4, 140, 501, 502}) rig.engine->flags()[flag] = 1;
    rig.keep_prints = true;
    if (!check(rig.enter(crypt::kStage, crypt::kEntry), "state: the crypt")) return;
    int fires = 0;
    for (int i = 0; i < 1200; ++i) {
        rig.step(i % 30 < 3 ? b::a : 0u);
        for (const auto& ram : rig.engine->get<ModelCtrlManager>()->rams()) fires += ram->generated && ram->info_name == "x_005eblst01a";
    }
    check(fires > 0, "state: with fire in the air");
    const auto snapshot = *rig.engine->stage_snapshot();
    const auto steps = rig.log;
    const int different = rig.replay_differences(snapshot, steps, rig.load_drawn);
    check(different == 0, "state: a loaded state plays the same, " + std::to_string(different) + " steps differ");
    check(crypt::active(*rig.engine), "state: still the crypt");
    check(rig.enter("stagml11", 0) && !rig.engine->vault().active && rig.engine->flag_on(140), "state: the story's progress comes back");
    // From one own dungeon into the other, and the disc's floor by the story's way.
    check(rig.enter(vault::kStage, vault::kEntry) && vault::active(*rig.engine) && !crypt::active(*rig.engine), "state: the vault is the vault");
    check(rig.enter(crypt::kStage, 0) && !rig.engine->vault().active && rig.engine->flag_on(140), "state: Sand Labyrinth B2 by the story's way");
    // With the randomizer's enemies on, the crypt keeps its own.
    rig.engine->cheats().randomizer.seed = 7;
    rig.engine->cheats().randomizer.options = 1u << 2;
    std::map<int, int> met;
    check(rig.engine->cheats().enemy_shuffle() && rig.enter(crypt::kStage, crypt::kEntry) && waves(rig, met) && met.size() == 1 && met[crypt::kToy] >= 8,
          "state: ToyAgumon also with the randomizer on");
}

// LAN: two machines with the same pads end every step alike.
void lockstep(const std::filesystem::path& data) {
    std::array<std::vector<std::uint64_t>, 2> prints;
    for (auto& own : prints) {
        Rig rig(data, "ember_lockstep", 2);
        rig.engine->flags().clear();
        for (int slot = 0; slot < 2; ++slot) set_level(rig, slot, 30);
        if (!check(rig.enter(crypt::kStage, crypt::kEntry), "lockstep: the crypt")) return;
        for (int i = 0; i < 900; ++i) {
            rig.step(i % 24 < 3 ? b::a : 0u, false, i / 240 % 2);
            own.push_back(rig.engine->net_fingerprint());
        }
        std::map<int, int> met;
        check(waves(rig, met) && to_the_fight(rig), "lockstep: the fight");
        int breaths = 0;
        for (int i = 0; i < 1200; ++i) {
            rig.step(i % 24 < 3 ? b::a : 0u, false, i / 240 % 2);
            own.push_back(rig.engine->net_fingerprint());
            breaths += crypt::breath(*rig.engine) == 1;
        }
        check(breaths > 0, "lockstep: he breathes by himself, " + std::to_string(breaths) + " times in 20 seconds");
    }
    check(!prints[0].empty() && prints[0] == prints[1], "lockstep: every step alike");
}

// The meshes. The player's files are not in the repository: small ones of its
// own show the reader and the joints.
void mesh(const std::filesystem::path& data) {
    using namespace dw4::game;
    const std::string box = "v 0.05 0.2 0.3\nv 0.15 0.2 0.3\nv 0.15 0.3 0.3\nv 0.05 0.3 0.3\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvn 0 0 1\nf 1/1/1 2/2/1 3/3/1 4/4/1\nf -4/1/1 -3/2/1 -2/3/1\n";
    GeometryData made;
    read_monster_obj(box, toy_agumon(), made);
    check(made.valid && made.positions.size() == 4 && made.indices.size() == 9 && made.weights.size() == 8 && made.blend_indices.size() == 8, "mesh: a face of four corners");
    check(std::fabs(made.positions[0].x - 0.05f * toy_agumon().scale) < 1e-5f && made.texcoords[1] == 1.0f, "mesh: scaled, the picture's top is its first row");
    for (const std::string bad : {"", "v 0 0 0\n", "v 0 0 0\nf 1 2 3\n", "v 0 0 x\nf 1 1 1\n", "v 0 0 0\nf 1 1\n", "v 0 0 0\nf 0 1 1\n", "v nan 0 0\nf 1 1 1\n"}) {
        bool refused = false;
        try {
            read_monster_obj(bad, toy_agumon(), made);
        } catch (const std::runtime_error&) {
            refused = true;
        }
        check(refused, "mesh: a broken file is refused");
    }
    if (data.empty()) return;
    Rig rig(data, "ember_mesh");
    rig.engine->flags().clear();
    if (!check(rig.enter(crypt::kStage, crypt::kEntry), "mesh: the crypt")) return;
    const auto look = [&](const char* model, const MonsterRig& of, float tall) {
        // Its joints at rest, and the same through many steps: finite, no limb
        // longer or shorter, the feet about on the floor.
        float low = 1e9f, high = -1e9f, stretch = 0;
        int poses = 0;
        for (int i = 0; i < 240; ++i) {
            rig.step();
            for (const auto* ram : living(rig, model)) {
                const auto* action = rig.engine->get<ActionManager>()->find(model, ram->index);
                if (!action || action->traversed.bone_world.empty() || action->traversed.bind_pose) continue;
                const auto pose = monster_pose(of, action->traversed);
                if (!check(pose.size() == of.joints.size(), std::string("mesh: every joint of ") + of.name)) return;
                ++poses;
                std::vector<Vec3f> at;
                for (std::size_t k = 0; k < pose.size(); ++k) at.push_back(transform_point(of.joints[k].at, pose[k]));
                for (std::size_t k = 0; k < pose.size(); ++k)
                    if (const int parent = of.joints[k].parent; parent >= 0)
                        stretch = std::max(stretch, std::fabs(length(at[k] - at[std::size_t(parent)]) - length(of.joints[k].at - of.joints[std::size_t(parent)].at)));
                if (ram->seq_name == "SQ_WAIT" || ram->seq_name == "SQ_WALK")
                    for (const int foot : of.feet) low = std::min(low, at[std::size_t(foot)].y), high = std::max(high, at[std::size_t(foot)].y);
            }
        }
        std::cout << of.name << ": " << poses << " poses, feet from " << low << " to " << high << ", limbs within " << stretch << '\n';
        check(poses > 100 && stretch < 0.01f, std::string("mesh: the limbs keep their length, ") + of.name);
        check(low > -1.5f && high < tall * 0.6f, std::string("mesh: the feet stay near the floor, ") + of.name);
    };
    look(crypt::kToyModel, toy_agumon(), 11.8f);
    std::map<int, int> met;
    if (!check(waves(rig, met) && to_the_fight(rig), "mesh: the fight")) return;
    look(crypt::kBossModel, skull_greymon(), 28.5f);

    // In the picture: without files of the player's, the models inside the program (Windows) or the disc's.
    std::vector<DrawItem> items;
    ShadowFrame shadow;
    FrameCamera camera;
    Vec4f clear;
    rig.engine->render(items, camera, clear, &shadow);
    [[maybe_unused]] const auto drawn = items.size();
    MonsterModels none(rig.card_root / "no such folder");
    none.replace(*rig.engine, items, shadow, camera);
#ifdef _WIN32
    check(none.replaced() > 0, "mesh: without files the program's own models stand in");
#else
    check(none.replaced() == 0 && items.size() >= drawn, "mesh: without files the disc's model stays");
#endif
}

} // namespace

int main(int argc, char** argv) {
    const auto data = test_data(argc, argv);
    const std::string part = argc > 2 ? argv[2] : "";
    if (part.empty() || part == "mesh") mesh(data);
    if (data.empty()) return finish("ember_crypt (mesh reader only, no game data)");
    if (part.empty() || part == "breath") breath(data);
    if (part.empty() || part == "state") state(data);
    if (part.empty() || part == "lockstep") lockstep(data);
    if (part.empty() || part == "normal") run(data, 0, 1);
    if (part.empty() || part == "hard") run(data, 1, 2);
    if (part.empty() || part == "veryhard") run(data, 2, 4);
    return finish("ember_crypt");
}
