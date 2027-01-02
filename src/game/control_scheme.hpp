#pragma once

// The new controls of this fork (settings.ini [gamepad] controls=new): what a
// button does while the Digimon is free to act. In windows, talks and menus
// the same buttons stay the original's (LB is L, RB is Z, RT is R).
//
//   D-pad left / right  the next weapon or technique of the selector
//   D-pad up            opens the selector, then weapons <-> techniques
//   D-pad down          a pad's or the lobby's window, else the gesture wheel
//                       (in the lobby a tap travels, holding it is the wheel)
//   right stick         turns the camera round the Digimon
//   Y                   casts the selected technique
//   B twice             the Spiral Attack
//   HP / MP disk        their own controls (PadKey::hp_disk, mp_disk)
//   A                   attacks; on a Security Hole with a Gate Disk, or beside
//                       a fallen partner with a Raise Disk, it uses that disk
//   Reset camera        the area's own camera again (PadKey::camera_reset)
//
// All of it runs before the pads are sent: what the simulation gets is a pad
// with a pad_command and the camera's angles, so LAN partners and save states
// see the same. The logic knows no device and no window (the tests drive it).
#include "dw4/engine/engine.hpp"
#include "dw4/pad.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace dw4::game {

inline constexpr int kTechniqueFamilies = 20; // pcTech: five ranks each
inline constexpr int technique_family(int row) { return row >= 0 && row < 100 ? row / 5 : -1; }

struct SchemeOptions {
    bool classic = false;         // the original's controls: only the HP and MP disk controls act, where bound
    bool strong_disks = false;    // the strongest disk first
    bool heal_technique = false;  // a healing technique before a disk
    bool favourites_only = false; // the selector's techniques
    std::uint32_t favourites = 0; // a bit per family
};

// What the disk of the place a player stands on does (A).
enum class SpotDisk : std::uint8_t { none, gate, raise };

// What the scheme asks the engine about a player, each step.
struct SchemeView {
    bool play = false;   // standing in the field or lobby with its own control, no window
    bool panel = false;  // the disk list is open: the D-pad is its cursor
    bool lobby = false;
    bool pad_window = false; // on an open Security Hole
    SpotDisk spot = SpotDisk::none;
    bool spot_held = false;  // the player has that disk
    bool travel = false;     // the lobby's fast travel is on
    bool camera = false;     // the free camera may turn
    float yaw = 0, pitch = 0; // the camera now: the way from the Digimon to it (radians)
    int page_row = -1;       // START's technique page: the technique under its cursor
    std::string stage;
    std::vector<int> techniques; // pcTech rows, as learned
};
// (`travel`: the host's switch. Engine::travel_allowed is one step's, and only of one with the press.)
SchemeView look_for_scheme(engine::Engine& engine, int slot, bool camera, bool travel);

// The techniques the selector goes through (all, when no favourite is known).
std::vector<int> selector_techniques(const std::vector<int>& learned, const SchemeOptions& options);

class ControlScheme {
public:
    static constexpr double kSelectorSeconds = 2.0, kHoldSeconds = 0.3;
    static constexpr int kDoubleTap = 18; // steps between two presses of guard
    static constexpr float kTurnStep = 3.2f, kTiltStep = 2.0f; // degrees a step at full tilt
    static constexpr float kLowest = 6.0f, kHighest = 80.0f;   // degrees of the camera's height

    // D-pad down of a pad, every pass: whether it is the wheel's button now.
    // `open`: this pad's wheel is open, and the button closes it.
    bool wheel_button(int pad, bool down, double now, const SchemeView& view, bool open = false);
    // One step's pad. `sample.buttons` may hold kHpDisk, kMpDisk and kCameraReset.
    void step(int pad, PadSample& sample, const SchemeView& view, const SchemeOptions& options, double now);
    // The mouse turned the camera of player 1 (radians).
    void turn(float yaw, float tilt);

    // The selector of a pad.
    struct Selector {
        bool techniques = false; // else the weapons
        int family = -1;         // the technique in use
        double opened = -1, until = -1;
        int changes = 0;         // another press came
        bool weapons_asked = false; // show the weapon window (the host clears it)
        bool open(double now) const { return now < until; }
    };
    Selector& selector(int pad) { return pads_[std::size_t(pad & 3)].selector; }
    int technique(int pad, const SchemeView& view, const SchemeOptions& options) const; // its pcTech row, -1 none
    // The disk A uses where the pad's player stands now, and whether there is one.
    SpotDisk spot(int pad) const { return pads_[std::size_t(pad & 3)].spot; }
    bool spot_held(int pad) const { return pads_[std::size_t(pad & 3)].spot_held; }
    // START's technique page: the family whose mark changed since the last call, -1 none.
    int take_favourite();
    void reset(); // (the chosen techniques stay)

private:
    struct Pad {
        std::uint32_t before = 0, play = 0, pass = 0; // held; pressed in play; of those the game gets
        int guard = kDoubleTap + 1;                   // steps since the last press of it
        bool spinning = false;                        // its second press is the spin's, not a guard
        bool down = false, wheel = false;             // wheel_button
        double down_since = 0;
        int travel = 0;                               // steps of a D-pad down to hand out
        SpotDisk spot = SpotDisk::none;
        bool spot_held = false, spot_press = false;   // (this press of A is the disk's)
        bool free = false;
        float yaw = 0, pitch = 0;
        std::string stage;
        Selector selector;
    };
    void camera(Pad& state, PadSample& sample, const SchemeView& view, bool mouse);
    std::array<Pad, 4> pads_{};
    float mouse_yaw_ = 0, mouse_tilt_ = 0;
    int favourite_ = -1;
};

} // namespace dw4::game
