#include "control_scheme.hpp"

#include "settings.hpp" // kHpDisk, kMpDisk

#include "dw4/engine/lobby_travel.hpp"
#include "dw4/engine/managers.hpp"
#include "dw4/engine/security_hole.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace dw4::game {
namespace {
constexpr float kPi = std::numbers::pi_v<float>, kDegree = kPi / 180;
constexpr std::uint32_t kCross = pad_button::up | pad_button::down | pad_button::left | pad_button::right;
// The controls that mean something else in play than in a window.
constexpr std::uint32_t kOwn = kCross | pad_button::y | pad_button::skill | kHpDisk | kMpDisk | kCameraReset;

std::int16_t turns(float radians) { return std::int16_t(std::uint16_t(std::int32_t(std::lround(radians / (2 * kPi) * 65536.0f)))); }
} // namespace

SchemeView look_for_scheme(engine::Engine& engine, int slot, bool camera, bool travel) {
    SchemeView view;
    const auto* sys = engine.get<engine::GameSystem>();
    const auto* models = engine.get<engine::ModelCtrlManager>();
    const auto* windows = engine.get<engine::SubWindowManager>();
    if (!sys || slot < 0 || slot > 3) return view;
    view.stage = engine.stage_name();
    const auto& player = sys->players[std::size_t(slot)];
    view.techniques = player.wazalist;
    if (windows && windows->techniques_player(engine.view_slot()) == slot)
        if (const int line = windows->technique_line(engine.view_slot()); line >= 0 && line < int(player.wazalist.size()))
            view.page_row = player.wazalist[std::size_t(line)];
    const auto* actor = models ? models->player(slot) : nullptr;
    if (!actor || !engine.stage_active() || engine.loading() || engine.pending_stage()) return view;
    view.lobby = engine.main_lobby();
    view.play = engine.pad_input_enabled() && !engine.own_input_held(slot) && actor->control_enabled && !actor->frozen && actor->hp > 0 &&
                !(windows && (windows->shared_window_open() || windows->own_window_open(slot)));
    view.panel = actor->panel_open;
    view.pad_window = view.play && !view.panel && engine::hole::offered(engine, slot);
    if (view.play && !view.panel && !view.lobby && actor->on_ground && (actor->seq_name == "SQ_WAIT" || actor->seq_name == "SQ_WALK")) {
        const auto* panels = engine.get<engine::PanelManager>();
        const auto holds = [&](int record) {
            return std::any_of(player.disks.begin(), player.disks.end(), [&](const auto& disk) { return disk.record == record && disk.count > 0; });
        };
        if (engine::fight::fallen_partner(engine, slot)) view.spot = SpotDisk::raise;
        else if (view.pad_window && !(panels && panels->disk_refused(slot, engine::hole::kGateDisk))) view.spot = SpotDisk::gate;
        if (view.spot != SpotDisk::none) view.spot_held = holds(view.spot == SpotDisk::raise ? engine::hole::kRaiseDisk : engine::hole::kGateDisk);
    }
    view.travel = view.lobby && travel;
    const auto* cameras = engine.get<engine::CameraManager>();
    view.camera = camera && cameras && !cameras->demo_picture(slot);
    if (view.camera) {
        engine::FrameCamera frame;
        engine.get<engine::CameraManager>()->frame_camera(engine, frame, slot);
        engine::Mat4 inverse;
        if (engine::invert(frame.view, inverse)) {
            view.yaw = std::atan2(inverse(2, 0), inverse(2, 2));
            view.pitch = std::asin(std::clamp(inverse(2, 1), -1.0f, 1.0f));
        } else view.camera = false;
    }
    return view;
}

std::vector<int> selector_techniques(const std::vector<int>& learned, const SchemeOptions& options) {
    if (!options.favourites_only) return learned;
    std::vector<int> rows;
    for (const int row : learned)
        if (const int family = technique_family(row); family >= 0 && (options.favourites >> family & 1u)) rows.push_back(row);
    return rows.empty() ? learned : rows;
}

int ControlScheme::technique(int pad, const SchemeView& view, const SchemeOptions& options) const {
    const auto rows = selector_techniques(view.techniques, options);
    if (rows.empty()) return -1;
    const int family = pads_[std::size_t(pad & 3)].selector.family;
    for (const int row : rows)
        if (technique_family(row) == family) return row;
    return rows.front();
}

bool ControlScheme::wheel_button(int pad, bool down, double now, const SchemeView& view, bool open) {
    auto& state = pads_[std::size_t(pad & 3)];
    const bool pressed = down && !state.down;
    const bool released = !down && state.down;
    state.down = down;
    if (open) {
        state.wheel = down;
        state.down_since = now + 1e9;
        return down;
    }
    if (!view.play || view.panel || view.pad_window) {
        // (A wheel that is open holds its player's control; its button stays what it was.)
        if (!down || pressed) state.wheel = false;
        state.down_since = down ? now + 1e9 : 0;
        return state.wheel;
    }
    if (pressed) {
        state.down_since = now;
        state.wheel = !view.travel;
    } else if (down && !state.wheel && view.travel && now - state.down_since >= kHoldSeconds) {
        state.wheel = true;
    } else if (released) {
        if (!state.wheel && view.travel && now >= state.down_since) state.travel = 2;
        state.wheel = false;
    }
    return state.wheel;
}

void ControlScheme::turn(float yaw, float tilt) {
    mouse_yaw_ += yaw;
    mouse_tilt_ += tilt;
}

int ControlScheme::take_favourite() { return std::exchange(favourite_, -1); }

void ControlScheme::reset() {
    std::array<int, 4> families{};
    for (std::size_t i = 0; i < 4; ++i) families[i] = pads_[i].selector.family;
    *this = ControlScheme{};
    for (std::size_t i = 0; i < 4; ++i) pads_[i].selector.family = families[i];
}

void ControlScheme::camera(Pad& state, PadSample& sample, const SchemeView& view, bool mouse) {
    if (state.stage != view.stage) {
        // Another area: its own camera until the player turns it again.
        state.stage = view.stage;
        state.free = false;
    }
    // (The state's buttons are still those of the step before.)
    if (view.play && (sample.buttons & ~state.before & kCameraReset)) state.free = false;
    const PadStick stick = view.play ? sample.right : PadStick{};
    float yaw = 0, tilt = 0;
    if (mouse) {
        yaw = std::exchange(mouse_yaw_, 0.0f);
        tilt = std::exchange(mouse_tilt_, 0.0f);
    }
    // (The C-stick's full way is 59/74.)
    constexpr float kFull = 59.0f / 74.0f;
    yaw -= stick.x / kFull * kTurnStep * kDegree;
    tilt -= stick.y / kFull * kTiltStep * kDegree;
    if (!view.camera) return;
    if (yaw != 0 || tilt != 0) {
        if (!state.free) {
            state.free = true;
            state.yaw = view.yaw;
            state.pitch = view.pitch;
        }
        state.yaw = std::remainder(state.yaw + yaw, 2 * kPi);
        state.pitch = std::clamp(state.pitch + tilt, kLowest * kDegree, kHighest * kDegree);
    }
    if (state.free) {
        sample.free_camera = true;
        sample.camera_yaw = turns(state.yaw);
        sample.camera_pitch = turns(state.pitch);
    }
}

void ControlScheme::step(int pad, PadSample& sample, const SchemeView& view, const SchemeOptions& options, double now) {
    namespace b = pad_button;
    namespace c = pad_command;
    auto& state = pads_[std::size_t(pad & 3)];
    const auto disk = [&](std::uint32_t pressed) {
        if (pressed & kHpDisk) sample.command = std::uint16_t(c::heal | (options.strong_disks ? c::strong : 0) | (options.heal_technique ? c::technique : 0));
        else if (pressed & kMpDisk) sample.command = std::uint16_t(c::mana | (options.strong_disks ? c::strong : 0));
    };
    if (options.classic) {
        if (view.play) disk(sample.buttons & ~state.before);
        state.before = sample.buttons;
        sample.buttons &= ~(kHpDisk | kMpDisk | kCameraReset);
        state.spot = SpotDisk::none;
        return;
    }
    camera(state, sample, view, pad == 0);
    if (view.play) sample.right = {};
    const std::uint32_t held = sample.buttons, pressed = held & ~state.before;
    state.before = held;
    state.play &= held;
    state.pass &= held;
    if (view.play) state.play |= pressed;
    if (state.guard <= kDoubleTap) ++state.guard;
    if (!(held & b::b)) state.spinning = false;
    if (!(held & b::a)) state.spot_press = false;
    state.spot = view.play ? view.spot : SpotDisk::none;
    state.spot_held = view.spot_held;

    auto& selector = state.selector;
    const auto show = [&] {
        if (!selector.open(now)) selector.opened = now;
        selector.until = now + kSelectorSeconds;
        ++selector.changes;
    };
    if (view.play) {
        if (view.panel) {
            selector.until = -1;
            state.pass |= pressed & (b::up | b::down);
        } else {
            if (pressed & b::up) {
                if (selector.open(now)) selector.techniques = !selector.techniques;
                show();
                selector.weapons_asked = !selector.techniques;
            }
            if (const auto side = pressed & (b::left | b::right); side == b::left || side == b::right) {
                if (selector.techniques) {
                    const auto rows = selector_techniques(view.techniques, options);
                    const auto at = std::find(rows.begin(), rows.end(), technique(pad, view, options));
                    if (at != rows.end()) {
                        const auto count = std::ptrdiff_t(rows.size());
                        selector.family = technique_family(rows[std::size_t((at - rows.begin() + (side == b::right ? 1 : count - 1)) % count)]);
                    }
                } else {
                    state.pass |= side; // (the game changes the weapon and says so)
                }
                show();
            }
            if (view.pad_window) state.pass |= pressed & b::down;
        }
        state.pass |= pressed & b::skill;
        if (pressed & b::y) {
            if (const int row = technique(pad, view, options); row >= 0) sample.command = std::uint16_t(c::cast + row);
        } else disk(pressed);
        if ((pressed & b::a) && state.spot != SpotDisk::none && state.spot_held) {
            sample.command = state.spot == SpotDisk::raise ? c::raise : c::gate;
            state.spot_press = true;
        }
        if ((pressed & b::b) && !view.lobby) {
            if (state.guard <= kDoubleTap) {
                sample.command = c::spin;
                state.spinning = true;
                state.guard = kDoubleTap + 1;
            } else state.guard = 0;
        }
    } else {
        selector.until = -1;
        if ((pressed & b::y) && view.page_row >= 0) favourite_ = technique_family(view.page_row);
    }

    std::uint32_t out = held & ~kOwn;
    if (state.spinning) out &= ~std::uint32_t(b::b);
    if (state.spot_press) out &= ~std::uint32_t(b::a);
    out |= held & state.play & state.pass & kOwn;
    // Pressed in a window: the original's buttons.
    const std::uint32_t menu = held & ~state.play;
    out |= menu & (kCross | b::y);
    if (menu & b::skill) out |= b::r;
    if (menu & kMpDisk) out |= b::l;
    if (menu & kHpDisk) out |= b::z;
    if (state.travel > 0) {
        --state.travel;
        if (view.play) out |= b::down;
    }
    sample.buttons = out;
}

} // namespace dw4::game
