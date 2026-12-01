#pragma once
#include <array>

namespace point_zero::native::list_art {
struct Part { int glyph{}, x{}, y{}; }; // Incoming-origin offsets, including X-7; scale1.
using Placement = std::array<Part, 3>; // Native whole, point, final-size fraction.
// Approved B84 geometry only. Glyphs1..12 are native wholes,14..23 final-size
// fractions,24 the final-size point. Invalid requests leave output unchanged.
inline constexpr int first_tier_glyph = 25, glyph_count = first_tier_glyph + 10;
// Preload enumerates difficulties 0..4 and glyphs [1, glyph_count). Skip slot 13.
bool glyph_name(int difficulty, bool compact, int glyph, char (&name)[48]) noexcept;
bool placement(bool compact, int tenths, Placement&, int tier = -1) noexcept;
inline constexpr int window_width = 84, title_delta = 24;
} // namespace point_zero::native::list_art
