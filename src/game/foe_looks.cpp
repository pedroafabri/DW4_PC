#include "foe_looks.hpp"

#include "dw4/engine/engine.hpp"
#include "dw4/engine/managers.hpp"
#include "dw4/textures.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <string_view>

namespace dw4::game {
namespace {
using engine::DrawItem;
using engine::GeometryData;
using engine::Mat4;
using engine::Vec3f;
using engine::expeditions::Look;

constexpr float kTurn = 6.2831853f;
constexpr std::uint32_t rgb(unsigned r, unsigned g, unsigned b) { return r | (g << 8) | (b << 16) | 0xFF000000u; }

using engine::cross;
using engine::dot;
using engine::length;
Vec3f unit(const Vec3f& v, const Vec3f& otherwise = {0, 1, 0}) {
    const float l = length(v);
    return l > 1e-5f ? v * (1 / l) : otherwise;
}
Vec3f origin(const Mat4& m) { return {m(3, 0), m(3, 1), m(3, 2)}; }

Mat4 frame(const Vec3f& x, const Vec3f& y, const Vec3f& z, const Vec3f& at) {
    Mat4 m;
    int row = 0;
    for (const auto* axis : {&x, &y, &z}) {
        m(row, 0) = axis->x;
        m(row, 1) = axis->y;
        m(row, 2) = axis->z;
        ++row;
    }
    m(3, 0) = at.x;
    m(3, 1) = at.y;
    m(3, 2) = at.z;
    return m;
}

void finish(GeometryData& out) {
    out.bounds_min = out.bounds_max = out.positions.front();
    for (const auto& p : out.positions) {
        out.bounds_min = {std::min(out.bounds_min.x, p.x), std::min(out.bounds_min.y, p.y), std::min(out.bounds_min.z, p.z)};
        out.bounds_max = {std::max(out.bounds_max.x, p.x), std::max(out.bounds_max.y, p.y), std::max(out.bounds_max.z, p.z)};
    }
    out.valid = true;
}

// A smooth sheet of (rows + 1) x (columns + 1) points; at(row, column) says
// where, its normals come from the neighbours and point away from `inside`.
template <class At, class Inside, class Colour>
void sheet(GeometryData& out, int rows, int columns, const At& at, const Inside& inside, const Colour& colour) {
    const auto first = std::uint32_t(out.positions.size());
    for (int r = 0; r <= rows; ++r)
        for (int c = 0; c <= columns; ++c) {
            const float u = float(c) / float(columns), v = float(r) / float(rows), e = 0.004f;
            const Vec3f p = at(u, v);
            Vec3f n = cross(at(u + e, v) - at(u - e, v), at(u, std::min(1.0f, v + e)) - at(u, std::max(0.0f, v - e)));
            const Vec3f away = unit(p - inside(u, v));
            n = unit(n, away);
            if (dot(n, away) < 0) n = n * -1.0f;
            out.positions.push_back(p);
            out.normals.push_back(n);
            out.colors.push_back(colour(u, v));
            out.texcoords.push_back(u);
            out.texcoords.push_back(v);
        }
    const auto wide = std::uint32_t(columns + 1);
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < columns; ++c) {
            const std::uint32_t a = first + std::uint32_t(r) * wide + std::uint32_t(c), b = a + 1, d = a + wide, e = d + 1;
            for (const std::uint32_t i : {a, b, e, a, e, d}) out.indices.push_back(i);
        }
}

std::uint32_t bone_colour(float light) {
    const auto shade = [&](float v) { return unsigned(std::clamp(v * light, 0.0f, 255.0f)); };
    return rgb(shade(238), shade(228), shade(200));
}

// A tube along a curve.
template <class Middle, class Radius>
void tube(GeometryData& out, int rows, int columns, const Middle& middle, const Radius& radius, const Vec3f& side) {
    const auto at = [&](float u, float v) {
        const Vec3f m = middle(v), along = unit(middle(std::min(1.0f, v + 0.01f)) - middle(std::max(0.0f, v - 0.01f)));
        const Vec3f x = unit(side - along * dot(side, along), {1, 0, 0}), y = cross(along, x);
        const float a = u * kTurn, r = radius(v);
        return m + x * (std::cos(a) * r) + y * (std::sin(a) * r);
    };
    sheet(out, rows, columns, at, [&](float, float v) { return middle(v); }, [&](float, float v) { return bone_colour(0.78f + 0.22f * std::fabs(2 * v - 1)); });
}

// From (0,0,0) to (0,1,0), knobs at both ends, about 1 wide.
void make_long_bone(GeometryData& out) {
    tube(out, 14, 10, [](float v) { return Vec3f{0, v * 1.12f - 0.06f, 0}; },
         [](float v) {
             const float end = std::min(v, 1 - v);
             return end < 0.02f ? 0.25f : 0.42f + 0.5f * std::exp(-end * end * 160);
         },
         {1, 0, 0});
    finish(out);
}

// One of the spine: a thick ring along z with a thorn up and two aside.
void make_vertebra(GeometryData& out) {
    tube(out, 6, 10, [](float v) { return Vec3f{0, 0, v - 0.5f}; }, [](float v) { return v < 0.01f || v > 0.99f ? 0.3f : 0.72f - 0.22f * std::sin(v * kTurn / 2); }, {1, 0, 0});
    for (const Vec3f& way : {Vec3f{0, 1.9f, -0.5f}, Vec3f{1.25f, -0.2f, -0.2f}, Vec3f{-1.25f, -0.2f, -0.2f}})
        tube(out, 4, 6, [&](float v) { return way * v; }, [](float v) { return 0.34f * (1 - v * 0.92f); }, {0, 0, 1});
    finish(out);
}

// A pair, hung from (0,0,0): out to both sides, down and in again.
void make_rib(GeometryData& out) {
    for (const float side : {-1.0f, 1.0f})
        tube(out, 14, 6,
             [&](float v) {
                 const float a = v * 2.75f;
                 return Vec3f{side * std::sin(a) * (1 - 0.12f * v), -(1 - std::cos(a)) * 0.92f, 0.18f * v};
             },
             [](float v) { return 0.095f * (1 - 0.45f * v); }, {0, 0, 1});
    finish(out);
}

// A paw on the floor (y 0) with three claws ahead (z).
void make_foot(GeometryData& out) {
    tube(out, 8, 12, [](float v) { return Vec3f{0, v, 0}; }, [](float v) { return v < 0.01f ? 0.2f : v > 0.99f ? 0.2f : 1.0f - 0.35f * v; }, {1, 0, 0});
    for (const float x : {-0.6f, 0.0f, 0.6f})
        tube(out, 4, 6, [&](float v) { return Vec3f{x, 0.38f - 0.3f * v, 0.6f + 0.95f * v}; }, [](float v) { return 0.3f * (1 - v * 0.9f); }, {1, 0, 0});
    finish(out);
}

// Pagumon. The picture on his body: u once round him (the middle his front),
// v from the top down.
constexpr float kBodyWide = 5.0f, kBodyHigh = 4.3f;
Vec3f body_at(float u, float v) {
    const float turn = (u - 0.5f) * kTurn, down = v * kTurn / 2;
    // Flat below, a little wider at the cheeks.
    const float y = std::cos(down), ring = std::sin(down) * (1 + 0.10f * std::exp(-(y + 0.25f) * (y + 0.25f) * 6));
    return {std::sin(turn) * ring * kBodyWide, kBodyHigh + (y < 0 ? y * 0.94f : y) * kBodyHigh, std::cos(turn) * ring * kBodyWide * 0.94f};
}
void make_body(GeometryData& out) {
    sheet(out, 28, 40, body_at, [](float, float) { return Vec3f{0, kBodyHigh, 0}; }, [](float, float) { return 0xFFFFFFFFu; });
    finish(out);
}
// One of the two long lobes on his head, for the left side: up, out and down.
void make_ear(GeometryData& out) {
    const auto middle = [](float v) { return Vec3f{6.4f * v, 3.6f * std::sin(v * 2.5f), -0.8f * v}; };
    const auto at = [&](float u, float v) {
        const Vec3f along = unit(middle(std::min(1.0f, v + 0.01f)) - middle(std::max(0.0f, v - 0.01f)));
        const Vec3f z{0, 0, 1}, across = unit(cross(z, along));
        const float wide = v < 0.005f || v > 0.995f ? 0.02f : (0.75f + 1.05f * std::sin(v * 2.9f)) * std::sqrt(1 - std::pow(v, 6.0f));
        const float a = u * kTurn;
        return middle(v) + z * (std::cos(a) * wide) + across * (std::sin(a) * wide * 0.55f);
    };
    sheet(out, 16, 12, at, [&](float, float v) { return middle(v); }, [](float, float) { return 0xFFFFFFFFu; });
    // (His own plain colour: the picture's lower edge.)
    for (std::size_t i = 0; i < out.texcoords.size(); i += 2) {
        out.texcoords[i] = 0.02f;
        out.texcoords[i + 1] = 0.55f + 0.4f * out.texcoords[i + 1];
    }
    finish(out);
}
void paint_face(engine::FormImage& image) {
    constexpr int size = 512;
    image.width = image.height = size;
    image.pixels.resize(size * size * 4);
    const auto mix = [](Vec3f a, const Vec3f& b, float share) { return a + (b - a) * std::clamp(share, 0.0f, 1.0f); };
    // (An edge of about a pixel.)
    const auto inside = [](float distance) { return std::clamp(0.5f - distance * 60, 0.0f, 1.0f); };
    for (int py = 0; py < size; ++py)
        for (int px = 0; px < size; ++px) {
            const float u = (float(px) + 0.5f) / size, v = (float(py) + 0.5f) / size;
            // Purple grey, darker below, with soft spots.
            Vec3f c = mix({0.60f, 0.55f, 0.72f}, {0.40f, 0.36f, 0.52f}, v * 1.1f - 0.1f);
            c = c * (0.97f + 0.03f * std::sin(u * 63) * std::sin(v * 41));
            const float x = (u - 0.5f) * 4, y = (0.5f - v) * 2.4f; // the face: about -1..1
            const float ax = std::fabs(x);
            // Eyes: a slanted oval, red, with a slit and a spark; a dark lid above.
            const float ex = ax - 0.36f, ey = y - 0.20f - 0.30f * ex;
            const float eye = std::sqrt(ex * ex / 0.052f + ey * ey / 0.034f) - 1;
            c = mix(c, {0.09f, 0.06f, 0.12f}, inside(eye * 0.18f - 0.04f));
            c = mix(c, {1.0f, 0.93f, 0.62f}, inside(eye * 0.18f));
            const float iris = std::sqrt(ex * ex + ey * ey) - 0.105f;
            c = mix(c, {0.86f, 0.10f, 0.12f}, std::min(inside(iris), inside(eye * 0.18f)));
            c = mix(c, {0.10f, 0.02f, 0.04f}, std::min(inside(std::sqrt(ex * ex / 0.16f + ey * ey) - 0.085f), inside(eye * 0.18f)));
            const float sx = x - (x > 0 ? 0.40f : -0.32f), sy = y - 0.27f;
            c = mix(c, {1, 1, 1}, inside(std::sqrt(sx * sx + sy * sy) - 0.032f));
            // The grin, wide and open, with small teeth and two fangs.
            const float top = -0.16f + 0.20f * x * x, bottom = -0.42f + 0.52f * x * x;
            const float mouth = std::max(y - top, bottom - y);
            c = mix(c, {0.09f, 0.05f, 0.11f}, inside(mouth - 0.022f) * inside(ax - 0.80f));
            const float open = inside(mouth) * inside(ax - 0.76f);
            Vec3f within = mix({0.44f, 0.05f, 0.12f}, {0.92f, 0.36f, 0.42f}, inside((std::sqrt(x * x * 2.2f + (y + 0.44f) * (y + 0.44f) * 5) - 0.30f)));
            const float at = std::fabs(ax - 0.42f);
            const float tooth = at < 0.09f ? 0.15f * (1 - at / 0.09f) : 0.045f * std::fabs(std::sin(x * 21));
            within = mix(within, {1.0f, 0.99f, 0.93f}, inside(top - tooth - y));
            c = mix(c, within, open);
            auto* pixel = &image.pixels[std::size_t(py * size + px) * 4];
            pixel[0] = std::uint8_t(std::clamp(c.x, 0.0f, 1.0f) * 255);
            pixel[1] = std::uint8_t(std::clamp(c.y, 0.0f, 1.0f) * 255);
            pixel[2] = std::uint8_t(std::clamp(c.z, 0.0f, 1.0f) * 255);
            pixel[3] = 255;
        }
}

// How Pagumon acts out a sequence of the Goburimon he stands on: a hop (y),
// a way ahead (z), how flat he is and how far he leans back, his ears.
struct Pose {
    float hop{}, ahead{}, high = 1, lean{}, ears{}, size = 1;
};
Pose act(std::string_view sequence, float t, float beat) {
    Pose p;
    if (sequence == "SQ_WALK") {
        const float step = std::fmod(t, 20.0f) / 20;
        const float air = std::sin(step * kTurn / 2);
        p.hop = 3.4f * air;
        p.high = step < 0.12f || step > 0.88f ? 0.80f : 1 + 0.12f * air;
        p.lean = -0.14f * std::cos(step * kTurn / 2);
        p.ears = 0.55f * std::cos(step * kTurn / 2);
    } else if (sequence.starts_with("SQ_ATCK")) {
        // Down, a leap at the player, and back.
        const float s = t / 30;
        if (s < 0.3f) p.high = 1 - 0.9f * s;
        else if (s < 1) {
            const float leap = (s - 0.3f) / 0.7f;
            p.hop = 4.5f * std::sin(leap * kTurn / 2);
            p.ahead = 5.5f * std::sin(leap * kTurn / 2);
            p.high = 1.12f;
            p.lean = -0.5f * std::sin(leap * kTurn / 2);
            p.ears = -0.8f * std::sin(leap * kTurn / 2);
        }
    } else if (sequence == "SQ_DDMG") {
        const float s = std::min(1.0f, t / 34);
        p.hop = 7 * std::sin(s * kTurn / 2);
        p.ahead = -6 * s;
        p.lean = 4.7f * s;
        p.ears = 0.9f;
        p.size = 1 - 0.75f * s * s;
    } else if (sequence.ends_with("DMG") || sequence == "SQ_PUSHED") {
        const float s = std::max(0.0f, 1 - t / 18);
        p.high = 1 - 0.32f * s * std::fabs(std::cos(t * 0.5f));
        p.ahead = -2 * s;
        p.lean = 0.35f * s;
        p.ears = 0.8f * s;
    } else if (sequence.starts_with("SQ_ENTR")) {
        const float s = std::min(1.0f, t / 24);
        p.hop = 5 * std::sin(s * kTurn / 2);
        p.size = 0.3f + 0.7f * s;
    } else if (sequence == "SQ_SLEP" || sequence == "SQ_STUN") {
        p.high = 0.84f + 0.03f * std::sin(beat * 0.05f);
        p.ears = 0.7f;
    } else {
        p.high = 1 + 0.035f * std::sin(beat * 0.09f);
        p.ears = 0.12f * std::sin(beat * 0.09f + 1);
    }
    return p;
}

} // namespace

std::array<std::uint8_t, 3> foe_colour(Look look, std::array<std::uint8_t, 3> from) {
    const float r = float(from[0]) / 255, g = float(from[1]) / 255, b = float(from[2]) / 255;
    const float high = std::max({r, g, b}), low = std::min({r, g, b}), span = high - low;
    float h = 0, s = high > 0 ? span / high : 0, v = high;
    if (span > 0) {
        if (high == r) h = 60 * (g - b) / span;
        else if (high == g) h = 120 + 60 * (b - r) / span;
        else h = 240 + 60 * (r - g) / span;
        if (h < 0) h += 360;
    }
    const auto set = [&](float hue, float share, float light) {
        h = hue;
        s = std::clamp(share, 0.0f, 1.0f);
        v = std::clamp(light, 0.0f, 1.0f);
    };
    const bool green = h >= 55 && h <= 190 && s > 0.15f, brown = h < 50 && s > 0.25f;
    switch (look) {
    case Look::snow_goburimon:
        if (green) set(203, s * 0.60f, std::pow(v, 0.72f) * 1.14f);
        else if (brown) set(210, 0.10f, std::pow(v, 0.55f) * 1.18f);
        break;
    case Look::shamamon:
        if (green) set(22, s * 1.2f + 0.15f, std::pow(v, 0.8f) * 1.05f);
        else if (brown) set(42, 0.26f, std::pow(v, 0.5f) * 1.12f); // the club is a bone
        break;
    case Look::hyogamon:
        if (green) set(206, s * 0.72f + 0.04f, std::pow(v, 0.72f) * 1.12f);
        else if (s < 0.25f) set(h, s * 0.4f, std::pow(v, 0.65f) * 1.12f);
        break;
    case Look::fugamon:
        if (green) set(19, s * 1.2f + 0.2f, std::pow(v, 0.8f));
        break;
    case Look::geremon:
        if (green) set(50, s * 1.1f + 0.1f, std::pow(v, 0.6f) * 1.1f);
        break;
    case Look::akatorimon:
        if (h > 215 && h < 345 && s > 0.12f) set(357, s * 1.2f + 0.25f, std::pow(v, 0.7f) * 1.12f);
        else if (v < 0.34f && s < 0.45f) set(355, 0.9f, 0.45f + v); // the dark feathers of the crest
        break;
    case Look::skull_mammothmon:
        if (s < 0.15f || (h > 160 && h < 260)) set(44, 0.92f - 0.5f * std::max(0.0f, v - 0.55f), std::pow(v, 0.55f) * 1.25f); // the mask
        else if (h < 72 && s < 0.36f && v > 0.5f) set(h, s * 0.6f, std::pow(v, 0.6f) * 1.12f); // the tusks
        else if (h > 260 && h < 345) set(300, 0.2f, v * 0.35f);
        else set(43, 0.17f, std::pow(v, 0.45f) * 0.98f); // the fur: bare skull
        break;
    case Look::pagumon: break;
    }
    const float c = v * s, m = v - c, k = c * (1 - std::fabs(std::fmod(h / 60, 2.0f) - 1));
    const int sector = int(h / 60) % 6;
    const float parts[6][3] = {{c, k, 0}, {k, c, 0}, {0, c, k}, {0, k, c}, {k, 0, c}, {c, 0, k}};
    std::array<std::uint8_t, 3> out{};
    for (std::size_t i = 0; i < 3; ++i) out[i] = std::uint8_t(std::clamp(parts[sector][i] + m, 0.0f, 1.0f) * 255 + 0.5f);
    return out;
}

FoeLooks::FoeLooks() {
    make_long_bone(shapes_[long_bone]);
    make_vertebra(shapes_[vertebra]);
    make_rib(shapes_[rib]);
    make_foot(shapes_[foot]);
    make_body(shapes_[body]);
    make_ear(shapes_[ear]);
    paint_face(face_);
}

const engine::Node* FoeLooks::node(int index, int part) {
    auto& own = nodes_[index];
    while (int(own.size()) <= part) {
        own.push_back(std::make_unique<engine::Node>());
        own.back()->kind = engine::NodeKind::geometry;
    }
    return own[std::size_t(part)].get();
}

// Every family wears one texture; its picture in a look is made once.
const engine::FormImage* FoeLooks::image(Look look, const DrawItem& like) {
    auto& made = images_[std::size_t(look)];
    if (made) return made->pixels.empty() ? nullptr : made.get();
    if (!like.state.texture) return nullptr;
    made = std::make_unique<engine::FormImage>();
    try {
        const auto& source = like.state.texture->image;
        const auto picture = dw4::decode_igb_texture(*source.document(), source.reference());
        made->pixels.assign(picture.rgba.begin(), picture.rgba.end());
        made->width = int(picture.width);
        made->height = int(picture.height);
        for (std::size_t i = 0; i + 3 < made->pixels.size(); i += 4) {
            const auto to = foe_colour(look, {made->pixels[i], made->pixels[i + 1], made->pixels[i + 2]});
            std::copy(to.begin(), to.end(), made->pixels.begin() + std::ptrdiff_t(i));
        }
    } catch (const std::exception&) {
        made->pixels.clear(); // the disc's colours stay
        return nullptr;
    }
    return made.get();
}

void FoeLooks::replace(const engine::Engine& engine, std::vector<DrawItem>& items, engine::ShadowFrame& shadow) {
    recoloured_ = pagumon_ = skeletons_ = 0;
    if (!engine::expeditions::current(engine)) {
        motions_.clear();
        return;
    }
    const auto* models = engine.get<engine::ModelCtrlManager>();
    const auto* actions = engine.get<engine::ActionManager>();
    if (!models || !actions) return;
    int index = -1;
    for (const auto& ram : models->rams()) {
        ++index;
        const auto* kind = ram->generated && ram->node ? engine::expeditions::foe(ram->record) : nullptr;
        if (!kind || ram->info_name != kind->family) continue;
        const auto owned = [&](const DrawItem& item) { return item.owner == ram->node && item.geometry; };
        const auto skinned = [&](const DrawItem& item) { return owned(item) && item.palette; };
        const auto first = std::find_if(items.begin(), items.end(), skinned);
        if (first == items.end()) continue;
        if (kind->look != Look::pagumon) {
            const auto* picture = image(kind->look, *first);
            if (!picture) continue;
            for (auto& item : items)
                if (skinned(item)) {
                    item.state.texture = nullptr;
                    item.state.texture_enabled = true;
                    item.state.form_image = picture;
                }
            ++recoloured_;
        }
        const Mat4 place = ram->node->runtime_matrix.value_or(ram->node->matrix);
        std::vector<DrawItem> made;
        const DrawItem like = *first;
        // A part made here, drawn with the body's lights and fog.
        const auto put = [&](Shape shape, const Mat4& at, const engine::FormImage* picture) {
            const int part = int(made.size());
            if (part >= kParts) return;
            DrawItem item;
            item.geometry = &shapes_[shape];
            item.node = node(index, part);
            item.model = at;
            item.state = like.state;
            item.state.texture = nullptr;
            item.state.texture_enabled = picture != nullptr;
            item.state.texture_matrix.reset();
            item.state.texcoord_source = 0;
            item.state.form_image = picture;
            item.state.vertex_blend = false;
            item.state.cull_enabled = false;
            item.layer = like.layer;
            item.order = like.order;
            item.instance = like.instance ^ (0x9E3779B97F4A7C15ull * (std::uint64_t(part) + 1));
            item.owner = ram->node;
            made.push_back(std::move(item));
        };
        if (kind->look == Look::pagumon) {
            auto& motion = motions_[index];
            const auto serial = std::uint64_t(ram->sequence_serial);
            if (motion.serial != serial || motion.since > engine.frame() || motion.since == 0) motion = {serial, engine.frame()};
            const auto pose = act(ram->seq_name, float(engine.frame() - motion.since), float(engine.frame() + std::uint64_t(index) * 37));
            // He leans round his middle.
            const float c = std::cos(pose.lean), s = std::sin(pose.lean), size = pose.size, wide = size / std::sqrt(pose.high);
            Mat4 shape, down, turn, move;
            down(3, 1) = -kBodyHigh;
            shape(0, 0) = shape(2, 2) = wide;
            shape(1, 1) = pose.high * size;
            turn(1, 1) = c;
            turn(1, 2) = -s;
            turn(2, 1) = s;
            turn(2, 2) = c;
            move(3, 1) = kBodyHigh * pose.high * size + pose.hop;
            move(3, 2) = pose.ahead;
            const Mat4 whole = down * shape * turn * move * place;
            put(body, whole, &face_);
            for (const float side : {1.0f, -1.0f}) {
                Mat4 on, lift;
                const float a = 0.25f - 0.6f * pose.ears;
                lift(0, 0) = std::cos(a) * side;
                lift(0, 1) = std::sin(a);
                lift(1, 0) = -std::sin(a) * side;
                lift(1, 1) = std::cos(a);
                on(3, 0) = side * 1.7f;
                on(3, 1) = kBodyHigh * 1.86f;
                put(ear, lift * on * whole, &face_);
            }
            ++pagumon_;
        } else if (kind->look == Look::skull_mammothmon) {
            const auto* action = actions->find(ram->info_name, ram->index);
            if (!action || action->actors.empty() || !action->actors.front()) continue;
            const auto& pose = action->traversed;
            if (!pose.skeleton || pose.bind_pose) continue;
            const auto& skeleton = *pose.skeleton;
            const Mat4 to_world = action->actors.front()->actor_matrix * place;
            const auto bone = [&](std::string_view name) -> int {
                for (std::size_t i = 0; i < skeleton.names.size() && i < pose.bone_world.size(); ++i)
                    if (skeleton.names[i] == name) return int(i);
                return -1;
            };
            // The head of the disc's mesh alone.
            if (!mask_.valid) {
                const auto& whole = *like.geometry;
                // (its places in the mesh's own palette: the head with the tusks, and the mouth)
                const auto of_head = [&](std::uint32_t v) {
                    const auto at = std::size_t(v) * std::size_t(whole.weight_count);
                    return whole.weight_count > 0 && at < whole.blend_indices.size() && (whole.blend_indices[at] == 5 || whole.blend_indices[at] == 12);
                };
                mask_.positions = whole.positions;
                mask_.normals = whole.normals;
                mask_.colors = whole.colors;
                mask_.texcoords = whole.texcoords;
                mask_.weights = whole.weights;
                mask_.blend_indices = whole.blend_indices;
                mask_.weight_count = whole.weight_count;
                mask_.bounds_min = whole.bounds_min;
                mask_.bounds_max = whole.bounds_max;
                for (std::size_t i = 0; i + 2 < whole.indices.size(); i += 3)
                    if (of_head(whole.indices[i])) mask_.indices.insert(mask_.indices.end(), whole.indices.begin() + std::ptrdiff_t(i), whole.indices.begin() + std::ptrdiff_t(i) + 3);
                mask_.valid = !mask_.indices.empty();
                if (!mask_.valid) continue; // (another mesh: the gold one stays whole)
            }
            const auto spot = [&](std::string_view name) {
                const int at = bone(name);
                return at < 0 ? origin(place) : engine::transform_point(origin(pose.bone_world[std::size_t(at)]), to_world);
            };
            const float size = kind->size;
            const Vec3f up = unit({place(1, 0), place(1, 1), place(1, 2)}), ahead = unit({place(2, 0), place(2, 1), place(2, 2)}, {0, 0, 1});
            const auto limb = [&](const Vec3f& a, const Vec3f& b, float thick) {
                const Vec3f y = b - a, along = unit(y);
                const Vec3f x = unit(cross(along, ahead), {1, 0, 0}), z = cross(x, along);
                put(long_bone, frame(x * (thick * size), y, z * (thick * size), a), nullptr);
            };
            const auto spine = [&](const Vec3f& at, const Vec3f& way, float wide, float deep) {
                const Vec3f z = unit(way, ahead), x = unit(cross(up, z), {1, 0, 0}), y = cross(z, x);
                put(vertebra, frame(x * (wide * size), y * (wide * size), z * (deep * size), at), nullptr);
            };
            // The spine from the tail to the skull, and the ribs under it.
            const std::array<Vec3f, 6> back{spot("Tail_0"), spot("KOSI_0"), spot("Body0"), spot("Body1"), spot("Neck"), spot("Face")};
            for (std::size_t i = 0; i + 1 < back.size(); ++i) {
                const Vec3f way = back[i + 1] - back[i];
                const int count = std::clamp(int(length(way) / (1.9f * size) + 0.5f), 1, 5);
                for (int k = 0; k < count; ++k) spine(back[i] + way * ((float(k) + 0.5f) / float(count)), way, 1.55f, 1.5f);
            }
            for (int k = 0; k < 7; ++k) {
                const float share = float(k) / 6 * 2;
                const auto from = std::size_t(std::min(int(share), 1));
                const Vec3f a = back[1 + from], b = back[2 + from], at = a + (b - a) * (share - float(from));
                const Vec3f z = unit(b - a, ahead), x = unit(cross(up, z), {1, 0, 0}), y = cross(z, x);
                const float wide = 5.2f + 1.5f * std::sin(float(k) / 6 * kTurn / 2), deep = 5.3f + 0.9f * std::sin(float(k) / 6 * kTurn / 2);
                put(rib, frame(x * (wide * size), y * (deep * size), z * (5.4f * size), at), nullptr);
            }
            const std::array<Vec3f, 4> tail{back[0], spot("Tail_1"), spot("Tail_2"), spot("Tail_3")};
            for (std::size_t i = 0; i + 1 < tail.size(); ++i) spine(tail[i] + (tail[i + 1] - tail[i]) * 0.5f, tail[i] - tail[i + 1], 0.85f - 0.18f * float(i), 2.1f);
            // The trunk: smaller and smaller ones.
            const std::array<const char*, 6> nose{"Nose00", "Nose01", "Nose02", "Nose03", "Nose04", "Nose05"};
            for (std::size_t i = 0; i + 1 < nose.size(); ++i) {
                const Vec3f a = spot(nose[i]), b = spot(nose[i + 1]);
                const int count = std::clamp(int(length(b - a) / (1.6f * size) + 0.5f), 1, 3);
                for (int n = 0; n < count; ++n) spine(a + (b - a) * ((float(n) + 0.5f) / float(count)), a - b, 1.15f - 0.13f * float(i), 1.35f);
            }
            // The legs, hung from the shoulders and the hip.
            for (const auto& [leg, root] : {std::pair{"LEG_FL0", 3}, std::pair{"LEG_FR0", 3}, std::pair{"LEG_BL0", 1}, std::pair{"LEG_BR0", 1}}) {
                std::array<Vec3f, 4> at;
                for (std::size_t i = 0; i < 4; ++i) at[i] = spot(std::string(leg) + char('0' + i));
                limb(back[std::size_t(root)], at[0], 1.35f);
                limb(at[0], at[1], 1.6f);
                limb(at[1], at[2], 1.25f);
                const Vec3f side = unit(cross(up, ahead), {1, 0, 0});
                const Vec3f floor = at[3] - up * std::min(1.2f * size, std::max(0.0f, dot(at[3] - origin(place), up)));
                put(foot, frame(side * (1.9f * size), up * (std::max(1.2f * size, dot(at[2] - floor, up))), ahead * (1.9f * size), floor), nullptr);
            }
            ++skeletons_;
        } else continue;
        // Every list: the disc's own body away, or its head alone, and the parts.
        const auto swap = [&](std::vector<DrawItem>& list) {
            const auto at = std::find_if(list.begin(), list.end(), skinned);
            if (at == list.end()) return;
            const auto before = std::count_if(list.begin(), at, [&](const DrawItem& item) { return !owned(item); });
            std::vector<DrawItem> parts;
            if (kind->look == Look::skull_mammothmon) {
                parts.push_back(*at);
                parts.back().geometry = &mask_;
                parts.back().state.cull_enabled = false;
            }
            for (auto item : made) {
                item.state.view = at->state.view;
                item.state.projection = at->state.projection;
                item.state.viewport = at->state.viewport;
                parts.push_back(std::move(item));
            }
            std::erase_if(list, owned);
            list.insert(list.begin() + before, std::make_move_iterator(parts.begin()), std::make_move_iterator(parts.end()));
        };
        swap(items);
        swap(shadow.casters);
    }
}

} // namespace dw4::game
