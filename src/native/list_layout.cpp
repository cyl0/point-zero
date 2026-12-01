#include "list_layout.hpp"
#include "list_metrics.hpp"

#include <cmath>
#include <cstdio>

namespace point_zero::native::list_art {
bool glyph_name(int difficulty, bool compact, int glyph, char (&name)[48]) noexcept {
    if (glyph == 13) return false; // The old stock point is not used by B84.
    if (glyph <= 12)
        std::snprintf(name, sizeof(name), "lab_lg_%d_%02d%s", difficulty, glyph, compact ? "s" : "");
    else if (glyph < first_tier_glyph)
        std::snprintf(name, sizeof(name), compact ? "pz_lfc_%d_%d" : "pz_lf_%d_%d",
                      difficulty, glyph == 24 ? 13 : glyph - 14);
    else
        std::snprintf(name, sizeof(name), "pz_list_t_%c_compact_whole_%d", "bnhal"[difficulty],
                      glyph - first_tier_glyph);
    return true;
}

bool placement(bool compact, int tenths, Placement& out, int tier) noexcept {
    if (tenths < 10 || tenths > 129) return false;

    const int whole_glyph = tenths / 10;
    const auto whole_width = detail::whole_widths[int(compact)][whole_glyph - 1];
    if (tier >= 0) {
        constexpr int letter_widths[]{22, 22, 22, 22, 22, 34, 22, 33, 22, 34};
        constexpr int gap = 2;
        const int x = (window_width - whole_width - gap - letter_widths[tier]) / 2 - 7;
        out = {{{whole_glyph, x, 0}, {24, 0, 0},
                {first_tier_glyph + tier, x + whole_width + gap, compact ? 0 : 9}}};
        return true;
    }
    // Approved B84 study(..., mode=2) from list_ux_layout.hpp in
    // 09_outputs/research_v1_playlister51_20261001/candidate/source/src/.
    // Center the native whole in the original 60px window at unit scale.
    const float whole_x = (60.0f - static_cast<float>(whole_width)) / 2.0f;
    const float point_face_x = whole_x + static_cast<float>(whole_width) + 2.0f;

    // API coordinates are offsets from the incoming native draw origin:
    // x = round(sourcepart.x) - 7, y = round(sourcepart.y).
    // The native draw's incoming-origin adjustment is already included here;
    // callers add these offsets directly and must not subtract another 7.
    const auto x = [](float source_x) noexcept {
        return static_cast<int>(std::round(source_x)) - 7;
    };
    // Final SVG cells already contain their effects and transparent bearings:
    // point has 4px padding; fraction has 2px left and 3px top allowance.
    // The point face is 4px high; fraction faces are ordinary 14px / compact 10px.
    // Every returned whole, point and fraction is drawn at scale 1.
    const Placement result{{
        {whole_glyph, x(whole_x), 0},
        {24, x(point_face_x - 4.0f), compact ? 11 : 20},
        {14 + tenths % 10, x(point_face_x + 4.0f), compact ? 6 : 11},
    }};
    out = result;
    return true;
}

} // namespace point_zero::native::list_art
