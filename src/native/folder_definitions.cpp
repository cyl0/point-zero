#include "folder_definitions.hpp"
#include "folder_metrics.hpp"

#include <cstdio>

namespace point_zero::native {
namespace {
constexpr const char* parent_rows[]{
    "so_dif1", "so_dif2", "so_dif3", "so_dif4", "so_dif5", "so_dif6",
    "so_dif7", "so_dif8", "so_dif9", "so_dif10", "so_dif11", "so_dif12",
};
constexpr const char* parent_hovers[]{
    "ss_dif1", "ss_dif2", "ss_dif3", "ss_dif4", "ss_dif5", "ss_dif6",
    "ss_dif7", "ss_dif8", "ss_dif9", "ss_dif10", "ss_dif11", "ss_dif12",
};
struct FolderTable {
    struct Names { char row[24], hover[24]; };
    Names names[12][10]{};
    CategoryDefinition entries[12][22]{};

    FolderTable() {
        for (int level = 0; level < 12; ++level) {
            for (int part = 0; part < 22; ++part) {
                auto& entry = entries[level][part];
                entry.default_sort = part == 0 ? 0 : 1;
                entry.difficulty_switchable = entry.difficulty_locked = 1;
                entry.hover_header = "ss_difficulty";
                entry.ticker = "";
                entry.bar_background = part == 0 ? "so_b_difficulty" : "so_b_djlevel";
                if (part == 0) {
                    entry.bar_text = parent_rows[level];
                    entry.hover_subheader = parent_hovers[level];
                } else if (part < 12) {
                    const auto image = (level * 11 + part - 1) * 2;
                    entry.bar_text = folder_art::images[image].name;
                    entry.hover_subheader = folder_art::images[image + 1].name;
                } else {
                    const int glyph = part - 12;
                    auto& name = names[level][glyph];
                    std::snprintf(name.row, sizeof(name.row), "pz_trow_%d_%d", level + 1, glyph);
                    std::snprintf(name.hover, sizeof(name.hover), "pz_thov_%d_%d", level + 1, glyph);
                    entry.bar_text = name.row;
                    entry.hover_subheader = name.hover;
                }
            }
        }
    }
};
} // namespace

const CategoryDefinition& folder_definition(int level, int part, int tier) noexcept {
    static const FolderTable folders;
    return folders.entries[level - 1][tier < 0 ? part : 12 + tier];
}
} // namespace point_zero::native
