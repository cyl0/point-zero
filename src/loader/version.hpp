#pragma once

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string_view>

namespace point_zero::loader {
namespace version_detail {
inline std::string_view take(std::string_view& value, char separator) noexcept {
    const auto end = value.find(separator);
    const auto part = value.substr(0, end);
    value = end == value.npos ? std::string_view{} : value.substr(end + 1);
    return part;
}
inline bool numeric(std::string_view value) noexcept {
    return !value.empty() && std::all_of(value.begin(), value.end(), [](char c) { return c >= '0' && c <= '9'; });
}
inline bool identifiers(std::string_view value, bool prerelease) noexcept {
    if (value.empty() || value.back() == '.') return false;
    while (!value.empty()) {
        const auto part = take(value, '.');
        if (part.empty() || !std::all_of(part.begin(), part.end(), [](char c) {
                return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
                       (c >= 'A' && c <= 'Z') || c == '-';
            }) || (prerelease && numeric(part) && part.size() > 1 && part[0] == '0')) return false;
    }
    return true;
}
inline int compare(std::string_view left, std::string_view right, bool numbers) noexcept {
    if (numbers && left.size() != right.size()) return left.size() < right.size() ? -1 : 1;
    return left == right ? 0 : left < right ? -1 : 1;
}
} // namespace version_detail

inline std::string_view version_prerelease(std::string_view version) noexcept {
    version = version.substr(0, version.find('+'));
    const auto dash = version.find('-');
    return dash == version.npos ? std::string_view{} : version.substr(dash + 1);
}

// Validate SemVer and return its IIDX family (1..999), or zero. The bound also
// keeps version tags safe as a single unescaped GitHub download path component.
inline std::uint32_t version_major(std::string_view version) noexcept {
    using namespace version_detail;
    if (version.empty() || version.size() > 64) return 0;
    const auto plus = version.find('+');
    if (plus != version.npos && !identifiers(version.substr(plus + 1), false)) return 0;
    version = version.substr(0, plus);
    const auto dash = version.find('-');
    if (dash != version.npos && !identifiers(version.substr(dash + 1), true)) return 0;
    version = version.substr(0, dash);
    if (std::count(version.begin(), version.end(), '.') != 2) return 0;
    const auto major = take(version, '.');
    const auto minor = take(version, '.');
    for (const auto part : {major, minor, version})
        if (!numeric(part) || (part.size() > 1 && part[0] == '0')) return 0;
    if (major.size() > 3 || major == "0") return 0;
    std::uint32_t result{};
    for (const char c : major) result = result * 10 + static_cast<std::uint32_t>(c - '0');
    return result;
}

// Inputs have passed version_major(). Numeric components compare without
// integer overflow; build metadata never changes SemVer precedence.
inline int compare_versions(std::string_view left, std::string_view right) noexcept {
    using namespace version_detail;
    auto lp = version_prerelease(left), rp = version_prerelease(right);
    left = left.substr(0, left.find_first_of("-+"));
    right = right.substr(0, right.find_first_of("-+"));
    for (unsigned i = 0; i != 3; ++i)
        if (const auto order = compare(take(left, '.'), take(right, '.'), true)) return order;
    if (lp.empty() || rp.empty()) return lp.empty() == rp.empty() ? 0 : lp.empty() ? 1 : -1;
    while (!lp.empty() && !rp.empty()) {
        const auto l = take(lp, '.'), r = take(rp, '.');
        const bool ln = numeric(l), rn = numeric(r);
        if (ln != rn) return ln ? -1 : 1;
        if (const auto order = compare(l, r, ln)) return order;
    }
    return lp.empty() == rp.empty() ? 0 : lp.empty() ? -1 : 1;
}
} // namespace point_zero::loader
