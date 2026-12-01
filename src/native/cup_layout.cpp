#include "cup_layout.hpp"
#include "cup_metrics.hpp"

namespace point_zero::native::cup_art {
bool placement(int family, int tenths, Placement& out, int tier) noexcept {
    if (family < 0 || family >= 10 || tenths < 0 || tenths > 129) return false;

    const auto& value = detail::families[family].values[tenths];
    Placement result;
    for (unsigned part = 0; part < result.size(); ++part)
        result[part] = {{value.scale[part], value.scale[part]}, {value.x[part], value.y[part]}};
    if (tier >= 0) {
        // Center a plus grade over the space occupied by the point and digit together.
        if (tier == 5 || tier == 7 || tier == 9)
            result[1].position[0] -= family >= 5 ? 13.f : 4.f;
        result[2].scale = {0, 0};
    }
    out = result;
    return true;
}
} // namespace point_zero::native::cup_art
