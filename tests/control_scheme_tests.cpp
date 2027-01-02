// The new controls (src/game/control_scheme.hpp): what each button becomes in
// play and in a window, the selector, the double tap, the camera's angles, and
// on the game data what the simulation makes of them.
#include "comfort_rig.hpp"
#include "control_scheme.hpp"
#include "settings.hpp"

#include "dw4/engine/security_hole.hpp"

#include <numbers>
#include <set>

using namespace comfort;
using namespace dw4::game;
namespace c = dw4::pad_command;

namespace {

SchemeView field() {
    SchemeView view;
    view.play = true;
    view.stage = "dng102b1";
    view.techniques = {0, 11, 40};
    return view;
}
dw4::PadSample pad(std::uint32_t buttons) {
    dw4::PadSample sample;
    sample.connected = true;
    sample.buttons = buttons;
    return sample;
}
struct Player {
    ControlScheme scheme;
    SchemeOptions options;
    double now = 10;
    dw4::PadSample step(std::uint32_t buttons, const SchemeView& view, dw4::PadStick right = {}) {
        auto sample = pad(buttons);
        sample.right = right;
        now += 1 / 60.0;
        scheme.step(0, sample, view, options, now);
        return sample;
    }
    dw4::PadSample press(std::uint32_t buttons, const SchemeView& view) {
        const auto out = step(buttons, view);
        step(0, view);
        return out;
    }
};

void buttons() {
    const auto view = field();
    Player p;
    check(p.press(b::a | b::x | b::b | b::l | b::z | b::start, view).buttons == (b::a | b::x | b::b | b::l | b::z | b::start), "the others stay");
    check(p.press(b::skill, view).buttons == b::skill, "the special skill");
    auto out = p.press(kHpDisk, view);
    check(out.buttons == 0 && out.command == c::heal, "an HP disk");
    out = p.press(kMpDisk, view);
    check(out.buttons == 0 && out.command == c::mana, "an MP disk");
    p.options.strong_disks = p.options.heal_technique = true;
    check(p.press(kHpDisk, view).command == (c::heal | c::strong | c::technique) && p.press(kMpDisk, view).command == (c::mana | c::strong),
          "the order and the technique first");
    p.step(kHpDisk, view);
    check(p.step(kHpDisk, view).command == 0, "held: once");
    p.step(0, view);
    // A window: the original's buttons.
    auto window = view;
    window.play = false;
    check(p.press(kMpDisk, window).buttons == b::l && p.press(kHpDisk, window).buttons == b::z && p.press(b::skill, window).buttons == b::r &&
              p.press(b::y | b::up, window).buttons == (b::y | b::up),
          "a window has L, Z, R, Y and the D-pad");
    // Held over the change: it keeps what it was.
    p.step(kHpDisk, view);
    check(p.step(kHpDisk, window).buttons == 0, "pressed in play it is no button of the window");
    p.step(0, window);
    p.step(b::y, window);
    check(p.step(b::y, view).command == 0, "pressed in the window it casts nothing");
    p.step(0, view);
    // The classic controls: as they came, but for a bound disk button.
    p.options = {};
    p.options.classic = true;
    check(p.press(b::up | b::y | b::r, view).buttons == (b::up | b::y | b::r) && p.press(kHpDisk, view).command == c::heal, "classic");
}

// A where a disk of the place is offered.
void spots() {
    auto view = field();
    Player p;
    for (const auto& [spot, command] : {std::pair{SpotDisk::gate, c::gate}, std::pair{SpotDisk::raise, c::raise}}) {
        view.spot = spot;
        view.spot_held = true;
        auto out = p.step(b::a, view);
        check(out.command == command && out.buttons == 0 && p.scheme.spot(0) == spot && p.scheme.spot_held(0), "A uses the disk");
        auto window = view;
        window.play = false;
        out = p.step(b::a, window);
        check(out.command == 0 && out.buttons == 0 && p.scheme.spot(0) == SpotDisk::none, "held, it is no A of the question");
        p.step(0, window);
        check(p.press(b::a, window).buttons == b::a, "pressed again it is");
        view.spot_held = false;
        out = p.press(b::a, view);
        check(out.command == 0 && out.buttons == b::a, "without the disk it attacks");
    }
    p.options.classic = true;
    view.spot_held = true;
    check(p.press(b::a, view).buttons == b::a && p.scheme.spot(0) == SpotDisk::none, "the classic controls have none of it");
}

void selector() {
    const auto view = field();
    Player p;
    check(p.press(b::right, view).buttons == b::right, "closed it starts with the weapons");
    check(p.scheme.selector(0).open(p.now), "and shows");
    p.now += 5;
    check(p.press(b::up, view).buttons == 0 && !p.scheme.selector(0).techniques && p.scheme.selector(0).weapons_asked, "up opens the weapons");
    p.press(b::up, view);
    check(p.scheme.selector(0).techniques, "again: the techniques");
    check(p.press(b::y, view).command == c::cast + 0, "the first is chosen");
    check(p.press(b::right, view).buttons == 0 && p.press(b::y, view).command == c::cast + 11, "right: the second");
    p.press(b::left, view);
    p.press(b::left, view);
    check(p.press(b::y, view).command == c::cast + 40, "left goes round");
    p.now += 5;
    check(!p.scheme.selector(0).open(p.now), "it closes by itself");
    p.press(b::right, view);
    check(p.scheme.technique(0, view, p.options) == 0 && p.scheme.selector(0).open(p.now), "left and right open it where it was");
    // A higher rank of the same technique stays chosen; favourites.
    auto grown = view;
    grown.techniques = {1, 11, 40};
    check(p.scheme.technique(0, grown, p.options) == 1, "its next rank");
    p.options.favourites_only = true;
    check(selector_techniques(view.techniques, p.options).size() == 3, "no favourite: all");
    p.options.favourites = 1u << 8 | 1u << 2;
    check(selector_techniques(view.techniques, p.options) == std::vector<int>({11, 40}), "the favourites");
    check(p.scheme.technique(0, view, p.options) == 11, "the chosen one is one of them");
    auto none = view;
    none.techniques.clear();
    check(p.press(b::y, none).command == 0 && p.press(b::right, none).buttons == 0, "no technique at all");
    // The disk list takes the D-pad's up and down.
    auto panel = view;
    panel.panel = true;
    check(p.press(b::up, panel).buttons == b::up && p.press(b::down, panel).buttons == b::down && p.press(b::left, panel).buttons == 0, "the list");
    // START's page marks a favourite.
    auto page = view;
    page.play = false;
    page.page_row = 42;
    check(p.scheme.take_favourite() == -1, "nothing marked");
    p.press(b::y, page);
    check(p.scheme.take_favourite() == 8 && p.scheme.take_favourite() == -1, "Y marks the technique under the cursor, once");
}

void spin() {
    const auto view = field();
    Player p;
    check(p.press(b::b, view).buttons == b::b, "the first press guards");
    auto out = p.step(b::b, view);
    check(out.command == c::spin && out.buttons == 0, "the second spins");
    out = p.step(b::b, view);
    check(out.command == 0 && out.buttons == 0, "held it does not guard");
    p.step(0, view);
    check(p.press(b::b, view).command == 0, "a third press starts anew");
    for (int i = 0; i < 30; ++i) p.step(0, view);
    check(p.press(b::b, view).command == 0, "too slow");
    auto lobby = view;
    lobby.lobby = true;
    Player q;
    q.press(b::b, lobby);
    check(q.press(b::b, lobby).command == 0, "not in the lobby");
}

void down() {
    auto view = field();
    Player p;
    check(p.scheme.wheel_button(0, true, 1, view), "a field: the wheel at once");
    check(!p.scheme.wheel_button(0, false, 1.1, view) && p.press(0, view).buttons == 0, "let go");
    check(p.press(b::down, view).buttons == 0, "the game hears nothing");
    view.pad_window = true;
    check(!p.scheme.wheel_button(0, true, 2, view) && p.step(b::down, view).buttons == b::down, "on a Security Hole: its window");
    p.scheme.wheel_button(0, false, 2.1, view);
    p.step(0, view);
    view.pad_window = false;
    view.lobby = view.travel = true;
    check(!p.scheme.wheel_button(0, true, 3, view) && p.step(b::down, view).buttons == 0, "the lobby: wait");
    check(!p.scheme.wheel_button(0, false, 3.1, view) && p.step(0, view).buttons == b::down, "a tap travels");
    p.step(0, view);
    check(p.step(0, view).buttons == 0, "once");
    p.scheme.wheel_button(0, true, 4, view);
    check(p.scheme.wheel_button(0, true, 4.4, view), "held: the wheel");
    p.scheme.wheel_button(0, false, 4.5, view);
    check(p.step(0, view).buttons == 0, "and no travel");
    check(p.scheme.wheel_button(0, true, 5, view, true), "an open wheel gets its button");
    p.scheme.wheel_button(0, false, 5.05, view, true);
    check(p.step(0, view).buttons == 0, "and closing it does not travel");
    view.travel = false;
    check(p.scheme.wheel_button(0, true, 6, view), "no fast travel: the wheel at once");
}

void camera() {
    auto view = field();
    view.camera = true;
    view.yaw = 1;
    view.pitch = 0.5f;
    Player p;
    check(!p.step(0, view).free_camera, "the room's own camera at first");
    auto out = p.step(0, view, {1, 0});
    check(out.free_camera && out.right == dw4::PadStick{}, "the stick takes it");
    const float turn = 2 * std::numbers::pi_v<float> / 65536;
    check(std::fabs(float(out.camera_yaw) * turn - 1) < 0.1f && std::fabs(float(out.camera_pitch) * turn - 0.5f) < 0.01f, "from where it was");
    std::set<int> octants;
    for (int i = 0; i < 200; ++i) octants.insert((p.step(0, view, {1, 0}).camera_yaw + 32768) / 8192);
    check(octants.size() == 8, "all the way round");
    for (int i = 0; i < 200; ++i) out = p.step(0, view, {0, -1});
    check(std::fabs(float(out.camera_pitch) * turn * 57.29578f - ControlScheme::kHighest) < 0.1f, "down to the steepest view");
    const auto before = out.camera_yaw;
    p.scheme.turn(0.5f, 0);
    out = p.step(0, view);
    check(out.camera_yaw != before, "the mouse turns it");
    check(p.step(0, view).camera_yaw == out.camera_yaw, "and it stays there");
    out = p.step(kCameraReset, view);
    check(!out.free_camera && out.buttons == 0, "the button brings the area's own camera back");
    check(!p.step(kCameraReset, view).free_camera && p.step(0, view, {0.5f, 0}).free_camera, "until the stick turns it again");
    view.stage = "dng102b2";
    check(!p.step(0, view).free_camera, "the next area has its own again");
}

void files() {
    Settings fresh;
    check(fresh.new_controls && fresh.pad[std::size_t(PadKey::hp_disk)][0] != PadInput{}, "new by default");
    auto parse = [](const std::string& text) { return Settings::parse(dw4::IniFile::parse(text)); };
    // A 1.3.1 file: its untouched bindings become the new ones, a changed one stays.
    Settings old = Settings::classic();
    old.keys[std::size_t(PadKey::x)] = {SDL_SCANCODE_M};
    old.store();
    auto text = old.ini().text();
    const auto at = text.find("controls=classic");
    if (!check(at != text.npos, "the scheme is in the file")) return;
    check(!parse(text).new_controls && parse(text).pad == Settings::classic().pad, "classic stays");
    text.erase(at, std::string("controls=classic").size());
    const auto moved = parse(text);
    check(moved.new_controls && moved.pad == fresh.pad && moved.keys[std::size_t(PadKey::x)][0] == SDL_SCANCODE_M &&
              moved.keys[std::size_t(PadKey::hp_disk)] == fresh.keys[std::size_t(PadKey::hp_disk)],
          "an older file gets the new controls");
    // The first build of the new controls had Z on the right stick's button.
    Settings early;
    early.pad[std::size_t(PadKey::z)] = {{{PadInput::Kind::button, SDL_GAMEPAD_BUTTON_RIGHT_STICK}}};
    early.store();
    auto line = early.ini().text();
    const auto reset = line.find("camera_reset=rightstick");
    if (check(reset != line.npos, "the camera's button is in the file")) {
        check(parse(line).pad == early.pad, "a file that knows it stays");
        line.erase(reset, std::string("camera_reset=rightstick").size());
        check(parse(line).pad == fresh.pad, "an earlier one gets the left stick's button for Z");
    }
    Settings marked;
    marked.favourite_techniques = 1u << 3 | 1u << 19;
    marked.store();
    check(parse(marked.ini().text()).favourite_techniques == marked.favourite_techniques, "the favourites");
}

// ---- on the game data

void simulation(const std::filesystem::path& data) {
    Rig rig(data, "control_scheme");
    auto& flags = rig.engine->flags();
    flags[4] = flags[501] = flags[502] = 1;
    if (!check(rig.enter("dng102b1", 0), "a field")) return;
    rig.engine->cheats().god = false;
    rig.idle(60);
    auto& player = rig.player();
    const auto send = [&](int command, int wait = 1) {
        auto pads = rig.pads();
        pads[0].command = std::uint16_t(command);
        rig.step(pads);
        rig.idle(wait);
    };
    const auto disks = [&](int record) {
        int count = 0;
        for (const auto& disk : player.disks)
            if (disk.record == record) count += disk.count;
        return count;
    };
    for (auto& disk : player.disks) disk.count = disk.record <= 5 ? 2 : 0;
    player.max_hp = 3000;
    player.hp = 100;
    send(c::heal);
    check(disks(0) == 1 && disks(1) == 2 && disks(2) == 2 && rig.model()->seq_name == "SQ_ITEM", "the weakest HP disk");
    send(c::heal);
    check(disks(0) == 1, "not before the last one's wait");
    rig.idle(240);
    check(player.hp > 100, "it heals");
    player.hp = 100;
    send(c::heal | c::strong, 240);
    check(disks(2) == 1, "the strongest");
    player.max_mp = 2000;
    player.mp = 0;
    send(c::mana, 240);
    check(disks(3) == 1 && player.mp > 0, "the weakest MP disk");
    player.hp = player.max_hp;
    send(c::heal, 240);
    check(disks(0) == 1, "full HP keeps the disk");
    for (auto& disk : player.disks)
        if (disk.record == 0) disk.count = 0;
    player.hp = 100;
    send(c::heal, 240);
    check(disks(1) == 1, "none left: the next kind");
    // Techniques.
    player.wazalist = {0, 40};
    player.max_mp = player.mp = 500;
    send(c::cast + 0);
    check(rig.model()->seq_name == "SQ_WAZA" && player.mp < 500, "a technique is cast");
    rig.idle(240);
    player.hp = 100;
    const int before = disks(1);
    const int mp = player.mp;
    send(c::heal | c::technique, 240);
    check(player.mp < mp && disks(1) == before, "a healing technique before the disk");
    player.mp = 0;
    player.hp = 100;
    send(c::heal | c::technique, 240);
    check(disks(1) == before - 1, "without MP the disk");
    send(c::cast + 20, 10);
    check(rig.model()->seq_name == "SQ_WAIT", "an unknown technique is none");
    // The spin, out of the guard too.
    send(c::spin);
    check(rig.model()->seq_name == "SQ_ATCK2", "the Spiral Attack");
    rig.idle(200);
    rig.step(b::b);
    rig.step();
    check(rig.model()->seq_name.starts_with("SQ_GUARD"), "a guard");
    send(c::spin);
    check(rig.model()->seq_name == "SQ_ATCK2", "the spin leaves it");
    rig.idle(200);

    // The camera: round the player, always at its distance, and walking
    // follows it.
    auto* cameras = rig.engine->get<eng::CameraManager>();
    const auto eye = [&] {
        eng::FrameCamera frame;
        cameras->frame_camera(*rig.engine, frame, 0);
        eng::Mat4 inverse;
        eng::invert(frame.view, inverse);
        return eng::Vec3f{inverse(3, 0), inverse(3, 1), inverse(3, 2)};
    };
    const auto own = eye();
    const float distance = eng::length(own - rig.position());
    const auto hold = [&](std::int16_t yaw, int steps, dw4::PadStick stick = {}) {
        for (int i = 0; i < steps; ++i) {
            auto pads = rig.pads();
            pads[0].free_camera = true;
            pads[0].camera_yaw = yaw;
            pads[0].camera_pitch = 8192; // 45 degrees
            pads[0].left = stick;
            rig.step(pads);
        }
    };
    for (const int yaw : {0, 16384, -32768, -16384}) {
        hold(std::int16_t(yaw), 120);
        const auto from = rig.position(), at = eye();
        const float angle = std::atan2(at.x - from.x, at.z - from.z) * 32768 / std::numbers::pi_v<float>;
        check(std::fabs(std::remainder(angle - float(yaw), 65536.0f)) < 3000, "the eye stands at the angle " + std::to_string(yaw));
        check(at.y > from.y && std::fabs(eng::length(at - from) - distance) < 30, "as far as the room's camera");
    }
    const auto from = rig.position();
    hold(-32768, 20, {0, 0.97f});
    check(rig.position().z > from.z + 1, "up on the stick walks away from the camera");
    // The same steps again give the same game.
    rig.idle(3);
    check(eng::length(eye() - own) > 0 && rig.engine->stage_active(), "the room's camera comes back");
}

// The Raise Disk beside a fallen partner, and the Gate Disk's question.
void spot_disks(const std::filesystem::path& data) {
    namespace hole = eng::hole;
    Rig rig(data, "control_scheme_spots", 2);
    auto& e = *rig.engine;
    auto& flags = e.flags();
    flags[4] = flags[501] = flags[502] = flags[117] = 1;
    e.cheats().play_rules = eng::play_rule::kHoleServices | eng::play_rule::kQuickMenus;
    if (!check(rig.enter("dng102b2", 2), "a Security Hole's field")) return;
    e.cheats().god = false;
    rig.idle(60);
    const auto send = [&](int command) {
        auto pads = rig.pads();
        pads[0].command = std::uint16_t(command);
        rig.step(pads);
    };
    const auto place = [&](int slot, const eng::Mat4& to) {
        auto& matrix = rig.model(slot)->node->matrix;
        for (int j = 0; j < 3; ++j) matrix(3, j) = to(3, j);
    };
    auto& raise = rig.player(0).disk_count(hole::kRaiseDisk);
    raise = 2;
    check(look_for_scheme(e, 0, false, false).spot != SpotDisk::raise, "nobody has fallen");
    send(c::raise);
    check(raise == 2, "nobody to raise: no disk is used");
    place(1, rig.model(0)->node->matrix);
    rig.sys().change_hp(e, 1, -99999);
    eng::Packet dead;
    e.messenger().send(e, "PLAYER", std::string_view(rig.player(1).digimon), 1, "SQ_DEAD", dead);
    for (int i = 0; i < 900 && !eng::fight::fallen_partner(e, 0); ++i) rig.step();
    if (check(eng::fight::fallen_partner(e, 0), "the partner lies there")) {
        for (int i = 0; i < 60 && look_for_scheme(e, 0, false, false).spot != SpotDisk::raise; ++i) rig.step();
        const auto look = look_for_scheme(e, 0, false, false);
        check(look.spot == SpotDisk::raise && look.spot_held, "the Raise Disk is offered");
        send(c::raise);
        check(raise == 1 && rig.model(0)->seq_name == "SQ_ITEM", "one is used");
        rig.idle(240);
        check(rig.player(1).hp > 0 && rig.model(1), "the partner stands again");
        check(look_for_scheme(e, 0, false, false).spot != SpotDisk::raise, "and nothing more is offered");
    }
    // The question on the pad.
    const eng::ModelCtrlManager::ModelRam* pad = nullptr;
    for (const auto& m : e.get<eng::ModelCtrlManager>()->rams())
        if (m->info_name == "g_security" && m->generated && m->node) pad = m.get();
    if (!check(pad != nullptr, "the pad")) return;
    place(0, pad->node->matrix);
    rig.idle(90);
    auto& gates = rig.player(0).disk_count(hole::kGateDisk);
    gates = 0;
    auto look = look_for_scheme(e, 0, false, false);
    check(look.spot == SpotDisk::gate && !look.spot_held, "on the pad without a Gate Disk");
    gates = 2;
    look = look_for_scheme(e, 0, false, false);
    check(look.spot == SpotDisk::gate && look.spot_held, "and with one");
    send(c::gate);
    rig.idle(100);
    check(rig.window() && gates == 2, "the question opens");
    rig.press(b::b, 100);
    check(!rig.window() && gates == 2, "B closes it");
    send(c::gate);
    rig.idle(100);
    rig.press(b::down);
    rig.press(b::a, 100);
    check(!rig.window() && gates == 2, "No costs nothing");
    send(c::gate);
    rig.idle(100);
    rig.press(b::a, 0);
    for (int i = 0; i < 1500 && lower(e.stage_name()) != "stagml11"; ++i) rig.step();
    check(lower(e.stage_name()) == "stagml11" && gates == 1, "Yes leads to the lobby for one disk");
}

} // namespace

int main(int argc, char** argv) {
    buttons();
    spots();
    selector();
    spin();
    down();
    camera();
    files();
    if (const auto data = test_data(argc, argv); !data.empty()) {
        simulation(data);
        spot_disks(data);
    }
    return finish("control_scheme");
}
