#include "catalog.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <set>
#include <stdexcept>

namespace point_zero::native {
namespace {

bool valid_native_key(ratings::Key key) noexcept {
    return key.song > 0 && key.style >= 0 && key.style <= 1 &&
           key.difficulty >= 0 && key.difficulty <= 4;
}

void set_tier(CatalogRow& row, int rank, const std::vector<int>& tiers) {
    row.effective_tenths = row.native_level * 10 + rank;
    row.tier = tiers.at(rank);
    row.assigned = true;
}

struct TierLevel {
    std::vector<std::pair<double, int>> anchors;
    std::set<int> songs;
    std::array<bool, 5> difficulties{};
    std::vector<std::pair<CatalogRow*, double>> missing;

    void fill(const std::vector<int>& tiers) {
        if (missing.empty() || songs.size() < ratings::affine::minimum_anchors) return;
        std::sort(anchors.begin(), anchors.end());
        std::vector<double> cuts;
        bool beats_constant = false;
        for (int rank = 1; rank < static_cast<int>(tiers.size()); ++rank) {
            // Move the boundary past each tied score, minimizing mistakes on this side of the rank.
            int error_change = 0, best = 0;
            double cut = -std::numeric_limits<double>::infinity();
            for (auto it = anchors.begin(); it != anchors.end();) {
                const double value = it->first;
                do {
                    error_change += it->second >= rank ? 1 : -1;
                    ++it;
                } while (it != anchors.end() && it->first == value);
                if (error_change <= best) {
                    best = error_change;
                    cut = it == anchors.end() ? std::numeric_limits<double>::infinity()
                        : std::max(std::nextafter(value, it->first), std::midpoint(value, it->first));
                }
            }
            if (best < std::min(0, error_change)) beats_constant = true;
            cuts.push_back(cut);
        }
        if (!beats_constant) return;

        const double low = anchors.front().first, high = anchors.back().first;
        for (const auto& [row, value] : missing) {
            const bool covered = row->tier >= 0
                ? std::ranges::binary_search(anchors, value, {}, &std::pair<double, int>::first)
                : low <= value && value <= high;
            if (difficulties[row->key.difficulty] && covered) {
                const auto rank = std::upper_bound(cuts.begin(), cuts.end(), value) - cuts.begin();
                set_tier(*row, static_cast<int>(rank), tiers);
            }
        }
    }
};

void fill_tier_gaps(std::vector<CatalogRow>& rows, const ratings::Snapshot& prepared,
                    const ratings::Transform& source) {
    std::array<TierLevel, 12> levels;
    const auto& tiers = prepared.tiers[source.style];
    const bool adapt = prepared.config.adaptation[source.style] == ratings::Adaptation::affine;
    for (const auto& [key, value, fallback_rank] : source.tier_inputs) {
        auto row = std::ranges::lower_bound(rows, key, {}, &CatalogRow::key);
        if (row == rows.end() || row->key != key) continue;
        const bool missing = !row->assigned;
        if (missing && fallback_rank >= 0) set_tier(*row, fallback_rank, tiers);
        if (!adapt) continue;
        auto& level = levels[row->native_level - 1];
        if (missing) {
            level.missing.emplace_back(&*row, value);
        } else if (const auto* direct = prepared.find(key)) {
            level.anchors.emplace_back(value, direct->tier);
            level.songs.insert(key.song);
            level.difficulties[key.difficulty] = true;
        }
    }
    for (auto& level : levels) level.fill(tiers);
}

} // namespace

const CatalogRow* Catalog::find(ratings::Key key) const noexcept {
    const auto it = std::lower_bound(rows_.begin(), rows_.end(), key,
        [](const CatalogRow& row, ratings::Key sought) { return row.key < sought; });
    return it != rows_.end() && it->key == key ? &*it : nullptr;
}

Catalog bind_catalog(std::span<const RegisteredChart> charts,
                     const ratings::Snapshot& prepared) {
    // Validate even assignments without registered charts. Never repair/sort/
    // prune the preparation owner's snapshot or change its provenance.
    for (std::size_t i = 0; i < prepared.assignments.size(); ++i) {
        const auto& assignment = prepared.assignments[i];
        const auto key = assignment.key;
        if (!valid_native_key(key) || (key.style == 1 && key.difficulty == 0))
            throw std::invalid_argument("catalog: invalid prepared chart key");
        if (i != 0 && !(prepared.assignments[i - 1].key < key))
            throw std::invalid_argument("catalog: prepared keys must be strictly ordered and unique");
        if (!std::isfinite(assignment.supplied) || !std::isfinite(assignment.adapted) ||
            (assignment.tier < 0 && (assignment.tenths < 10 || assignment.tenths > 129)))
            throw std::invalid_argument("catalog: invalid prepared rating value");
        if (assignment.source < 0 ||
            static_cast<std::size_t>(assignment.source) >= prepared.sources.size())
            throw std::invalid_argument("catalog: invalid prepared source index");
    }

    Catalog result;
    result.rows_.reserve(charts.size());
    for (const auto& chart : charts) {
        if (!valid_native_key(chart.key))
            throw std::invalid_argument("catalog: invalid registered chart key");
        if (chart.native_level < 1 || chart.native_level > 12)
            throw std::invalid_argument("catalog: native level must be in 1..12");
        result.rows_.push_back({chart.key, chart.native_level, chart.native_level * 10, false});
    }
    std::sort(result.rows_.begin(), result.rows_.end(),
        [](const CatalogRow& left, const CatalogRow& right) { return left.key < right.key; });
    for (std::size_t i = 1; i < result.rows_.size(); ++i) {
        if (result.rows_[i - 1].key == result.rows_[i].key)
            throw std::invalid_argument("catalog: duplicate registered chart key");
    }

    auto row = result.rows_.begin();
    for (const auto& assignment : prepared.assignments) {
        while (row != result.rows_.end() && row->key < assignment.key) ++row;
        if (row != result.rows_.end() && row->key == assignment.key) {
            if (assignment.tier >= 0) {
                set_tier(*row, assignment.tier, prepared.tiers[assignment.key.style]);
            } else {
                row->effective_tenths = assignment.tenths;
                row->assigned = true;
            }
        }
    }
    for (auto it = prepared.transforms.rbegin(); it != prepared.transforms.rend(); ++it)
        if (!it->tier_inputs.empty()) fill_tier_gaps(result.rows_, prepared, *it);
    return result;
}

} // namespace point_zero::native
