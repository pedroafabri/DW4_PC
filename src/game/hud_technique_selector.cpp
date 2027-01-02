#include "hud_technique_selector.hpp"

#include "hud_next_level.hpp" // the capitals' box in the font's cells
#include "hud_value_line.hpp"

#include "dw4/i18n/game_text.hpp"

#include <algorithm>
#include <utility>

namespace dw4::game {
namespace {
engine::Vec4f faded(engine::Vec4f colour, float alpha, float brightness = 1) {
    return {colour.x * brightness, colour.y * brightness, colour.z * brightness, colour.w * alpha};
}
// (Flat and see-through, as the weapon window's parts.)
void add(std::vector<HudInsert>& out, const engine::Node* node, engine::DrawItem item) {
    auto& s = item.state;
    if (s.blend_enabled) s.depth_write = false;
    s.blend_enabled = true;
    s.blend_src = 4;
    s.blend_dst = 5;
    s.alpha_test = false;
    out.push_back({node, std::move(item)});
}
engine::Vec4f element_colour(std::string_view element) {
    if (element == "fire") return {1, 0.55f, 0.35f, 1};
    if (element == "ice") return {0.5f, 0.85f, 1, 1};
    if (element == "thunder") return {1, 0.9f, 0.35f, 1};
    if (element == "dark") return {0.8f, 0.6f, 1, 1};
    if (element == "poison") return {0.65f, 0.95f, 0.45f, 1};
    return {0.9f, 0.9f, 0.9f, 1};
}
constexpr engine::Vec4f kFavourite{1, 0.82f, 0.25f, 1};
constexpr std::string_view kNone = "No techniques yet";
} // namespace

std::string_view technique_short_name(std::string_view name) {
    const auto space = name.find(' ');
    return space == name.npos || space + 1 >= name.size() ? name : name.substr(space + 1);
}

void TechniqueSelectorHud::show(int slot, const ControlScheme::Selector& selector, int row, const std::vector<int>& rows,
                                const SchemeOptions& options) {
    if (slot < 0 || slot > 3) return;
    auto& window = windows_[std::size_t(slot)];
    window.opened = selector.opened;
    window.until = selector.techniques ? selector.until : -1;
    window.row = row;
    window.rows = rows;
    window.options = options;
}

bool TechniqueSelectorHud::open(double now) const {
    return std::any_of(windows_.begin(), windows_.end(), [now](const Window& window) { return now < window.until; });
}

void TechniqueSelectorHud::collect(const HudContext& hud, std::vector<HudInsert>& inserts) {
    if (!open(hud.now)) return;
    const auto* numbers = hud.engine.get<engine::NumberCtrlManager>();
    const auto* sys = hud.engine.get<engine::GameSystem>();
    const auto* db = hud.engine.get<engine::DatabaseManager>();
    const auto* font = game_font(hud.engine);
    if (!numbers || !sys || !db || !font || !font->binding) return;
    const auto capital = font->glyphs.find(U'L');
    if (capital == font->glyphs.end() || capital->second.height <= 0) return;
    const auto& cap = capital->second;
    const WeaponWindowLook look;
    for (int slot = 0; slot < 4; ++slot) {
        auto& window = windows_[std::size_t(slot)];
        if (hud.now >= window.until || weapon_window_blocked(hud.engine, slot)) continue;
        const float alpha = weapon_window_alpha(hud.now, window.opened, window.until);
        const auto* node = numbers->geometry_node("hpnm", slot);
        const auto* found = drawn_item(hud.items, node);
        if (!found || alpha <= 0) continue;
        const engine::DrawItem anchor = *found;
        if (const auto* digits = numbers->geometry_node("questnm0", slot))
            if (const auto* counter = drawn_item(hud.items, digits); counter && counter > found) node = digits;
        std::uint64_t instance = 0x54534C00; // ("TSL")
        const auto rect = [&](const PanelBox& box, const engine::Vec4f& colour) { add(inserts, node, panel_rect(anchor, box, faded(colour, alpha), instance++)); };
        // `align` 0 left, 1 middle, 2 right of the room between the two edges.
        const auto text = [&](std::size_t at, std::string_view english, float left, float right, float foot, float height, int align,
                              const engine::Vec4f& colour) {
            auto& t = window.texts[at];
            if (t.key != english || t.text.empty()) {
                t.key = english;
                auto shown = shown_weapon_name(hud.engine, *font, engine::decode_game_text(english));
                t.text = std::move(shown.text);
                t.x_scale = shown.x_scale;
            }
            if (t.text.empty()) return;
            const float k = height / (cap.height * (kCapTop - kCapBottom));
            float scale = t.x_scale, width = text_width(*font, t.text) * k * scale;
            if (width > right - left) {
                scale *= (right - left) / width;
                width = right - left;
            }
            const float x = align == 0 ? left : align == 1 ? (left + right - width) / 2 : right - width;
            add(inserts, node, panel_text(anchor, t.line.get(*font, t.text, scale), *font, x, foot - (cap.y_offset + cap.height * kCapBottom) * k, k,
                                          faded(colour, alpha), instance++));
        };
        rect({look.left, look.bottom, look.right, look.top}, look.back);
        const int count = int(window.rows.size());
        const float left = look.left + look.text_left, right = look.right - look.text_left;
        if (count == 0 || window.row < 0) {
            text(3, kNone, left, right, look.cell_foot + 12, look.cap_height, 1, look.text);
            continue;
        }
        const int at = int(std::find(window.rows.begin(), window.rows.end(), window.row) - window.rows.begin()) % count;
        const int mp = sys->players[std::size_t(slot)].mp;
        for (int place = 0; place < 3; ++place) {
            const auto box = weapon_cell_box(look, place);
            // (Two techniques: the other one stands on the right only.)
            const bool shown = place == 1 || (place == 2 ? count > 1 : count > 2);
            rect(box, shown ? look.cell : look.empty);
            if (!shown) continue;
            const int row = window.rows[std::size_t((at + place - 1 + count) % count)];
            const bool payable = mp >= db->number("pcTech", row, "MP").value_or(0);
            const std::string name = db->text("pcTech", row, "NAME");
            text(std::size_t(place), technique_short_name(name), box.left + 3, box.right - 3, box.bottom + 13, place == 1 ? 8.0f : 7.0f, 1,
                 faded(element_colour(db->text("pcTech", row, "ZOKUSEI")), place == 1 ? 1.0f : 0.8f, payable ? 1.0f : look.dim + 0.15f));
            if (const int family = technique_family(row); family >= 0 && (window.options.favourites >> family & 1u))
                rect({box.left + 3, box.top - 7, box.left + 7, box.top - 3}, kFavourite);
            if (place != 1) continue;
            const float f = look.frame;
            rect({box.left, box.top - f, box.right, box.top}, look.bright);
            rect({box.left, box.bottom, box.right, box.bottom + f}, look.bright);
            rect({box.left, box.bottom + f, box.left + f, box.top - f}, look.bright);
            rect({box.right - f, box.bottom + f, box.right, box.top - f}, look.bright);
        }
        const int cost = db->number("pcTech", window.row, "MP").value_or(0);
        text(3, db->text("pcTech", window.row, "NAME"), left, right, look.text_foot, look.cap_height, 0, look.text);
        text(4, "MP " + std::to_string(cost), left, left + 60, look.info_foot, look.info_height, 0,
             mp >= cost ? engine::Vec4f{0.6f, 0.85f, 1, 1} : engine::Vec4f{1, 0.5f, 0.4f, 1});
        text(5, std::to_string(at + 1) + " - " + std::to_string(count), right - 50, right, look.info_foot, look.info_height, 2, look.text);
    }
}

void TechniqueSelectorHud::mark_favourites(const HudContext& hud, std::uint32_t favourites, std::vector<HudInsert>& inserts) const {
    const auto* windows = hud.engine.get<engine::SubWindowManager>();
    const auto* sys = hud.engine.get<engine::GameSystem>();
    const int slot = windows ? windows->techniques_player(hud.engine.view_slot()) : -1;
    if (!sys || slot < 0 || slot > 3 || favourites == 0) return;
    const auto& rows = sys->players[std::size_t(slot)].wazalist;
    std::uint64_t instance = 0x54464100;
    value_line::names(hud, [&](const auto& anchor, const auto& font, const auto& line) {
        if (line.layer != "STWINFONT14" || line.name.size() != 7 || !line.name.starts_with("font00")) return;
        const auto i = std::size_t(line.name.back() - '0');
        if (i >= rows.size()) return;
        const int family = technique_family(rows[i]);
        if (family < 0 || !(favourites >> family & 1u)) return;
        const float h = font.line_height > 0 ? font.line_height : 0.28f;
        add(inserts, anchor.node, panel_rect(anchor, {6.04f * h, 0.28f * h, 6.32f * h, 0.56f * h}, kFavourite, instance++));
    });
}

} // namespace dw4::game
