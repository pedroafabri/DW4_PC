#include "monster_models.hpp"

#include "dw4/engine/ember_crypt.hpp"
#include "dw4/engine/engine.hpp"
#include "dw4/engine/managers.hpp"

#include <stb_image.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <tuple>

namespace dw4::game {
namespace {
using namespace engine;

// ToyAgumon on Goburimon's skeleton. Its legs are one brick each.
constexpr MonsterJoint kToyJoints[] = {
    {"N_kosi", -1, {0, 4.3f, 0}},
    {"karada1", 0, {0, 5.2f, 0}},
    {"atama", 1, {0, 6.9f, 0}},
    {"ago", 2, {0, 7.4f, 1.0f}},
    {"L_ude1", 1, {3.7f, 6.0f, 0.2f}, "L_ude2", {5.3f, 5.65f, 0.2f}},
    {"L_ude2", 4, {5.3f, 5.65f, 0.2f}, "L_Te", {6.6f, 5.4f, 0.2f}},
    {"L_Te", 5, {6.6f, 5.4f, 0.2f}, "L_Yubi2", {7.9f, 5.2f, 0.2f}},
    {"R_ude1", 1, {-3.7f, 6.0f, 0.2f}, "R_ude2", {-5.3f, 5.65f, 0.2f}},
    {"R_ude2", 7, {-5.3f, 5.65f, 0.2f}, "R_Te", {-6.6f, 5.4f, 0.2f}},
    {"R_Te", 8, {-6.6f, 5.4f, 0.2f}, "R_Yubi2", {-7.9f, 5.2f, 0.2f}},
    {"J_L_A1", 0, {1.15f, 3.6f, 0}, "J_L_A3", {1.15f, 1.3f, 0}},
    {"J_L_A3", 10, {1.15f, 1.3f, 0}},
    {"J_R_A1", 0, {-1.15f, 3.6f, 0}, "J_R_A3", {-1.15f, 1.3f, 0}},
    {"J_R_A3", 12, {-1.15f, 1.3f, 0}},
};
constexpr MonsterPiece kToyPieces[] = {
    {{0, 6.8f, 1.2f}, {2.2f, 8.4f, 4}, 3},    // the lower jaw
    {{0, 9, -4}, {4, 12, 4}, 2},              // studs of the head
    {{5.6f, 4, -2}, {9, 7, 2}, 6},            // hand and fingers
    {{3.4f, 4, -2}, {5.6f, 7, 2}, 5},         // forearm
    {{2.2f, 6.4f, -1}, {3.5f, 7.2f, 1}, 4},   // the stud on the shoulder
    {{0, 0, -2}, {2.3f, 1.9f, 3}, 11},        // feet
    {{0.3f, 1.9f, -1}, {2, 3.4f, 1}, 10},     // legs
    {{0, 4.8f, -3.2f}, {2, 5.6f, -1.8f}, 0},  // studs behind
};
constexpr int kToySoft[] = {0, 1, 2};

// SkullGreymon on the disc's own skeleton of his. (Its chest has no place at
// rest; G_0, the missile's rack, is fixed to it.)
constexpr MonsterJoint kSkullJoints[] = {
    {"BODY00", -1, {0, 11.4f, -0.4f}},
    {"BODY01", 0, {0, 15.0f, -0.4f}},
    {"G_0", 1, {0, 19.5f, 2.2f}},
    {"NECK1", 2, {0, 22.4f, 4.6f}},
    {"HEAD0", 3, {0, 22.4f, 13.0f}},
    {"AGO_0", 4, {0, 20.6f, 14.6f}},
    {"Tail01", 0, {0, 8.8f, -4.6f}},
    {"Tail02", 6, {0, 7.8f, -9.6f}},
    {"Tail03", 7, {0, 7.6f, -14.6f}},
    {"ARM_L00", 2, {3.6f, 19.8f, 4.5f}, "ARM_L01", {7.4f, 14.4f, 4.6f}},
    {"ARM_L01", 9, {7.4f, 14.4f, 4.6f}, "ARM_L02", {8.4f, 13.3f, 13.0f}},
    {"ARM_L02", 10, {8.4f, 13.3f, 13.0f}, "ARM_L03", {9.0f, 14.0f, 17.5f}},
    {"ARM_R0", 2, {-3.6f, 19.8f, 4.5f}, "ARM_R1", {-7.4f, 14.4f, 4.6f}},
    {"ARM_R1", 12, {-7.4f, 14.4f, 4.6f}, "ARM_R2", {-8.4f, 13.3f, 13.0f}},
    {"ARM_R2", 13, {-8.4f, 13.3f, 13.0f}, "ARM_R3", {-9.0f, 14.0f, 17.5f}},
    {"LEG_L0", 0, {2.4f, 11.6f, 0.8f}, "LEG_L1", {7.2f, 10.3f, 7.2f}},
    {"LEG_L1", 15, {7.2f, 10.3f, 7.2f}, "LEG_L3", {5.7f, 3.3f, 4.2f}},
    {"LEG_L3", 16, {5.7f, 3.3f, 4.2f}},
    {"LEG_R0", 0, {-2.4f, 11.6f, 0.8f}, "LEG_R1", {-7.2f, 10.3f, 7.2f}},
    {"LEG_R1", 18, {-7.2f, 10.3f, 7.2f}, "LEG_R3", {-5.7f, 3.3f, 4.2f}},
    {"LEG_R3", 19, {-5.7f, 3.3f, 4.2f}},
};
constexpr MonsterPiece kSkullPieces[] = {
    {{2.5f, 0, -1}, {14, 4.5f, 13}, 17},      // foot
    {{6, 4.5f, 5}, {7.2f, 9, 7}, 16},         // shin
    {{6.5f, 9, 6.3f}, {9.5f, 11.4f, 9.5f}, 15}, // knee
    {{4, 11, 3}, {6, 12.5f, 5}, 15},          // thigh
    {{5, 13, 13}, {13, 18, 19}, 11},          // hand
    {{7, 13, 7}, {9, 14.5f, 10}, 10},         // forearm
    {{4.6f, 17, 4.2f}, {5.6f, 17.9f, 5.2f}, 9}, // upper arm
    {{0, 16, 14}, {2.5f, 19, 20}, 5},         // lower teeth
    {{0.3f, 20, 15.5f}, {3, 23, 20}, 4},      // upper teeth, eyes
    {{0, 23, 4.8f}, {0.3f, 24, 13}, 3},       // plates of the neck
    {{0.3f, 14, -1}, {6, 22.5f, 8}, 2},       // ribs
    {{0, 14.2f, -1.5f}, {0.3f, 22.6f, 8}, 2}, // the missile, the core, plates of the back
    {{0, 12.8f, -3}, {3, 15, -1}, 1},
    {{0, 9.8f, -5}, {3, 12.8f, -2}, 0},
    {{0, 8.4f, -9}, {0.3f, 9.8f, -5}, 6},
    {{0, 8, -13}, {0.3f, 9, -9}, 7},
    {{0, 8, -18}, {0.3f, 9, -13}, 8},
};
constexpr int kSkullSoft[] = {0, 1, 2, 3, 4, 5, 6, 7, 8};

constexpr MonsterRig kToy{"ToyAgumon", 8.6f, kToyJoints, kToyPieces, kToySoft, {11, 13}, "karada_Trans1"};
constexpr MonsterRig kSkull{"SkullGreymon", 12.0f, kSkullJoints, kSkullPieces, kSkullSoft, {17, 20}, "BODY00"};
constexpr Vec3f kSkullMouth{0, 19.4f, 17.5f};

void require(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}

Mat4 turn_of(const Mat4& m) {
    Mat4 out;
    const auto x = normalize({m(0, 0), m(0, 1), m(0, 2)});
    const auto z = normalize(cross(x, {m(1, 0), m(1, 1), m(1, 2)}));
    const Vec3f axes[3]{x, cross(z, x), z};
    for (int row = 0; row < 3; ++row) {
        const auto& axis = axes[row];
        out(row, 0) = axis.x;
        out(row, 1) = axis.y;
        out(row, 2) = axis.z;
    }
    return out;
}
// The shortest turn from one direction to another (row vectors).
Mat4 shortest(const Vec3f& from, const Vec3f& to) {
    const auto a = normalize(from), b = normalize(to), v = cross(a, b);
    const float c = dot(a, b);
    Mat4 out;
    if (c < -0.9999f) { // straight back: half a turn round any axis across
        const auto k = normalize(cross(a, std::fabs(a.x) < 0.8f ? Vec3f{1, 0, 0} : Vec3f{0, 1, 0}));
        const float n[3]{k.x, k.y, k.z};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) out(i, j) = 2 * n[i] * n[j] - (i == j ? 1.0f : 0.0f);
        return out;
    }
    const float k = 1 / (1 + c);
    out(0, 0) = v.x * v.x * k + c;
    out(0, 1) = v.x * v.y * k + v.z;
    out(0, 2) = v.x * v.z * k - v.y;
    out(1, 0) = v.y * v.x * k - v.z;
    out(1, 1) = v.y * v.y * k + c;
    out(1, 2) = v.y * v.z * k + v.x;
    out(2, 0) = v.z * v.x * k + v.y;
    out(2, 1) = v.z * v.y * k - v.x;
    out(2, 2) = v.z * v.z * k + c;
    return out;
}
Vec3f origin(const Mat4& m) { return {m(3, 0), m(3, 1), m(3, 2)}; }
// Where a joint stands at rest, from the inverse of its bind matrix (a turn
// and a move).
Vec3f rest(const Mat4& inverse) {
    Vec3f out;
    const auto t = origin(inverse);
    const auto axis = [&](int column) { return -(t.x * inverse(column, 0) + t.y * inverse(column, 1) + t.z * inverse(column, 2)); };
    out = {axis(0), axis(1), axis(2)};
    return out;
}

// The other side's joint of a left one.
int mirrored(const MonsterRig& rig, int joint) {
    const auto& at = rig.joints[std::size_t(joint)].at;
    for (std::size_t i = 0; i < rig.joints.size(); ++i) {
        const auto& other = rig.joints[i].at;
        if (at.x != 0 && other.x == -at.x && other.y == at.y && other.z == at.z) return int(i);
    }
    return joint;
}

} // namespace

const MonsterRig& toy_agumon() { return kToy; }
const MonsterRig& skull_greymon() { return kSkull; }

void read_monster_obj(std::string_view text, const MonsterRig& rig, GeometryData& out) {
    std::vector<Vec3f> points, normals;
    std::vector<std::array<float, 2>> uvs;
    std::vector<std::array<int, 3>> corners; // point, texture, normal; three of a triangle
    std::vector<int> point_of;               // of a vertex
    out = {};
    const auto word = [](std::string_view& line) {
        const auto from = line.find_first_not_of(" \t\r");
        if (from == line.npos) return std::string_view{};
        line.remove_prefix(from);
        const auto one = line.substr(0, line.find_first_of(" \t\r"));
        line.remove_prefix(one.size());
        return one;
    };
    const auto number = [&](std::string_view& line) {
        const auto one = word(line);
        float value{};
        const auto [end, error] = std::from_chars(one.data(), one.data() + one.size(), value);
        require(error == std::errc() && end == one.data() + one.size() && std::isfinite(value) && std::fabs(value) < 1e4f, "a bad number");
        return value;
    };
    const auto index = [](std::string_view one, std::size_t count) {
        if (one.empty()) return -1;
        int value{};
        const auto [end, error] = std::from_chars(one.data(), one.data() + one.size(), value);
        if (value < 0) value += int(count) + 1;
        require(error == std::errc() && end == one.data() + one.size() && value >= 1 && value <= int(count), "a bad index");
        return value - 1;
    };
    while (!text.empty()) {
        const auto cut = text.find('\n');
        auto line = text.substr(0, cut);
        text.remove_prefix(cut == text.npos ? text.size() : cut + 1);
        const auto kind = word(line);
        if (kind == "v") {
            const float x = number(line), y = number(line), z = number(line);
            points.push_back(Vec3f{x, y, z} * rig.scale);
        } else if (kind == "vn") {
            const float x = number(line), y = number(line), z = number(line);
            normals.push_back({x, y, z});
        } else if (kind == "vt") {
            const float u = number(line), v = number(line);
            uvs.push_back({u, 1 - v}); // (the picture's first row is its top)
        } else if (kind == "f") {
            std::vector<std::array<int, 3>> face;
            for (auto corner = word(line); !corner.empty(); corner = word(line)) {
                std::array<std::string_view, 3> part{};
                for (auto& one : part) {
                    const auto slash = corner.find('/');
                    one = corner.substr(0, slash);
                    if (slash == corner.npos) break;
                    corner.remove_prefix(slash + 1);
                }
                const std::array<int, 3> one{index(part[0], points.size()), index(part[1], uvs.size()), index(part[2], normals.size())};
                require(one[0] >= 0, "a face without a point");
                face.push_back(one);
            }
            require(face.size() >= 3, "a face of two corners");
            for (std::size_t i = 2; i < face.size(); ++i) corners.insert(corners.end(), {face[0], face[i - 1], face[i]});
        }
        require(points.size() <= 60000 && corners.size() <= 200000, "too large");
    }
    require(!corners.empty(), "no faces");

    // The connected pieces, over points at one place.
    std::map<std::tuple<int, int, int>, int> places;
    std::vector<int> root(points.size());
    std::vector<int> place_of(points.size());
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto& p = points[i];
        const auto at = [](float v) { return int(std::lround(v * 1000)); };
        place_of[i] = places.try_emplace({at(p.x), at(p.y), at(p.z)}, int(places.size())).first->second;
    }
    // The vertices. Corners without a normal of the file take their faces'
    // (as long as their size), over every edge under 45 degrees.
    std::vector<Vec3f> faces;
    std::vector<std::vector<int>> around(places.size());
    for (std::size_t i = 0; i < corners.size(); i += 3) {
        const auto &a = points[std::size_t(corners[i][0])], &b = points[std::size_t(corners[i + 1][0])], &c = points[std::size_t(corners[i + 2][0])];
        for (std::size_t k = 0; k < 3; ++k) around[std::size_t(place_of[std::size_t(corners[i + k][0])])].push_back(int(faces.size()));
        faces.push_back(cross(b - a, c - a));
    }
    std::map<std::array<int, 5>, std::uint32_t> made;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const auto [p, t, n] = corners[i];
        Vec3f normal{0, 1, 0};
        if (n >= 0) normal = normalize(normals[std::size_t(n)]);
        else if (const auto own = faces[i / 3]; length(own) > 1e-9f) {
            Vec3f sum{};
            for (const int other : around[std::size_t(place_of[std::size_t(p)])])
                if (const auto& face = faces[std::size_t(other)]; dot(face, own) > 0.707f * length(face) * length(own)) sum = sum + face;
            normal = normalize(sum);
        }
        const auto near = [](float v) { return int(std::lround(v * 500)); };
        const auto [it, fresh] = made.try_emplace({p, t, near(normal.x), near(normal.y), near(normal.z)}, std::uint32_t(out.positions.size()));
        if (fresh) {
            point_of.push_back(p);
            out.positions.push_back(points[std::size_t(p)]);
            out.normals.push_back(normal);
            out.texcoords.push_back(t >= 0 ? uvs[std::size_t(t)][0] : 0.0f);
            out.texcoords.push_back(t >= 0 ? uvs[std::size_t(t)][1] : 0.0f);
        }
        out.indices.push_back(it->second);
    }
    std::iota(root.begin(), root.end(), 0);
    const auto find = [&](int i) {
        while (root[std::size_t(i)] != i) i = root[std::size_t(i)] = root[std::size_t(root[std::size_t(i)])];
        return i;
    };
    const auto place = [&](std::uint32_t vertex) { return place_of[std::size_t(point_of[vertex])]; };
    for (std::size_t i = 0; i + 2 < out.indices.size(); i += 3)
        for (const std::size_t k : {std::size_t(1), std::size_t(2)}) root[std::size_t(find(place(out.indices[i + k])))] = find(place(out.indices[i]));
    struct Box {
        Vec3f low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
    };
    const auto grow = [](Box& box, const Vec3f& p) {
        box.low = {std::min(box.low.x, p.x), std::min(box.low.y, p.y), std::min(box.low.z, p.z)};
        box.high = {std::max(box.high.x, p.x), std::max(box.high.y, p.y), std::max(box.high.z, p.z)};
    };
    std::map<int, Box> boxes;
    Box whole;
    for (std::size_t i = 0; i < out.positions.size(); ++i) {
        grow(boxes[find(place(std::uint32_t(i)))], out.positions[i]);
        grow(whole, out.positions[i]);
    }
    out.bounds_min = whole.low;
    out.bounds_max = whole.high;

    std::map<int, int> piece; // the joint a whole piece follows
    for (const auto& [id, box] : boxes) {
        const auto middle = (box.low + box.high) * 0.5f;
        const float x = std::fabs(middle.x);
        // (The one large piece runs through the whole body and bends.)
        if (length(box.high - box.low) > length(whole.high - whole.low) * 0.42f && box.low.x * box.high.x < 0) continue;
        for (const auto& rule : rig.pieces)
            if (x >= rule.low.x - 0.01f && x <= rule.high.x && middle.y >= rule.low.y && middle.y <= rule.high.y && middle.z >= rule.low.z && middle.z <= rule.high.z) {
                piece[id] = middle.x < -0.01f ? mirrored(rig, rule.joint) : rule.joint;
                break;
            }
    }
    // A bone runs from its joint to the next one of the chain.
    const auto end_of = [&](int joint) {
        const auto& own = rig.joints[std::size_t(joint)];
        for (const int other : rig.soft)
            if (rig.joints[std::size_t(other)].parent == joint) return rig.joints[std::size_t(other)].at;
        const auto from = own.parent >= 0 ? rig.joints[std::size_t(own.parent)].at : own.at - Vec3f{0, 1, 0};
        return own.at + normalize(own.at - from) * 4.0f;
    };
    out.weight_count = 2;
    for (std::size_t i = 0; i < out.positions.size(); ++i) {
        const auto& p = out.positions[i];
        int first = -1, second = -1;
        float share = 1; // of the first
        if (const auto whole_piece = piece.find(find(place(std::uint32_t(i)))); whole_piece != piece.end()) first = second = whole_piece->second;
        else {
            float best = std::numeric_limits<float>::max(), along = 0, size = 1;
            for (const int joint : rig.soft) {
                const auto a = rig.joints[std::size_t(joint)].at, d = end_of(joint) - a;
                const float t = std::clamp(dot(p - a, d) / std::max(dot(d, d), 1e-6f), 0.0f, 1.0f);
                const float far = length(p - (a + d * t));
                if (far < best) best = far, first = joint, along = t, size = length(d);
            }
            // Half and half at a joint, the bone alone a little away from it.
            second = first;
            const float band = std::min(1.6f, size * 0.45f);
            if (const int parent = rig.joints[std::size_t(first)].parent; parent >= 0 && along * size < band) {
                second = parent;
                share = 0.5f + 0.5f * along * size / band;
            } else if ((1 - along) * size < band)
                for (const int other : rig.soft)
                    if (rig.joints[std::size_t(other)].parent == first) {
                        second = other;
                        share = 0.5f + 0.5f * (1 - along) * size / band;
                        break;
                    }
        }
        out.weights.insert(out.weights.end(), {share, 1 - share});
        out.blend_indices.insert(out.blend_indices.end(), {std::uint8_t(first), std::uint8_t(second)});
    }
    out.valid = true;
}

std::vector<Mat4> monster_pose(const MonsterRig& rig, const ActorPose& pose) {
    if (!pose.skeleton) return {};
    const auto& skeleton = *pose.skeleton;
    struct Bone {
        Vec3f rest, now;
        Mat4 turn;
    };
    const auto bone = [&](std::string_view name) -> std::optional<Bone> {
        for (std::size_t i = 0; i < skeleton.names.size() && i < pose.bone_world.size(); ++i) {
            if (skeleton.names[i] != name) continue;
            const int joint = i < skeleton.joint.size() ? skeleton.joint[i] : -1;
            if (joint < 0 || std::size_t(joint) >= skeleton.inverse_joint.size()) return std::nullopt;
            const auto& inverse = skeleton.inverse_joint[std::size_t(joint)];
            return Bone{rest(inverse), origin(pose.bone_world[i]), turn_of(inverse * pose.bone_world[i])};
        }
        return std::nullopt;
    };
    const auto root = bone(rig.root);
    if (!root) return {};
    const auto count = rig.joints.size();
    std::vector<Mat4> turns(count), out;
    std::vector<Vec3f> at(count);
    float lift = 0;
    int feet = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& joint = rig.joints[i];
        const auto own = bone(joint.bone);
        if (!own) return {};
        turns[i] = own->turn;
        if (joint.aim) {
            const auto target = bone(joint.aim);
            if (!target) return {};
            // Turned like the disc's limb, and pointing exactly where that one does.
            const auto now = target->now - own->now;
            turns[i] = shortest(joint.tip - joint.at, target->rest - own->rest) * own->turn;
            if (length(now) > 0.01f) turns[i] = turns[i] * shortest(transform_point(joint.tip - joint.at, turns[i]), now);
        }
        if (joint.parent < 0) at[i] = joint.at + (root->now - root->rest);
        else at[i] = at[std::size_t(joint.parent)] + transform_point(joint.at - rig.joints[std::size_t(joint.parent)].at, turns[std::size_t(joint.parent)]);
        if (int(i) == rig.feet[0] || int(i) == rig.feet[1]) {
            // As high over the floor as the disc's foot.
            const float off = (own->now.y - own->rest.y) - (at[i].y - joint.at.y);
            lift = feet++ == 0 ? off : std::max(lift, off);
        }
    }
    for (std::size_t i = 0; i < count; ++i) {
        const auto& from = rig.joints[i].at;
        out.push_back(translation(-from.x, -from.y, -from.z) * turns[i] * translation(at[i].x, at[i].y + lift, at[i].z));
    }
    return out;
}

MonsterModels::MonsterModels(std::filesystem::path folder) : folder_(std::move(folder)) {}

void MonsterModels::load() {
    if (tried_) return;
    tried_ = true;
    const MonsterRig* rigs[2]{&kToy, &kSkull};
    for (std::size_t i = 0; i < 2; ++i) {
        try {
            const auto folder = folder_ / rigs[i]->name;
            std::error_code error;
            std::filesystem::path model, picture;
            for (const auto& file : std::filesystem::directory_iterator(folder, error)) {
                const auto kind = file.path().extension();
                if (kind == ".obj" && model.empty()) model = file.path();
                if (kind == ".png" && picture.empty()) picture = file.path();
            }
            require(!model.empty() && !picture.empty(), "no .obj and .png");
            const auto read = [](const std::filesystem::path& path) {
                std::error_code size_error;
                require(std::filesystem::file_size(path, size_error) <= 32u * 1024 * 1024 && !size_error, "too large");
                std::ifstream in(path, std::ios::binary);
                return std::string(std::istreambuf_iterator<char>(in), {});
            };
            auto made = std::make_unique<MonsterMesh>();
            read_monster_obj(read(model), *rigs[i], made->mesh);
            const auto png = read(picture);
            int width{}, height{}, channels{};
            const auto* bytes = reinterpret_cast<const stbi_uc*>(png.data());
            require(stbi_info_from_memory(bytes, int(png.size()), &width, &height, &channels) && width > 0 && height > 0 && width <= 4096 && height <= 4096, "a bad picture");
            std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> rgba(stbi_load_from_memory(bytes, int(png.size()), &width, &height, &channels, 4), stbi_image_free);
            require(rgba != nullptr, "a bad picture");
            made->image.width = width;
            made->image.height = height;
            made->image.pixels.assign(rgba.get(), rgba.get() + std::size_t(width) * std::size_t(height) * 4);
            std::clog << rigs[i]->name << ": " << made->mesh.positions.size() << " vertices, " << made->mesh.indices.size() / 3 << " triangles loaded\n";
            meshes_[i] = std::move(made);
        } catch (const std::exception& error) {
            std::clog << rigs[i]->name << ": the disc's model stays (" << error.what() << ")\n";
        }
    }
    // A soft round glow.
    constexpr int size = 64;
    glow_.width = glow_.height = size;
    glow_.pixels.resize(size * size * 4);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const float dx = (float(x) + 0.5f) / (size / 2) - 1, dy = (float(y) + 0.5f) / (size / 2) - 1;
            const float r = std::sqrt(dx * dx + dy * dy);
            const float wave = 1 + 0.14f * std::sin(std::atan2(dy, dx) * 5 + r * 4) + 0.08f * std::sin(std::atan2(dy, dx) * 9 - r * 7);
            const float light = std::pow(std::clamp(1 - r * wave, 0.0f, 1.0f), 1.3f);
            auto* pixel = &glow_.pixels[std::size_t(y * size + x) * 4];
            pixel[0] = pixel[1] = pixel[2] = 255;
            pixel[3] = std::uint8_t(light * 255);
        }
}

void MonsterModels::replace(const Engine& engine, std::vector<DrawItem>& items, ShadowFrame& shadow, const FrameCamera& camera) {
    replaced_ = flames_ = 0;
    if (!ember_crypt::active(engine)) return;
    load();
    const auto* models = engine.get<ModelCtrlManager>();
    const auto* actions = engine.get<ActionManager>();
    if (!models || !actions) return;
    for (const auto& ram : models->rams()) {
        if (!ram->generated || !ram->node) continue;
        const bool boss = ram->info_name == ember_crypt::kBossModel && ember_crypt::is_boss(ram->record);
        if (!boss && (ram->info_name != ember_crypt::kToyModel || !ember_crypt::is_toy(ram->record))) continue;
        const auto& rig = boss ? kSkull : kToy;
        const auto* mesh = meshes_[boss ? 1 : 0].get();
        const auto* action = actions->find(ram->info_name, ram->index);
        if (!action || action->actors.empty() || !action->actors.front()) continue;
        const Mat4 to_world = action->actors.front()->actor_matrix * ram->node->runtime_matrix.value_or(ram->node->matrix);
        std::shared_ptr<const std::vector<Mat4>> palette;
        if (mesh && !action->traversed.bind_pose)
            if (auto pose = monster_pose(rig, action->traversed); !pose.empty()) palette = std::make_shared<const std::vector<Mat4>>(std::move(pose));
        const auto owned = [&](const DrawItem& item) { return item.owner == ram->node && item.geometry; };
        const auto body = std::find_if(items.begin(), items.end(), [&](const DrawItem& item) { return owned(item) && item.palette; });
        if (boss && body != items.end()) {
            const Mat4 head = palette ? (*palette)[5] * to_world : ram->node->matrix;
            const DrawItem like = *body;
            breathe(engine, ram->node->matrix, transform_point(palette ? kSkullMouth : ember_crypt::kMouth, head), like, camera, items);
        }
        if (!palette) continue;
        const auto put = [&](std::vector<DrawItem>& list) {
            const auto first = std::find_if(list.begin(), list.end(), [&](const DrawItem& item) { return owned(item) && item.palette; });
            if (first == list.end()) return false;
            DrawItem draw = *first;
            const auto place = std::count_if(list.begin(), first, [&](const DrawItem& item) { return !owned(item); });
            std::erase_if(list, owned);
            draw.geometry = &mesh->mesh;
            draw.palette = palette;
            draw.model = to_world;
            draw.state.vertex_blend = draw.state.texture_enabled = true;
            draw.state.texture = nullptr;
            draw.state.form_image = &mesh->image;
            draw.state.texture_matrix.reset();
            draw.state.texcoord_source = 0;
            draw.state.cull_enabled = false;
            list.insert(list.begin() + place, std::move(draw));
            return true;
        };
        replaced_ += put(items);
        put(shadow.casters);
    }
}

// Every puff's place follows from the breath's step alone.
void MonsterModels::breathe(const Engine& engine, const Mat4& body, const Vec3f& mouth, const DrawItem& like, const FrameCamera& camera, std::vector<DrawItem>& items) {
    const int clock = ember_crypt::breath(engine);
    constexpr int kLife = 26, kEach = 4;
    fire_ = {};
    fire_.streamed = true;
    if (clock < ember_crypt::kBreathFirst) return;
    const Vec3f right{camera.view(0, 0), camera.view(1, 0), camera.view(2, 0)}, up{camera.view(0, 1), camera.view(1, 1), camera.view(2, 1)};
    const auto noise = [](int seed) {
        std::uint32_t x = std::uint32_t(seed) * 2654435761u;
        x ^= x >> 15;
        x *= 2246822519u;
        x ^= x >> 13;
        return float(x & 0xFFFF) / 65535.0f;
    };
    const auto turned = [&](const Vec3f& v) { return transform_point(v, body) - origin(body); };
    for (int born = std::max(ember_crypt::kBreathFirst, clock - kLife + 1); born <= std::min(clock, ember_crypt::kBreathLast); ++born)
        for (int n = 0; n < kEach; ++n) {
            const int seed = born * 31 + n * 7;
            const float t = (float(clock - born) + noise(seed)) / float(kLife);
            if (t > 1) continue;
            const float angle = ember_crypt::breath_turn(born) + (noise(seed + 1) - 0.5f) * 0.36f;
            const float reach = ember_crypt::kBreathReach * (0.8f + 0.3f * noise(seed + 2));
            // Down to the floor, along it, and up at the end.
            const float fall = (body(3, 1) + 4 - mouth.y) * std::min(1.0f, t * 1.7f) + 9 * t * t * noise(seed + 3);
            const Vec3f at = mouth + turned({std::sin(angle) * reach * t, 0, std::cos(angle) * reach * t}) + Vec3f{0, fall, 0};
            const float size = 1.6f + 9.5f * std::sqrt(t) * (0.7f + 0.6f * noise(seed + 4));
            const float light = t < 0.7f ? 1.0f : (1 - t) / 0.3f;
            // White-hot at the mouth, then yellow, orange, red, no two puffs alike.
            const float heat = 1 - t + (noise(seed + 6) - 0.5f) * 0.5f;
            const float red = std::clamp(0.55f + heat, 0.45f, 1.0f), green = std::clamp(heat * 1.05f - 0.05f, 0.08f, 0.95f), blue = std::clamp(heat * 1.8f - 1.15f, 0.02f, 0.8f);
            const auto byte = [](float v) { return std::uint32_t(std::clamp(v, 0.0f, 1.0f) * 255); };
            const std::uint32_t colour = byte(red) | byte(green) << 8 | byte(blue) << 16 | byte(0.8f * light) << 24;
            const float spin = noise(seed + 5) * 6.28f + t * 2;
            const Vec3f x = (right * std::cos(spin) + up * std::sin(spin)) * size, y = (up * std::cos(spin) - right * std::sin(spin)) * size;
            const auto base = std::uint32_t(fire_.positions.size());
            for (const auto& [u, v] : {std::pair{0.0f, 0.0f}, std::pair{1.0f, 0.0f}, std::pair{1.0f, 1.0f}, std::pair{0.0f, 1.0f}}) {
                fire_.positions.push_back(at + x * (u * 2 - 1) + y * (v * 2 - 1));
                fire_.normals.push_back({0, 1, 0});
                fire_.colors.push_back(colour);
                fire_.texcoords.push_back(u);
                fire_.texcoords.push_back(v);
            }
            for (const std::uint32_t corner : {0u, 1u, 2u, 0u, 2u, 3u}) fire_.indices.push_back(base + corner);
            ++flames_;
        }
    if (fire_.positions.empty()) return;
    fire_.bounds_min = fire_.bounds_max = fire_.positions.front();
    for (const auto& p : fire_.positions) {
        fire_.bounds_min = {std::min(fire_.bounds_min.x, p.x), std::min(fire_.bounds_min.y, p.y), std::min(fire_.bounds_min.z, p.z)};
        fire_.bounds_max = {std::max(fire_.bounds_max.x, p.x), std::max(fire_.bounds_max.y, p.y), std::max(fire_.bounds_max.z, p.z)};
    }
    fire_.valid = true;
    DrawItem draw = like;
    draw.geometry = &fire_;
    draw.palette.reset();
    draw.model = {};
    draw.node = nullptr;
    draw.owner = nullptr;
    draw.instance = 0;
    auto& s = draw.state;
    s = {};
    s.texture_enabled = s.blend_enabled = true;
    s.form_image = &glow_;
    s.blend_src = 4; // SRC_ALPHA
    s.blend_dst = 5; // ONE_MINUS_SRC_ALPHA: the young flames over the old ones
    s.alpha_test = s.depth_write = s.cull_enabled = false;
    s.projection = like.state.projection;
    s.view = like.state.view;
    s.viewport = like.state.viewport;
    // After everything of the world, before the panels (they have their own projection).
    const auto same = [](const auto& a, const auto& b) { return a.has_value() == b.has_value() && (!a || a->m == b->m); };
    const auto last = std::find_if(items.rbegin(), items.rend(), [&](const DrawItem& item) {
        return item.layer == like.layer && item.owner != nullptr && item.owner == like.owner && same(item.state.projection, like.state.projection);
    });
    auto at = last.base();
    while (at != items.end() && same(at->state.projection, like.state.projection) && at->layer == like.layer) ++at;
    items.insert(at, std::move(draw));
}

} // namespace dw4::game
