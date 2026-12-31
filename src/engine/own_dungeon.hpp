#pragma once

// Private to this fork's own dungeons (platinum_vault.cpp, ember_crypt.cpp).
#include "keeper_talk.hpp"
#include "dw4/engine/engine.hpp"
#include "dw4/engine/managers.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dw4::engine::own_dungeon {

inline int difficulty(const Engine& e) {
    const auto* sys = e.get<GameSystem>();
    return sys ? std::clamp(sys->difficulty, 0, 2) : 0;
}
inline bool anybody_lives(const Engine& e) {
    const auto* sys = e.get<GameSystem>();
    return sys && std::any_of(sys->players.begin(), sys->players.end(), [](const auto& p) { return p.joined && p.hp > 0; });
}
inline void command(Engine& e, const char* category, std::optional<std::string> name, int index, const char* what, std::vector<std::string> strings = {}) {
    Packet p;
    for (const auto& s : strings) parse_packet_arguments(s, p);
    e.messenger().send(e, category, std::move(name), index, what, p);
}
// The mat whose script runs holds everybody.
inline bool everybody_on(Engine& e) {
    auto* mats = e.get<MatCtrlManager>();
    std::vector<Lua4Value> out;
    return mats && mats->script_call(e, "MATisAllPlayer", {}, out) && !out.empty() && out[0].type() == Lua4Type::Number && out[0].as_number() == 1;
}
inline void mat_off(Engine& e) {
    const Lua4Value off = Lua4Value::number(0);
    std::vector<Lua4Value> out;
    if (auto* mats = e.get<MatCtrlManager>()) mats->script_call(e, "MATsetRun", std::span<const Lua4Value>(&off, 1), out);
}
// funcOpenDigimonInfoWin: name, kind, attack, a line about the boss.
void introduce(keeper::Talk& t, const std::array<std::string, 4>& words);
// Everybody's reward of a victory (platinum_vault::rewards), and the lines that tell it.
std::vector<std::string> hand_out(Engine& e);

} // namespace dw4::engine::own_dungeon
