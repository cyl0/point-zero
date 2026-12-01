#include "category_metadata.hpp"
#include "category_accessors.hpp"
#include "category_bank.hpp"
#include "inline_patch.hpp"

#include <atomic>
#include <stdexcept>

namespace point_zero::native {
namespace {
void require(bool okay, const char* why) { if (!okay) throw std::runtime_error(why); }
} // namespace

struct CategoryMetadata::State {
    using Original = const CategoryDefinition* (__fastcall*)(std::uintptr_t, int);
    enum class Phase { disabled, failed, armed };
    static std::atomic<bool> reserved;
    static std::atomic<State*> live;
    detail::InlinePatch patch;
    const Original original;
    Phase phase{Phase::disabled}; // Preparation/intact/destruction are externally serialized.
    bool retained{};
    State(MemoryView m, const CategoryMetadataSite& site)
        : patch(m, site.address, site.body, reinterpret_cast<std::uintptr_t>(&dispatch)),
          original(reinterpret_cast<Original>(patch.original())) {}
    static const CategoryDefinition* __fastcall dispatch(std::uintptr_t manager, int id) {
        auto& self = *live.load(std::memory_order_acquire);
        if (const auto* constructing = CategoryStorage::active_definition(manager, id)) return constructing;
        if (const auto* constructing = CategoryBank::active_definition(manager, id)) return constructing;
        if (const auto* definition = CategoryAccessors::definition(manager, id)) return definition;
        return self.original(manager, id);
    }
    bool intact() const noexcept { return phase == Phase::armed && patch.intact(); }
};
std::atomic<bool> CategoryMetadata::State::reserved{};
std::atomic<CategoryMetadata::State*> CategoryMetadata::State::live{};

CategoryMetadata::CategoryMetadata(MemoryView memory, const CategoryMetadataSite& site) {
    bool available{};
    require(State::reserved.compare_exchange_strong(available, true), "category metadata process slot already reserved");
    try {
        require(memory.read && memory.query && site.address >= 0x10000 && !site.body.empty() &&
                site.body.size() <= UINTPTR_MAX - site.address, "category metadata site missing or invalid");
        state_ = new State(memory, site);
    } catch (...) { State::reserved.store(false, std::memory_order_release); throw; }
}
CategoryMetadata::~CategoryMetadata() noexcept {
    if (!state_->retained) { delete state_; State::reserved.store(false, std::memory_order_release); }
}
void CategoryMetadata::arm() {
    auto& self = *state_;
    require(self.phase == State::Phase::disabled, "category metadata arm already attempted");
    self.phase = State::Phase::failed;
    require(self.patch.before_intact(), "category metadata changed before arm");
    self.retained = true;
    State::live.store(&self, std::memory_order_release);
    self.patch.enable();
    require(self.patch.intact(), "category metadata changed during arm");
    self.phase = State::Phase::armed;
}
bool CategoryMetadata::intact() const noexcept { return state_->intact(); }
} // namespace point_zero::native
