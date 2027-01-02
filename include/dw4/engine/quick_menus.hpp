#pragma once

// The game's own windows. Shops and Security Holes share the same rules for
// what a player can sell, the price and the actual transfer.
#include "dw4/engine/managers.hpp"
#include "dw4/engine/play_rule.hpp"

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

namespace dw4::engine::quick_menus {

inline bool enabled(const Engine& engine) { return (engine.play_rules() & play_rule::kQuickMenus) != 0; }

// Only a menu or cursor advances its own action clock twice. No world actors,
// stage fades, input timers or shared HUD indicators.
bool window_model(std::string_view name);
void advance(Engine& engine, ActionManager::ActionRam& ram);

// Y toggles between everything that fits and zero. The editor supplies the
// limit for this direction (or the junk shop's donation).
inline int all_bits(int amount, int amount_max) { return amount_max > 0 && amount != amount_max ? amount_max : 0; }

struct Sale {
    int price{};
    bool allowed{};
};
Sale quote(Engine& engine, int player, int index);
bool sell(Engine& engine, int player, int index);

// The folder lines the L button marks, to sell, break or give in one go. A
// mark holds for that very copy on that very line: a folder that changed
// behind the window (a partner's gift, a sale) drops the ones it moved.
struct Marks {
    std::vector<std::pair<int, std::uint32_t>> lines;
    bool has(int index) const {
        return std::any_of(lines.begin(), lines.end(), [&](const auto& line) { return line.first == index; });
    }
    void toggle(int index, const ItemDevice& device) {
        if (has(index)) std::erase_if(lines, [&](const auto& line) { return line.first == index; });
        else lines.emplace_back(index, device.pack());
    }
    // The marked lines, the last first, so taking one away moves no other.
    std::vector<int> down(const std::vector<ItemDevice>& devices) const {
        std::vector<int> out;
        for (const auto& [index, copy] : lines)
            if (index >= 0 && index < int(devices.size()) && devices[std::size_t(index)].pack() == copy) out.push_back(index);
        std::sort(out.begin(), out.end(), std::greater<>());
        return out;
    }
};

// Folder and bank have different capacities but share the game's sort order.
void sort_folder(GameSystem::PlayerSlot& player, bool favorites_first);
void sort_bank(GameSystem::PlayerSlot& player);

} // namespace dw4::engine::quick_menus
