#pragma once

// The selector of the new controls (control_scheme.hpp) while it shows the
// techniques: the one in use in the middle, its neighbours beside it, its
// name, MP and place in the list. It stands where the weapon window does and
// never with it. And the marks of the favourites on START's technique page.
// Presentation only (hud_insert.hpp).
#include "control_scheme.hpp"
#include "hud_weapon_window.hpp"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace dw4::game {

// "Petty Fire" -> "Fire": the technique without its rank.
std::string_view technique_short_name(std::string_view name);

class TechniqueSelectorHud {
public:
    // Before collect: a pad's selector for the player's panel.
    void show(int slot, const ControlScheme::Selector& selector, int row, const std::vector<int>& rows, const SchemeOptions& options);
    void collect(const HudContext& hud, std::vector<HudInsert>& inserts);
    void mark_favourites(const HudContext& hud, std::uint32_t favourites, std::vector<HudInsert>& inserts) const;
    bool open(double now) const;
    void reset() { *this = {}; }

private:
    struct Text {
        std::string key;
        std::u16string text;
        float x_scale = 1;
        GameTextLine line;
    };
    struct Window {
        double opened = -1, until = -1;
        int row = -1;
        std::vector<int> rows;
        SchemeOptions options;
        std::array<Text, 6> texts; // three cells, the name, MP, the place
    };
    std::array<Window, 4> windows_{};
};

} // namespace dw4::game
