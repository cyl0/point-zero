#pragma once

#include "confirmation_metrics.hpp"
#include "cup_layout.hpp"
#include <algorithm>

namespace point_zero::native::confirmation_art {
inline cup_art::Placement placement(int palette, int value, int tier) noexcept {
    const auto& native = families[palette];
    cup_art::Placement parts;
    for (unsigned i = 0; i < parts.size(); ++i)
        parts[i] = {{native.scale, native.scale}, {native.x[value][i], native.y}};
    if (tier < 0) return parts;

    // Half-alpha ink bearings in source pixels. The whole's left edge varies
    // by at most two pixels across palettes. H/L have wider plus textures.
    constexpr int whole_left[]{53, 26, 26, 39, 30, 30, 48, 29, 37, 14, 26, 14};
    struct Suffix { int right, wide_right, tuck; };
    constexpr Suffix suffixes[]{
        {95, 95, 14}, {95, 95, 14}, {95, 95, 16}, {96, 96, 11}, {95, 95, 16},
        {128, 130, 12}, {95, 96, 18}, {130, 135, 15}, {94, 94, 14}, {126, 127, 13}
    };
    const auto ink = suffixes[tier];
    // Tuck the letter into the space left by the decimal point. Centre the
    // visible pair inside the native 188x132 opening, retaining its baseline
    // and scale except when a wide pair needs the five-pixel side margins.
    parts[1].position[0] -= static_cast<float>(ink.tuck);
    const float left = parts[0].position[0] + native.scale * whole_left[value / 10 - 1];
    const float right = parts[1].position[0] + native.scale *
        ((palette == 2 || palette == 4) ? ink.wide_right : ink.right);
    const float centre = (left + right) * .5f;
    const float fit = (std::min)(1.f, 178.f / (right - left));
    for (auto& part : parts) {
        part.position = {94.f + (part.position[0] - centre) * fit, 66.f + (native.y - 66.f) * fit};
        part.scale = {native.scale * fit, native.scale * fit};
    }
    parts[2].scale = {0, 0};
    return parts;
}
} // namespace point_zero::native::confirmation_art
