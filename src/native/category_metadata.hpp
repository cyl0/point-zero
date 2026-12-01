#pragma once

#include "memory.hpp"

#include <vector>

namespace point_zero::native {
struct CategoryMetadataSite {
    std::uintptr_t address{};
    std::vector<std::byte> body;
};

class CategoryMetadata final {
public:
    CategoryMetadata(MemoryView, const CategoryMetadataSite&);
    ~CategoryMetadata() noexcept;
    CategoryMetadata(const CategoryMetadata&) = delete;
    CategoryMetadata& operator=(const CategoryMetadata&) = delete;
    void arm(); // One attempt. Caller owns admission, serialization and publication.
    bool intact() const noexcept;
private:
    struct State;
    State* state_{};
};
} // namespace point_zero::native
