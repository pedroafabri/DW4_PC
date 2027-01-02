// This fork's further dungeons (dw4/engine/expeditions.hpp): Agumon's paged
// list, every wave and boss of every floor, the reward, the way home, the
// story's progress, save states and lockstep, and the colours of the looks.
#include "comfort_rig.hpp"

#include "foe_looks.hpp"

#include "dw4/engine/expeditions.hpp"
#include "dw4/engine/ember_crypt.hpp"

#include <map>
#include <set>

using namespace comfort;
using namespace dw4::engine;
namespace vault = dw4::engine::platinum_vault;
namespace own = dw4::engine::expeditions;

namespace {

void set_level(Rig& rig, int slot, int level) {
    auto& p = rig.player(slot);
    p.stats.level = level;
    p.stats.exp = GameSystem::level_start_exp(level);
    p.stats.next_exp = GameSystem::level_end_exp(level);
    p.hp = 0; // (filled up)
    rig.sys().prepare_player(*rig.engine, slot);
    if (const auto* model = rig.model(slot))
        if (auto* ram = rig.engine->get<ModelCtrlManager>()->find(model->info_name, slot)) ram->hp = p.hp, ram->max_hp = p.max_hp;
}
std::vector<ModelCtrlManager::ModelRam*> living(Rig& rig) {
    std::vector<ModelCtrlManager::ModelRam*> out;
    for (const auto& ram : rig.engine->get<ModelCtrlManager>()->rams())
        if (ram->generated && ram->node && ram->hp > 0 && own::foe(ram->record)) out.push_back(ram.get());
    return out;
}
int strangers(Rig& rig) { // enemies of the disc's own
    int n = 0;
    for (const auto& ram : rig.engine->get<ModelCtrlManager>()->rams()) n += ram->generated && ram->category == "ENEMY" && ram->record >= 0 && !own::foe(ram->record) && ram->max_hp > 1;
    return n;
}
void fell(Rig& rig, ModelCtrlManager::ModelRam& ram) {
    ram.hp = 0;
    Packet p;
    rig.engine->messenger().send(*rig.engine, "MODELCTRL", ram.info_name, ram.index, "SQ_DDMG", p);
}
// The middle of a floor field, by the name of its script.
std::optional<Vec3f> field(Rig& rig, std::string_view name) { return rig.engine->get<MatCtrlManager>()->mat_centre(name); }
void put(Rig& rig, const Vec3f& at) {
    for (int slot = 0; slot < rig.players; ++slot) {
        Packet p;
        p.vectors = {Vec3f{at.x + float(slot % 2) * 3, at.y + 2, at.z + float(slot / 2) * 3}, Vec3f{0, 0, 0}};
        rig.engine->messenger().send(*rig.engine, "PLAYER", rig.model(slot)->info_name, slot, "MOVETRANS", p);
    }
}
bool cleared(Rig& rig, std::string_view generator) {
    for (const auto& [name, done] : rig.engine->get<GeneraterManager>()->cleared())
        if (name == generator) return done;
    return false;
}
// One wave from its start to its end; false when it never ends.
bool wave(Rig& rig, const own::Wave& w, std::map<int, int>& met, std::string& trouble) {
    // Stand near its places: some only come when somebody is.
    static const std::map<std::pair<std::string, std::string>, Vec3f> near{
        {{"dng308b3", "GENE-03"}, {260, 10, 280}}, {{"dng308b3", "GENE-09"}, {-200, 10, 200}}, {{"dng308b3", "GENE-12"}, {-480, 10, 230}}};
    if (const auto at = near.find({lower(rig.engine->stage_name()), w.generator}); at != near.end()) put(rig, at->second);
    Packet start;
    start.strings = {w.generator};
    rig.engine->messenger().send(*rig.engine, "GENERATER", std::nullopt, -1, "START", start);
    for (int i = 0; i < 9000 && !cleared(rig, w.generator); ++i) {
        rig.step();
        if (i % 45 != 44) continue;
        for (auto* ram : living(rig)) {
            const float y = ram->node->matrix(3, 1);
            if (y < 5 || y > 40) trouble += " " + ram->info_name + " at height " + std::to_string(int(y));
            ++met[(ram->record - own::kFirstRecord) / 4];
            fell(rig, *ram);
        }
    }
    if (!cleared(rig, w.generator)) trouble += " never ends";
    return cleared(rig, w.generator);
}

// The list goes by level: three quests and "More...", then the rest.
void ask(Rig& rig, int line) {
    rig.press(b::a, 80);
    rig.press(b::a, 80); // (his question, then the list)
    for (; line >= 3; line -= 3) {
        for (int k = 0; k < 3; ++k) rig.press(b::down, 12);
        rig.press(b::a, 90);
    }
    for (int k = 0; k < line; ++k) rig.press(b::down, 12);
    for (int i = 0; i < 2400 && rig.engine->demo().running() && lower(rig.engine->stage_name()) == "stagml11"; ++i) rig.step(i % 50 < 3 ? b::a : 0u);
}
constexpr int kLines[] = {0, 2, 4, 5}; // of 5, 10, 15 | 20, 25, 30

void list(const std::filesystem::path& data) {
    Rig rig(data, "exped_list");
    auto& e = *rig.engine;
    e.flags().clear();
    e.flags()[4] = e.flags()[501] = e.flags()[502] = 1;
    for (std::size_t i = 0; i < own::all().size(); ++i) {
        const auto& quest = own::all()[i];
        if (!check(rig.enter("stagml11", travel::kFirstPoint + vault::kPlace), "list: the lobby")) return;
        set_level(rig, 0, quest.level - 1);
        ask(rig, kLines[i]);
        check(rig.settle() && lower(e.stage_name()) == "stagml11" && !e.vault().active, std::string("list: a level too low for ") + quest.title);
        set_level(rig, 0, quest.level);
        ask(rig, kLines[i]);
        for (int k = 0; k < 1500 && (e.loading() || lower(e.stage_name()) != quest.stage); ++k) rig.step();
        check(lower(e.stage_name()) == quest.stage && own::current(e) == &quest && std::string_view(vault::title(e)) == quest.title, std::string("list: ") + quest.title + " opens");
        rig.settle();
    }
    if (!check(rig.enter("stagml11", travel::kFirstPoint + vault::kPlace), "list: the lobby")) return;
    set_level(rig, 0, 50);
    ask(rig, 6);
    check(rig.settle() && lower(e.stage_name()) == "stagml11" && rig.model()->control_enabled, "list: \"Not now.\" stands on the second page");
    ask(rig, 3);
    for (int k = 0; k < 1500 && (e.loading() || lower(e.stage_name()) != ember_crypt::kStage); ++k) rig.step();
    check(ember_crypt::active(e), "list: the Ember Crypt leads the second page");
}

void run(const std::filesystem::path& data, std::size_t which, int difficulty, int players) {
    const auto& quest = own::all()[which];
    const std::string who = std::string(quest.title) + ", difficulty " + std::to_string(difficulty) + ", " + std::to_string(players) + " players: ";
    Rig rig(data, ("exped_" + std::to_string(which) + std::to_string(difficulty)).c_str(), players);
    auto& e = *rig.engine;
    e.flags().clear();
    e.flags()[4] = e.flags()[501] = e.flags()[502] = e.flags()[quest.beaten] = 1; // the story: its boss is beaten, the opening scene not seen
    rig.sys().difficulty = difficulty;
    if (!check(rig.enter(quest.stage, own::kFirstEntry + int(which)), who + "enters")) return;
    rig.idle(60);
    check(own::current(e) == &quest && !e.flag_on(quest.beaten) && !e.demo().running() && rig.model()->control_enabled, who + "the story's progress is put aside, no scene of its own");
    for (int slot = 0; slot < players; ++slot) set_level(rig, slot, difficulty == 0 ? quest.level : difficulty == 1 ? 60 : 110);
    const auto* db = e.get<DatabaseManager>();
    for (const auto& w : quest.waves) {
        if (&w == &quest.waves.back()) break;
        std::map<int, int> met;
        std::string trouble;
        const bool ends = wave(rig, w, met, trouble);
        int count = 0;
        std::set<int> kinds(w.foes.begin(), w.foes.end()), came;
        for (const auto& [kind, n] : met) count += n, came.insert(kind);
        const int wanted = w.total + w.more * (players - 1);
        check(ends && trouble.empty() && count == wanted, who + w.generator + ": " + std::to_string(count) + " of " + std::to_string(wanted) + trouble);
        check(std::includes(kinds.begin(), kinds.end(), came.begin(), came.end()) && (w.total < int(w.foes.size()) || came == kinds), who + w.generator + " brings its own kinds");
        for (int i = 0; i < 1500 && e.demo().running(); ++i) rig.step(i % 40 < 3 ? b::a : 0u);
        rig.idle(20);
    }
    check(strangers(rig) == 0, who + "none of the floor's own enemies");
    // Somebody missing (couch): no fight; everybody there: the boss.
    const std::string hall(std::string_view(quest.boss_mat).substr(0, 6));
    const auto entry = field(rig, hall);
    if (check(entry.has_value(), who + "the boss's floor field")) put(rig, *entry);
    const auto& last = quest.waves.back();
    const auto is_boss = [&](const ModelCtrlManager::ModelRam* ram) { return own::foe(ram->record)->boss; };
    const auto bosses = [&] {
        auto all = living(rig);
        std::erase_if(all, [&](const auto* ram) { return !is_boss(ram); });
        return all;
    };
    for (int i = 0; i < 400 && bosses().empty(); ++i) {
        rig.step();
    }
    for (int i = 0; i < 1500 && e.demo().running(); ++i) rig.step();
    rig.idle(30);
    if (!check(int(bosses().size()) == last.total && rig.model()->control_enabled, who + "the boss, " + std::to_string(bosses().size()))) return;
    for (const auto* ram : bosses())
        check(ram->control_enabled && ram->hp == db->number("enemy", ram->record, "HPMAX") && ram->hp > 100, who + "with " + std::to_string(ram->hp) + " HP");
    if (quest.helpers >= 0) {
        bosses().front()->hp /= 2;
        rig.idle(90);
        check(int(living(rig).size()) == last.total + std::min(4, 1 + players) && e.vault().calls == 1, who + "at half his HP he calls " + std::to_string(living(rig).size() - 1));
    }
    std::array<std::size_t, 4> before{};
    for (int slot = 0; slot < players; ++slot) before[std::size_t(slot)] = rig.player(slot).devices.size() + rig.player(slot).bank_devices.size();
    int told = 0;
    const auto watch = [&](int steps) {
        for (int i = 0; i < steps; ++i) {
            rig.step();
            for (const auto& event : rig.events) told += event.kind == PortEvent::Kind::vault_reward;
        }
    };
    fell(rig, *bosses().front());
    if (last.total > 1) {
        watch(240);
        check(told == 0 && bosses().size() == 1, who + "one brother falls, the other fights on");
        fell(rig, *bosses().front());
    }
    for (int i = 0; i < 25 && told < players; ++i) watch(60);
    check(told == players, who + "everybody's reward is told, " + std::to_string(told));
    for (int slot = 0; slot < players; ++slot)
        check(rig.player(slot).devices.size() + rig.player(slot).bank_devices.size() == before[std::size_t(slot)] + 1, who + "one reward each");
    check(rig.settle() && e.flag_on(quest.beaten) && living(rig).empty(), who + "control is back, no helper stays");
    // The way on leads home.
    const auto out = field(rig, "matz02");
    if (check(out.has_value(), who + "the way on")) put(rig, *out);
    for (int i = 0; i < 1500 && lower(e.stage_name()) != "stagml11"; ++i) rig.step(i > 60 && i % 60 < 3 ? b::a : 0u);
    check(lower(e.stage_name()) == "stagml11" && rig.settle(), who + "the way on leads home");
    check(!e.vault().active && e.flag_on(quest.beaten) && !e.flag_on(own::kSceneFlag) && !e.flag_on(own::kGuardFlag), who + "the story's own progress is back");
}

void state(const std::filesystem::path& data, std::size_t which) {
    const auto& quest = own::all()[which];
    const std::string who = std::string("state, ") + quest.title + ": ";
    Rig rig(data, ("exped_replay" + std::to_string(which)).c_str(), 2);
    rig.engine->flags().clear();
    rig.keep_prints = true;
    rig.engine->special().gauge = {70, 100, 0, 0};
    if (!check(rig.enter(quest.stage, own::kFirstEntry + int(which)), who + "enters")) return;
    for (int i = 0; i < 700; ++i) rig.step(i % 30 < 3 ? b::a : 0u, false, i / 120 % 2);
    const auto snapshot = *rig.engine->stage_snapshot();
    const auto steps = rig.log;
    check(snapshot.skill_gauge[0] == 70 && snapshot.skill_gauge[1] == 100, who + "the skill gauges are in the save state");
    const int different = rig.replay_differences(snapshot, steps, rig.load_drawn);
    check(different == 0, who + "a loaded state plays the same, " + std::to_string(different) + " steps differ");
    check(own::current(*rig.engine) == &quest, who + "still there");
}

// LAN: two machines with the same pads end every step alike, the boss's hall too.
void lockstep(const std::filesystem::path& data, std::size_t which) {
    const auto& quest = own::all()[which];
    const std::string who = std::string("lockstep, ") + quest.title + ": ";
    std::array<std::vector<std::uint64_t>, 2> prints;
    for (auto& mine : prints) {
        Rig rig(data, ("exped_lock" + std::to_string(which)).c_str(), 2);
        rig.engine->flags().clear();
        if (!check(rig.enter(quest.stage, own::kFirstEntry + int(which)), who + "enters")) return;
        for (int slot = 0; slot < 2; ++slot) set_level(rig, slot, 40);
        const auto walk = [&](int steps) {
            for (int i = 0; i < steps; ++i) {
                rig.step(i % 24 < 3 ? b::a : 0u, false, i / 240 % 2);
                mine.push_back(rig.engine->net_fingerprint());
            }
        };
        Packet start;
        start.strings = {quest.waves[0].generator};
        rig.engine->messenger().send(*rig.engine, "GENERATER", std::nullopt, -1, "START", start);
        walk(400);
        if (const auto entry = field(rig, std::string_view(quest.boss_mat).substr(0, 6))) put(rig, *entry);
        bool there = false; // (two of level 40 are quick with the first of them)
        for (int i = 0; i < 70; ++i) {
            walk(20);
            for (const auto* ram : living(rig)) there = there || own::foe(ram->record)->boss;
        }
        check(there, who + "with the boss");
    }
    check(!prints[0].empty() && prints[0] == prints[1], who + "every step alike");
}

void looks(const std::filesystem::path& data) {
    using namespace dw4::game;
    const auto hue = [](own::Look look, std::array<std::uint8_t, 3> from) { return foe_colour(look, from); };
    const std::array<std::uint8_t, 3> green{70, 140, 60}, purple{150, 60, 170}, metal{110, 115, 125}, fur{110, 60, 25};
    auto c = hue(own::Look::snow_goburimon, green);
    check(c[2] > c[0] + 25 && c[2] > 150, "looks: SnowGoburimon is light blue");
    c = hue(own::Look::shamamon, green);
    check(c[0] > c[1] + 50 && c[1] > c[2], "looks: Shamamon is dark orange");
    c = hue(own::Look::hyogamon, green);
    check(c[2] > c[0] + 25, "looks: Hyogamon is light blue");
    c = hue(own::Look::fugamon, green);
    check(c[0] > c[1] + 50 && c[1] > c[2], "looks: Fugamon is dark orange");
    c = hue(own::Look::geremon, green);
    check(c[0] > 120 && c[1] > 90 && c[2] < c[1] / 2 + 20, "looks: Geremon is yellow");
    c = hue(own::Look::akatorimon, purple);
    check(c[0] > 150 && c[1] < 60 && c[2] < 70, "looks: Akatorimon's crest is red");
    c = hue(own::Look::skull_mammothmon, metal);
    check(c[0] > 150 && c[2] < c[0] / 2, "looks: SkullMammothmon's helmet is golden");
    c = hue(own::Look::skull_mammothmon, fur);
    check(c[0] - c[2] < 60, "looks: and the rest of the skull is bone");
    if (data.empty()) return;
    // In the picture of a real wave: every enemy dressed, the shadows too.
    for (std::size_t which = 0; which < own::all().size(); ++which) {
        const auto& quest = own::all()[which];
        Rig rig(data, ("exped_looks" + std::to_string(which)).c_str());
        rig.engine->flags().clear();
        if (!check(rig.enter(quest.stage, own::kFirstEntry + int(which)), "looks: enters")) return;
        if (const auto entry = field(rig, std::string_view(quest.boss_mat).substr(0, 6))) put(rig, *entry);
        FoeLooks made;
        std::vector<DrawItem> items;
        ShadowFrame shadow;
        FrameCamera camera;
        Vec4f clear;
        int dressed = 0, bones = 0;
        for (int i = 0; i < 700; ++i) {
            rig.step();
            if (i % 20) continue;
            rig.engine->render(items, camera, clear, &shadow);
            made.replace(*rig.engine, items, shadow);
            dressed = std::max(dressed, made.recoloured() + made.pagumon());
            bones = std::max(bones, made.skeletons());
            for (const auto& item : items)
                if (item.geometry && !item.geometry->valid) check(false, "looks: a part without a mesh");
        }
        check(dressed >= quest.waves.back().total && bones == (which == 3 ? 1 : 0), std::string("looks: ") + quest.title + "'s boss is dressed");
    }
}

} // namespace

int main(int argc, char** argv) {
    const auto data = test_data(argc, argv);
    const std::string part = argc > 2 ? argv[2] : "";
    const auto wants = [&](const std::string& name) { return part.empty() || part == name; };
    if (wants("looks")) looks(data);
    if (data.empty()) return finish("expeditions (colours only, no game data)");
    if (wants("list")) list(data);
    for (std::size_t i = 0; i < own::all().size(); ++i) {
        const std::string n = std::to_string(own::all()[i].level);
        if (wants("normal" + n)) run(data, i, 0, 1);
        if (wants("hard" + n)) run(data, i, 1, 2);
        if (wants("veryhard" + n)) run(data, i, 2, 4);
        if (wants("state" + n)) state(data, i);
        if (wants("lockstep" + n)) lockstep(data, i);
    }
    return finish("expeditions");
}
