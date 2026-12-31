#pragma once

// How the Ember Crypt's two Digimon look (dw4/engine/ember_crypt.hpp): meshes
// from the player's own files beside the program, models/<name>/ with one .obj
// and its .png, in place of the disc's models. Each mesh has joints of its own
// here; they take the turns of the disc model's pose, so the proportions stay
// the mesh's. Without a file the disc's model stays in the picture.
//
// Also the flames of SkullGreymon's breath. Presentation only: it reads the
// simulation and changes the picture's list.
#include "dw4/engine/actor.hpp"
#include "dw4/engine/scene_graph.hpp"

#include <array>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dw4::engine {
class Engine;
}

namespace dw4::game {

// A joint of a mesh, in the game's units.
struct MonsterJoint {
    const char* bone;            // the disc skeleton's
    int parent;                  // -1 the first
    engine::Vec3f at;            // in the mesh's rest pose
    const char* aim = nullptr;   // the disc bone this limb points to..
    engine::Vec3f tip{};         // ..with this end of its own
};
// Connected pieces of the mesh whose middle lies in the box follow `joint`
// whole. Boxes are for the left side (x >= 0) and hold for the right one too.
struct MonsterPiece {
    engine::Vec3f low, high;
    int joint;                   // of the left side
};
struct MonsterRig {
    const char* name;            // the folder
    float scale;
    std::span<const MonsterJoint> joints;
    std::span<const MonsterPiece> pieces;
    std::span<const int> soft;   // what every other vertex bends with
    std::array<int, 2> feet;     // kept on the floor the disc's feet stand on
    const char* root;
};
const MonsterRig& toy_agumon();
const MonsterRig& skull_greymon();

struct MonsterMesh {
    engine::GeometryData mesh;
    engine::FormImage image;
};
// Throws std::runtime_error for a file it cannot use.
void read_monster_obj(std::string_view text, const MonsterRig& rig, engine::GeometryData& out);
// The matrix of every joint for a pose; empty when a bone is missing.
std::vector<engine::Mat4> monster_pose(const MonsterRig& rig, const engine::ActorPose& pose);

class MonsterModels {
public:
    explicit MonsterModels(std::filesystem::path folder);
    // The picture Engine::render has just made.
    void replace(const engine::Engine& engine, std::vector<engine::DrawItem>& items, engine::ShadowFrame& shadow, const engine::FrameCamera& camera);
    // In the last picture.
    int replaced() const { return replaced_; }
    int flames() const { return flames_; }

private:
    std::filesystem::path folder_;
    std::array<std::unique_ptr<MonsterMesh>, 2> meshes_; // toy, skull; made at the first visit
    engine::GeometryData fire_;
    engine::FormImage glow_;
    int replaced_{}, flames_{};
    bool tried_{};

    void load();
    void breathe(const engine::Engine& engine, const engine::Mat4& body, const engine::Vec3f& mouth, const engine::DrawItem& like,
                 const engine::FrameCamera& camera, std::vector<engine::DrawItem>& items);
};

} // namespace dw4::game
