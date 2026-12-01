#include "cup.hpp"

#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace point_zero::native {
namespace {
constexpr char letters[] = "bnhal";
constexpr const char* children[] = {"whole", "fraction", "point"};


int animated(int target, int counter, int duration) noexcept {
    const float progress = float(std::clamp(counter, 0, duration)) / float(duration);
    return progress >= 1.f ? target : int((std::min)(1.f, ::sinf(progress * 1.5707964f)) * float(target));
}
template<class Owner> void collect_owner(Owner& owner, const CupAfp& afp) {
    if (!owner.mc) return;
    if (afp.valid(5, owner.stream) < 0 || afp.valid(6, owner.mc) < 0) { owner = {}; return; }
    if (owner.restoring) {
        bool retired = true;
        for (int child : owner.children) if (child > 0 && afp.valid(6, child) >= 0) retired = false;
        for (int ink : owner.inks) if (ink > 0 && afp.valid(6, ink) >= 0) retired = false;
        if (retired) owner = {};
    }
}
} // namespace

bool CupAfp::load_image(std::uint32_t package_id, const char* name, CupImage& image) const {
    alignas(8) std::array<std::byte, 64> info{};
    return !image_info(info.data(), package_id, name) && !arguments(image.args.data(), info.data());
}

int CupAfp::update_part(int child, std::uint32_t wanted, const CupImage* badge, bool changed,
                        std::uint32_t& attached, int& ink) const {
    if (badge) {
        if (!changed) return 0;
        // The tier image replaces the fraction animation on its unit-origin
        // child. A later decimal must reattach even when its fraction is 8.
        attached = 0;
        ink = 0;
        return bind_image(child, badge->args.data(), 0);
    }
    if (attached != wanted) {
        ink = 0;
        int rc = attach(child, wanted);
        if (!rc) rc = control(child, 0xF04, 0);
        attached = wanted;
        if (rc) return rc;
    }
    if (changed) {
        const int handle = ink ? ink : path_relative(child, "ink");
        if (handle <= 0 || valid(6, handle) < 0) return -1;
        ink = handle;
    }
    return 0;
}

CupRenderer::CupRenderer(const AdapterContext& context, CupAfp afp, CupNativeCalls calls)
    : memory_(context.memory), catalog_(context.catalog),
      state_(context.state), host_(context.host), afp_(afp), calls_(calls) {
    if (!afp.image_info || !afp.arguments || !afp.bind_image || !afp.valid || !afp.path || !afp.relative || !afp.package ||
        !afp.animation_info || !afp.attach || !afp.control || !afp.path_relative || !afp.property)
        throw std::invalid_argument("incomplete admitted cup AFP calls");
    if (!calls.style || !calls.clock || !calls.rate)
        throw std::invalid_argument("incomplete admitted primary native calls");
}

bool CupRenderer::same_thread() const noexcept { return thread_ && thread_ == GetCurrentThreadId(); }
bool CupRenderer::live_package() const noexcept {
    int state{};
    std::uint32_t id{};
    return same_thread() && read_field(memory_, slot_, 0x510, state) && state == 2 &&
        read_field(memory_, slot_, 0x514, id) && id == package_ && afp_.package(family.data()) == id;
}
bool CupRenderer::preload_impl(std::uintptr_t slot) {
    if (attempted_ || state_.view().phase != FeaturePhase::preparing) return false;
    attempted_ = true;
    thread_ = GetCurrentThreadId(); slot_ = slot;
    std::array<char, 256> name{};
    if (!read_field(memory_, slot, 8, name) ||
        std::string_view(name.data(), family.size()) != family || name[family.size()] != '\0' ||
        !read_field(memory_, slot, 0x514, package_) || (package_ & 0x78000000U) != 0x30000000U ||
        !live_package()) return false;
    for (unsigned f = 0; f < bank_.size(); ++f) {
        const char letter = letters[f % 5], variant = f < 5 ? 'p' : 's';
        auto& bank = bank_[f];
        for (unsigned part = 0; part < 25; ++part) {
            char resource[40]{};
            std::uint32_t* out{};
            if (part == 0) {
                if (f) continue;
                std::snprintf(resource, sizeof(resource), "lab_glyph_bs"); out = &component_;
            } else if (part <= 13) {
                std::snprintf(resource, sizeof(resource), "pz34_%c%c_w%02u", variant, letter, part - 1);
                out = &bank.whole[part - 1];
            } else if (part <= 23) {
                std::snprintf(resource, sizeof(resource), "pz34_%c%c_f%u", variant, letter, part - 14);
                out = &bank.fraction[part - 14];
            } else {
                std::snprintf(resource, sizeof(resource), "pz34_%c%c_point", variant, letter); out = &bank.point;
            }
            std::uint64_t info[8]{};
            if (afp_.animation_info(info, package_, resource) ||
                (std::uint32_t(info[3]) & 0x70000000U) != 0x30000000U) return false;
            *out = std::uint32_t(info[3]);
        }
        for (unsigned tier = 0; tier < bank.tiers.size(); ++tier) {
            char resource[64]{};
            std::snprintf(resource, sizeof(resource), "pz34_primary_t_%s_%c_suffix_%u",
                          f < 5 ? "plain" : "selected", letter, tier);
            if (!afp_.load_image(package_, resource, bank.tiers[tier])) return false;
        }
    }
    prepared_ = live_package();
    return prepared_;
}
bool CupRenderer::preload(std::uintptr_t slot) noexcept {
    __try { return preload_impl(slot); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void CupRenderer::fault() noexcept {
    if (warned_.test_and_set(std::memory_order_relaxed) || !host_.log) return;
    constexpr std::string_view message = "cup drawing skipped a native operation; later callbacks remain enabled";
    try { host_.log(host_.context, PZ_LOG_WARNING,
        {reinterpret_cast<const std::uint8_t*>(message.data()), message.size()}); } catch (...) {}
}
CupRenderer::Owner* CupRenderer::find(int mc) noexcept {
    for (auto& owner : owners_) if (owner.mc == mc) return &owner;
    return nullptr;
}
void CupRenderer::collect() {
    for (auto& owner : owners_) collect_owner(owner, afp_);
}
void CupRenderer::begin_set() noexcept {
    if (same_thread()) binding_ = {};
}
void CupRenderer::bind(std::uintptr_t owner, std::uintptr_t music) noexcept {
    if (!same_thread()) return;
    __try { read_cup_binding(memory_, owner, music, calls_.style(), binding_); }
    __except (EXCEPTION_EXECUTE_HANDLER) { binding_ = {}; fault(); }
}
void CupRenderer::begin_impl(std::uintptr_t owner) {
    if (!same_thread()) { fault(); return; }
    if (++depth_ != 1) return;
    current_ = {}; current_.owner = owner;
    const auto view = state_.view();
    if (view.phase != FeaturePhase::ready) return;
    if (!view.enabled()) return;
    if (!prepared_ || !live_package()) { fault(); return; }
    if (binding_.owner != owner || !read_field(memory_, owner, 0x34, current_.counter)) return;
    const auto clock = calls_.clock();
    if (clock < 0x10000) return;
    const int rate = calls_.rate(clock);
    if (rate < 1 || rate > 1000) return;
    current_.duration = int(float(rate) * 0.26666999f + .5f);
    current_.enabled = current_.duration > 0 &&
        read_cup_values(memory_, catalog_, binding_, calls_.style(), current_.values);
}
void CupRenderer::begin(std::uintptr_t owner) noexcept {
    __try { begin_impl(owner); }
    __except (EXCEPTION_EXECUTE_HANDLER) { fault(); }
}
void CupRenderer::end() noexcept {
    if (same_thread() && depth_ && --depth_ == 0) current_ = {};
}

bool CupRenderer::restore(Owner& owner, int mc, const char* name, int mode,
                          int& result, StockBitmap stock) {
    result = stock(mc, name, mode);
    if (result == 0) owner.restoring = true;
    else fault();
    return true;
}
bool CupRenderer::apply(Owner* owner, int mc, std::uint32_t stream, int family_index, int value, int tier,
                        const char* name, int mode, int& result, StockBitmap stock) {
    if (!owner) {
        for (auto& candidate : owners_) if (!candidate.mc) { owner = &candidate; break; }
        if (!owner) {
            // Untouched leases need polling only when the fixed table is full.
            collect();
            for (auto& candidate : owners_) if (!candidate.mc) { owner = &candidate; break; }
        }
        // No attachment or stock call has begun for this unowned bitmap.
        if (!owner) return false;
    }
    const auto& bank = bank_[family_index];
    const bool fresh = !owner->mc, replaced = fresh || owner->component != component_;
    const bool changed = replaced || owner->value != value || owner->tier != tier || owner->family != family_index;
    cup_art::Placement placement;
    if (!cup_art::placement(family_index, value, placement, tier)) { fault(); return false; }
    int rc{};
    if (fresh) { *owner = {}; owner->cup = current_.owner; owner->stream = stream; owner->mc = mc; }
    if (replaced) {
        rc = afp_.attach(mc, component_);
        if (!rc) rc = afp_.control(mc, 0xF04, 0);
        owner->component = component_;
        std::fill(std::begin(owner->children), std::end(owner->children), 0);
        std::fill(std::begin(owner->parts), std::end(owner->parts), 0);
        std::fill(std::begin(owner->inks), std::end(owner->inks), 0);
    }
    const std::uint32_t wanted[]{bank.whole[value / 10], bank.fraction[value % 10], bank.point};
    for (int i = 0; i < 3 && !rc; ++i) {
        // Native can replace a child while the old full handle is still alive.
        // Keep the parent association check; validity alone cannot authorize
        // writes to that retained child. Ink lookup is cached below.
        const int child = afp_.path_relative(mc, children[i]);
        if (child <= 0 || afp_.valid(6, child) < 0 ||
            (!replaced && owner->children[i] && child != owner->children[i])) { rc = -1; break; }
        owner->children[i] = child;
        const CupImage* badge = i == 1 && tier >= 0 ? &bank.tiers[tier] : nullptr;
        rc = afp_.update_part(child, wanted[i], badge, changed, owner->parts[i], owner->inks[i]);
        const auto& position = placement[i];
        if (!rc && changed) {
            rc = afp_.property(child, 0x1003, reinterpret_cast<std::intptr_t>(position.scale.data()));
            if (!rc) rc = afp_.property(child, 0x1000, reinterpret_cast<std::intptr_t>(position.position.data()));
            if (!rc) rc = afp_.property(child, 0x101E, 0);
        }
    }
    if (rc) {
        fault();
        // Restore only through the game's original binding. No guessed detach,
        // deletion, package release or repair of a foreign local transform.
        return restore(*owner, mc, name, mode, result, stock);
    }
    if (!state_.view().enabled()) return restore(*owner, mc, name, mode, result, stock);
    owner->tier = tier; owner->value = value;
    owner->family = family_index;
    result = 0;
    return true;
}

bool CupRenderer::bitmap_impl(int mc, const char* name, int mode, int& result, StockBitmap stock) {
    if (!same_thread() || !stock || mc <= 0) return false;
    auto* owned = find(mc);
    if (owned && state_.view().phase == FeaturePhase::ready) {
        // Reclaim the touched full handle before restoration or custom reuse.
        collect_owner(*owned, afp_);
        if (!owned->mc) owned = nullptr;
    }
    const auto forward = [&] { return owned ? restore(*owned, mc, name, mode, result, stock) : false; };
    if (!state_.view().enabled() || !current_.enabled || depth_ != 1 || !name || mode != 0) return forward();
    const auto length = std::strlen(name);
    if ((length != 5 && length != 9) || name[0] != 'n' || name[1] != '_' ||
        name[3] < '0' || name[3] > '1' || name[4] < '0' || name[4] > '9') return forward();
    const auto letter = std::strchr(letters, name[2]);
    if (!letter || !*letter || (length == 9 && std::strcmp(name + 5, "_sel"))) return forward();
    const int difficulty = int(letter - letters), native_value = (name[3] - '0') * 10 + name[4] - '0';
    if (native_value < 1 || native_value > 12) return forward();

    std::uintptr_t layer{};
    std::uint32_t stream{};
    if (!read_field(memory_, current_.owner, 8ULL * difficulty, layer) || layer != binding_.layers[difficulty] ||
        !read_field(memory_, layer, 8, stream) || afp_.valid(5, stream) < 0) return forward();
    char leaf[]{'d','i','f','f','_',letters[difficulty],0};
    bool found{};
    int handle = afp_.path(stream, leaf);
    unsigned count{};
    for (; handle >= 0 && count < 8; ++count, handle = afp_.relative(handle, 6)) {
        if (afp_.valid(6, handle) < 0) break;
        found |= handle == mc;
    }
    if (!found || count >= 8) return forward();
    if (owned && (owned->stream != stream || owned->cup != current_.owner)) { fault(); return forward(); }
    if (owned && owned->restoring) return forward();
    const auto chart = current_.values.charts[difficulty];
    if (!chart || !chart->assigned ||
        std::clamp(animated(chart->native_level, current_.counter, current_.duration), 1, 12) != native_value) return forward();
    // The native numeral already contains this frame's count-up level.
    const int value = chart->tier >= 0 ? native_value * 10 + 8 :
        animated(chart->effective_tenths, current_.counter, current_.duration);
    return apply(owned, mc, stream, difficulty + (length == 9 ? 5 : 0), value, chart->tier, name, mode, result, stock);
}
bool CupRenderer::bitmap(int mc, const char* name, int mode, int& result, StockBitmap stock) noexcept {
    __try { return bitmap_impl(mc, name, mode, result, stock); }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        fault(); result = -1;
        // The fault may follow a stock call or attachment; never invoke it twice.
        return true;
    }
}
} // namespace point_zero::native
