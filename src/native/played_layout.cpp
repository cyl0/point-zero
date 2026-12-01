#include "played_layout.hpp"
#include "played_metrics.hpp"
#include "stepup_metrics.hpp"

#include <cmath>
#include <string_view>

namespace point_zero::native::played_art {
namespace {
constexpr int stepup_begin = static_cast<int>(std::size(detail::image_table));
// Each tier bank inherits the crop origin, scale and baseline of its 8.
struct TierGroup {
    const char* prefix;
    int reference;
    int bs_plus_width{}, a_plus_width{}; // Packed widths for B+/S+ and A+.
};
constexpr TierGroup tier_groups[]{
    {"pz_played_t_hud_", detail::hud_begin + 8, 42, 39},
    {"pz34_results_t_result_b_suffix_", detail::result_begin + 20, 32, 30},
    {"pz34_results_t_result_n_suffix_", detail::result_begin + 1 * detail::family_images + 20, 34, 32},
    {"pz34_results_t_result_h_suffix_", detail::result_begin + 2 * detail::family_images + 20, 33, 31},
    {"pz34_results_t_result_a_suffix_", detail::result_begin + 3 * detail::family_images + 20, 32, 30},
    {"pz34_results_t_result_l_suffix_", detail::result_begin + 4 * detail::family_images + 20, 31, 30},
    {"pz34_stepup_t_stepup_b_suffix_", stepup_begin + 20},
    {"pz34_stepup_t_stepup_n_suffix_", stepup_begin + 1 * detail::family_images + 20},
    {"pz34_stepup_t_stepup_h_suffix_", stepup_begin + 2 * detail::family_images + 20},
    {"pz34_stepup_t_stepup_a_suffix_", stepup_begin + 3 * detail::family_images + 20},
    {"pz34_stepup_t_stepup_l_suffix_", stepup_begin + 4 * detail::family_images + 20},
};
constexpr auto tier_names = [] {
    std::array<std::array<char, 48>, std::size(tier_groups) * 10> names{};
    for (std::size_t i = 0; i < names.size(); ++i) {
        const std::string_view prefix = tier_groups[i / 10].prefix;
        for (std::size_t j = 0; j < prefix.size(); ++j) names[i][j] = prefix[j];
        names[i][prefix.size()] = static_cast<char>('0' + i % 10);
    }
    return names;
}();
constexpr auto all_images = [] {
    std::array<Image, image_count> result{};
    std::size_t index{};
    for (const auto image : detail::image_table) result[index++] = image;
    for (const auto image : detail::stepup_images) result[index++] = image;
    for (std::size_t i = 0; i < tier_names.size(); ++i) {
        const auto& group = tier_groups[i / 10];
        const auto glyph = i % 10;
        auto image = result[group.reference];
        if (group.bs_plus_width && (glyph == 5 || glyph == 9)) image.width = group.bs_plus_width;
        if (group.a_plus_width && glyph == 7) image.width = group.a_plus_width;
        image.name = tier_names[i].data();
        result[index++] = image;
    }
    return result;
}();
static_assert(image_count == numeric_image_count + tier_names.size());
static_assert(numeric_image_count == std::size(detail::image_table) + std::size(detail::stepup_images));
static_assert(std::size(detail::stepup_images) == 5 * detail::family_images);
}
std::span<const Image> images() noexcept { return all_images; }

Plan make(Surface surface, int difficulty, int tenths, int tier) noexcept {
    if ((surface != Surface::hud &&
         surface != Surface::result && surface != Surface::stepup) || difficulty < 0 || difficulty > 4 ||
        tenths < 10 || tenths > 129) return {};

    const int whole = tenths / 10, fraction = tier < 0 ? tenths % 10 : 8;
    const float point_scale = tier < 0 ? 1.f : 0.f;
    const int group = surface == Surface::hud ? 0 : (surface == Surface::stepup ? 6 : 1) + difficulty;
    const int suffix = static_cast<int>(numeric_image_count) + group * 10 + tier;
    if (surface == Surface::stepup) {
        const auto base = stepup_begin + difficulty * detail::family_images;
        const int wi = base + whole - 1, fi = tier < 0 ? base + 12 + fraction : suffix, pi = base + 22;
        const auto& w = detail::stepup_wholes[difficulty * 12 + whole - 1];
        const auto& f = all_images[fi]; const auto& p = all_images[pi];
        // Prepared 30px fraction column and 8px point, separated by 3px.
        // Their crop offsets include the complete native-width feather. The
        // narrow 1 bearing is in the texture; all digits take this same path.
        // The wider plus faces reach left within the same feathered canvas.
        const float plus_gap = tier == 5 || tier == 9 ? 6.f : tier == 7 ? 2.f : 0.f;
        const float offset = tier < 0 ? 14.f : 5.f + plus_gap;
        const float width = w.advance + offset + 30;
        const float left = std::round((difficulty == 2 ? 74.5f : 75.f) - width / 2);
        Plan out{{{{wi, 1, left - w.left, 0},
                   {pi, point_scale, left + w.advance + 3 + static_cast<float>(p.x), w.baseline + static_cast<float>(p.y)},
                   {fi, 1, left + w.advance + offset + static_cast<float>(f.x), w.baseline + static_cast<float>(f.y)}}}, 3, width, false};
        if (difficulty == 4) {
            const auto& placement = detail::stepup_leggendaria[whole * 10 + fraction];
            for (std::size_t i = 0; i < out.parts.size(); ++i) {
                out.parts[i].x = placement.x[i];
                out.parts[i].y = placement.y[i];
            }
            if (tier >= 0) {
                // The L family has its own authored crop and placement table.
                out.parts[0].x += 4 - plus_gap / 2;
                out.parts[2].x += plus_gap / 2 - 5;
            }
        }
        return out;
    }
    const int base = surface == Surface::hud ? detail::hud_begin :
        detail::result_begin + difficulty * detail::family_images;
    const int wi = base + (surface == Surface::hud ? whole : whole - 1);
    const int fi = tier < 0 ? base + (surface == Surface::hud ? fraction : 12 + fraction) : suffix;
    const int pi = base + (surface == Surface::hud ? 13 : 22);
    const auto& w = detail::image_table[wi];
    const auto& f = all_images[fi];
    const auto& d = detail::image_table[pi];
    const float ww = static_cast<float>(w.width);
    const float dw = tier < 0 ? static_cast<float>(d.width) : 2.f;

    // Ordinary make() in point_zero_played_layout.hpp, retained at
    // 09_outputs/research_v1_playlister51_20261001/candidate/source/src/.
    Plan out;
    if (surface == Surface::result) {
        const float bearing = detail::result_left_bearing[difficulty][whole >= 10];
        out.width = ww - bearing + dw + static_cast<float>(f.width);
        out.extends_result_plate = out.width > 200;
        const float extension = out.extends_result_plate ? out.width - 200 : 0;
        const float left = std::round((200 - extension - out.width) / 2 - bearing);
        out.parts = {{{wi, 1, left, 0},
                      {pi, point_scale, left + ww, 21.f - static_cast<float>(d.height)},
                      {fi, 1, left + ww + dw, static_cast<float>(f.y)}}};
    } else {
        // Limit the combined HUD 7.7 tuck to 7px: its upper bars still need
        // clearance (2px at alpha >=64 in the retained native raster).
        const float whole_kern = tier < 0 && whole == 7 ? -4.f : 0.f;
        const float fraction_kern = fraction == 7 ? -3.f : 0.f;
        out.width = ww + dw + static_cast<float>(f.width) + whole_kern + fraction_kern;
        const float left = static_cast<float>(w.x);
        out.parts = {{{wi, 1, left, static_cast<float>(w.y)},
                      {pi, point_scale, left + ww + whole_kern, 19.f - static_cast<float>(d.height)},
                      {fi, 1, left + ww + dw + whole_kern + fraction_kern, static_cast<float>(f.y)}}};
    }
    out.count = 3;
    return out;
}

ResultPlate select_result_plate(int players, int sole, int player, const char* leaf) noexcept {
    if (!leaf || player < 0 || player > 1) return {};
    const std::string_view path = leaf;
    if (players == 1 && sole == player && path == "diff_number")
        return {2, 31, 5, "iidxlab_result_plate", false};
    if (players == 2 && player == 0 && path == "diff_number_1p")
        return {3, 36, 6, "iidxlab_result_plate_1p", false};
    if (players == 2 && player == 1 && path == "diff_number_2p")
        return {4, 36, 5, "iidxlab_result_plate_2p", true};
    return {};
}

std::span<const NotesRole> notes_roles() noexcept { return detail::notes; }

namespace {
float extension(float width) noexcept {
    return std::isfinite(width) && width > 200 && width <= 264 ? width - 200 : 0;
}
} // namespace

float number_shift(const ResultPlate& plate, float width) noexcept {
    return plate && plate.mirrored ? extension(width) : 0;
}

float notes_offset(int player, float width) noexcept {
    if (player < 0 || player > 1) return 0;
    return player == 0 ? -extension(width) : extension(width);
}
} // namespace point_zero::native::played_art
