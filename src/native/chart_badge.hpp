#pragma once

#include "catalog.hpp"

namespace point_zero::native {
// Tier artwork uses the native whole and the suffix-8 optical cell. The decimal
// value of a tier row is a sort key and never selects its whole or suffix ink.
inline int badge_reference(const CatalogRow& row) noexcept {
    return row.tier >= 0 ? row.native_level * 10 + 8 : row.effective_tenths;
}
} // namespace point_zero::native
