#pragma once

#include "release.hpp"
#include <optional>

namespace point_zero::loader {
struct PackageInfo {
    std::uint64_t bytes{};
    std::string sha256;
};
struct GitHubRelease {
    std::string tag, published_at;
    std::uint64_t release_id;
    PackageInfo package;
    std::string package_error;
    std::string version;
};
struct ReleasePage {
    std::size_t count;
    std::optional<GitHubRelease> newest;
};
// Select the highest SemVer in the detected game family. Preview opts into
// prereleases as well as stable releases; GitHub's flag must match the tag.
// Fixed aliases have no version and are not update candidates.
ReleasePage parse_github_releases(std::string_view json, Channel requested, std::uint32_t major = 33);
bool newer_github_release(const GitHubRelease&, const GitHubRelease&) noexcept;
// Page winners retain compact asset data or its validation error. Only the
// final winner's error matters; withdrawn older assets cannot veto it.
// Never trust an API-supplied download URL.
const PackageInfo& selected_package(const GitHubRelease&);
} // namespace point_zero::loader
