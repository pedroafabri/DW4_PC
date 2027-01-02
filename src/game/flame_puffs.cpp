#include "flame_puffs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace dw4::game {
using engine::DrawItem;
using engine::Vec3f;

FlamePuffs::FlamePuffs() {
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

float FlamePuffs::noise(int seed) {
    std::uint32_t x = std::uint32_t(seed) * 2654435761u;
    x ^= x >> 15;
    x *= 2246822519u;
    x ^= x >> 13;
    return float(x & 0xFFFF) / 65535.0f;
}

void FlamePuffs::begin(const engine::FrameCamera& camera) {
    mesh_ = {};
    mesh_.streamed = true;
    right_ = {camera.view(0, 0), camera.view(1, 0), camera.view(2, 0)};
    up_ = {camera.view(0, 1), camera.view(1, 1), camera.view(2, 1)};
}

void FlamePuffs::flame(const Vec3f& at, float size, float spin, float heat, float light) {
    // White-hot, then yellow, orange, red.
    puff(at, size, spin, {std::clamp(0.55f + heat, 0.45f, 1.0f), std::clamp(heat * 1.05f - 0.05f, 0.08f, 0.95f), std::clamp(heat * 1.8f - 1.15f, 0.02f, 0.8f), light});
}

void FlamePuffs::puff(const Vec3f& at, float size, float spin, const engine::Vec4f& colour) {
    const auto byte = [](float v) { return std::uint32_t(std::clamp(v, 0.0f, 1.0f) * 255); };
    const std::uint32_t packed = byte(colour.x) | byte(colour.y) << 8 | byte(colour.z) << 16 | byte(colour.w) << 24;
    const Vec3f x = (right_ * std::cos(spin) + up_ * std::sin(spin)) * size, y = (up_ * std::cos(spin) - right_ * std::sin(spin)) * size;
    const auto base = std::uint32_t(mesh_.positions.size());
    for (const auto& [u, v] : {std::pair{0.0f, 0.0f}, std::pair{1.0f, 0.0f}, std::pair{1.0f, 1.0f}, std::pair{0.0f, 1.0f}}) {
        mesh_.positions.push_back(at + x * (u * 2 - 1) + y * (v * 2 - 1));
        mesh_.normals.push_back({0, 1, 0});
        mesh_.colors.push_back(packed);
        mesh_.texcoords.push_back(u);
        mesh_.texcoords.push_back(v);
    }
    for (const std::uint32_t corner : {0u, 1u, 2u, 0u, 2u, 3u}) mesh_.indices.push_back(base + corner);
}

bool FlamePuffs::draw(const DrawItem& like, std::vector<DrawItem>& items) {
    if (mesh_.positions.empty()) return false;
    mesh_.bounds_min = mesh_.bounds_max = mesh_.positions.front();
    for (const auto& p : mesh_.positions) {
        mesh_.bounds_min = {std::min(mesh_.bounds_min.x, p.x), std::min(mesh_.bounds_min.y, p.y), std::min(mesh_.bounds_min.z, p.z)};
        mesh_.bounds_max = {std::max(mesh_.bounds_max.x, p.x), std::max(mesh_.bounds_max.y, p.y), std::max(mesh_.bounds_max.z, p.z)};
    }
    mesh_.valid = true;
    DrawItem draw = like;
    draw.geometry = &mesh_;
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
    return true;
}

} // namespace dw4::game
