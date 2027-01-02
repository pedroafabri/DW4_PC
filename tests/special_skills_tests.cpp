// This fork's special skills (dw4/engine/special_skills.hpp): the gauge fills
// by hits and empties by the key, Baby Flame strikes ahead, Veemon Punch all
// round, and a save state or a LAN partner plays them the same.
#include "comfort_rig.hpp"

#include "skill_flames.hpp"

#include "dw4/engine/expeditions.hpp"
#include "dw4/engine/special_skills.hpp"

using namespace comfort;
using namespace dw4::engine;

namespace {

void as(Rig& rig, int slot, const char* form) { rig.player(slot).digimon = form; }
bool enter(Rig& rig) {
    rig.engine->flags().clear();
    if (!rig.enter("dng101b2", expeditions::kFirstEntry)) return false;
    rig.idle(40);
    return true;
}
// A target that stands still where it is put, `ahead` before the player and `side` to the right.
ModelCtrlManager::ModelRam* target(Rig& rig, int index, float ahead, float side) {
    auto& e = *rig.engine;
    const auto& m = rig.model()->node->matrix;
    Packet p;
    p.vectors = {Vec3f{m(3, 0) + m(2, 0) * ahead + m(0, 0) * side, m(3, 1), m(3, 2) + m(2, 2) * ahead + m(0, 2) * side}, Vec3f{0, 0, 0}};
    p.strings.emplace_back("SQ_WAIT");
    p.ints = {expeditions::record_of(0, 0), 30000};
    e.messenger().send(e, "MODELCTRL", "e_goburi", index, "GENERATE", p);
    return e.get<ModelCtrlManager>()->find("e_goburi", index);
}
void freeze(ModelCtrlManager::ModelRam& ram) { ram.control_enabled = true; }

void gauge(Rig& rig) {
    auto& e = *rig.engine;
    auto& state = e.special();
    check(state.gauge[0] == 0, "gauge: empty at first");
    rig.press(b::skill, 20);
    check(state.casts[0].skill == special::none && rig.model()->seq_name == "SQ_WAIT", "gauge: the key does nothing before it is full");
    for (int i = 0; i < 19; ++i) special::charge(e, 0, 10000);
    check(state.gauge[0] == 95, "gauge: five for each hit");
    for (int i = 0; i < 3; ++i) special::charge(e, 0, 40001);
    check(state.gauge[0] == special::kFull, "gauge: full at a hundred, techniques count");
    state.gauge[0] = 40;
    special::charge(e, 0, special::kFlameKind);
    check(state.gauge[0] == 40, "gauge: the skill does not charge itself");
    // A real blow.
    state.gauge[0] = 0;
    auto* foe = target(rig, 0, 9, 0);
    const int before = foe->hp;
    for (int i = 0; i < 12 && foe->hp == before; ++i) rig.press(b::a, 60);
    check(foe->hp < before && state.gauge[0] >= special::kPerHit, "gauge: a real blow fills it, now " + std::to_string(state.gauge[0]));
    foe->hp = 0;
}

void flame(const std::filesystem::path& data) {
    Rig rig(data, "skill_flame");
    if (!check(enter(rig), "flame: the floor")) return;
    check(rig.model()->info_name == "p_agumon", "flame: as Agumon");
    gauge(rig);
    rig.idle(200);
    auto& e = *rig.engine;
    // Turn to the free side of the room first: the entry looks along it.
    auto* near = target(rig, 1, 16, 0);
    auto* far = target(rig, 2, 40, 4);
    auto* behind = target(rig, 3, -18, 0);
    auto* beside = target(rig, 4, 4, 28);
    for (auto* ram : {near, far, behind, beside}) freeze(*ram);
    e.special().gauge[0] = special::kFull;
    dw4::game::SkillFlames looks;
    std::vector<DrawItem> items;
    FrameCamera camera;
    Vec4f clear;
    ShadowFrame shadow;
    int puffs = 0, hits = 0, open = 0, last = near->hp;
    const auto hold = [&] { // (they stay where they are, whatever their minds say)
        for (auto* ram : {near, far, behind, beside}) ram->ai_maps = nullptr;
    };
    hold();
    rig.step(b::skill);
    check(e.special().gauge[0] == 0 && e.special().casts[0].skill == special::baby_flame && rig.model()->seq_name == "SQ_WAZA", "flame: the key empties the gauge and he breathes");
    for (int i = 0; i < 90; ++i) {
        rig.step();
        open += i > 1 && rig.model()->seq_name == "SQ_WAZA" && !(rig.model()->muteki > 0);
        hits += near->hp < last;
        last = near->hp;
        if (i % 10) continue;
        e.render(items, camera, clear, &shadow);
        looks.add(e, items, camera);
        puffs = std::max(puffs, looks.puffs());
    }
    std::cout << "flame: near " << 30000 - near->hp << ", far " << 30000 - far->hp << ", behind " << 30000 - behind->hp << ", beside " << 30000 - beside->hp << '\n';
    check(near->hp < 30000 && far->hp < 30000, "flame: strikes everybody ahead, near and far");
    check(behind->hp == 30000 && beside->hp == 30000, "flame: nobody behind or beside him");
    check(hits == 1, "flame: once each, " + std::to_string(hits));
    check(open == 0 && rig.model()->muteki == 0, "flame: nothing hurts him while he breathes, and only then");
    check(puffs > 40, "flame: seen, " + std::to_string(puffs) + " puffs");
    check(e.special().casts[0].skill == special::none && rig.model()->seq_name == "SQ_WAIT" && rig.model()->control_enabled, "flame: over, he stands");
    // Its strength against the weapon's, and by the resistance to fire.
    const auto* db = e.get<DatabaseManager>();
    const int weak = expeditions::record_of(6, 0), strong = expeditions::record_of(5, 0); // SnowGoburimon, Akatorimon
    check(db->number("enemy", weak, "RES_FIRE") == 50 && special::damage(e, 100, special::kFlameKind, weak) == 435 && special::damage(e, 100, special::kFlameKind, strong) == 195 &&
              special::damage(e, 100, special::kPunchKind, weak) == 150,
          "flame: more on ice, less on fire; the punch one and a half times the weapon");
}

void punch(const std::filesystem::path& data) {
    Rig rig(data, "skill_punch");
    as(rig, 0, "p_vmon");
    if (!check(enter(rig) && rig.model()->info_name == "p_vmon", "punch: as V-mon")) return;
    auto& e = *rig.engine;
    std::array<ModelCtrlManager::ModelRam*, 5> all{target(rig, 0, 12, 0), target(rig, 1, -12, 0), target(rig, 2, 0, 12), target(rig, 3, 0, -12), target(rig, 4, 45, 0)};
    for (auto* ram : all) ram->ai_maps = nullptr;
    e.special().gauge[0] = special::kFull;
    rig.step(b::skill);
    check(e.special().gauge[0] == 0 && rig.model()->seq_name == "SQ_ATCK2", "punch: the key starts the spin");
    std::array<int, 5> hits{}, last{};
    last.fill(30000);
    for (int i = 0; i < 100; ++i) {
        rig.step();
        for (std::size_t k = 0; k < all.size(); ++k) {
            hits[k] += all[k]->hp < last[k];
            last[k] = all[k]->hp;
        }
    }
    for (std::size_t k = 0; k < 4; ++k) check(hits[k] >= 1 && hits[k] <= 3, "punch: hits all round him, side " + std::to_string(k) + " " + std::to_string(hits[k]) + " times, " + std::to_string(30000 - last[k]));
    check(hits[4] == 0, "punch: not from afar");
    check(e.special().casts[0].skill == special::none && rig.model()->control_enabled, "punch: over");
    // Others have none yet, and the lobby has none.
    check(special::skill_of("p_dorumon") == special::none && special::skill_of("p_wargrey") == special::none, "punch: other Digimon have no skill yet");
    if (check(rig.enter("stagml11", 0), "punch: the lobby")) {
        e.special().gauge[0] = special::kFull;
        rig.press(b::skill, 20);
        check(e.special().gauge[0] == special::kFull && !special::allowed(e), "punch: no skill in the lobby, the gauge stays");
    }
}

void together(const std::filesystem::path& data) {
    std::array<std::vector<std::uint64_t>, 2> prints;
    for (auto& mine : prints) {
        Rig rig(data, "skill_lock", 2);
        as(rig, 1, "p_vmon");
        rig.keep_prints = true;
        rig.engine->special().gauge = {special::kFull, special::kFull, 0, 0};
        if (!check(enter(rig), "together: the floor")) return;
        int casts = 0;
        for (int i = 0; i < 500; ++i) {
            auto pads = rig.pads();
            if (i % 200 == 40) pads[0].buttons = b::skill;
            if (i % 200 == 90) pads[1].buttons = b::skill;
            rig.step(pads);
            for (const auto& cast : rig.engine->special().casts) casts += cast.age == 1;
            mine.push_back(rig.engine->net_fingerprint());
        }
        check(casts == 2, "together: both use theirs once, " + std::to_string(casts));
        const auto snapshot = *rig.engine->stage_snapshot();
        const auto steps = rig.log;
        const int different = rig.replay_differences(snapshot, steps, rig.load_drawn);
        check(snapshot.skill_gauge[0] == special::kFull && different == 0, "together: a loaded state plays the same, " + std::to_string(different) + " steps differ");
    }
    check(!prints[0].empty() && prints[0] == prints[1], "together: every step alike");
}

} // namespace

int main(int argc, char** argv) {
    const auto data = test_data(argc, argv);
    check(special::skill_of("p_agumon") == special::baby_flame && special::skill_of("p_vmon") == special::veemon_punch, "Agumon and V-mon have theirs");
    if (data.empty()) return finish("special_skills (no game data)");
    flame(data);
    punch(data);
    together(data);
    return finish("special_skills");
}
