/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024  - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include <cstdint>
#include <optional>

#include <vglx/vglx.hpp>

inline constexpr auto kWindowWidth {1280};
inline constexpr auto kWindowHeight {800};
inline constexpr auto kSampleCount {4};
inline constexpr auto kOrbitTarget = vglx::Vector3 {-128.0f, 94.0f, 39.0f};
inline constexpr auto kPageSize = vglx::Vector2 {512.0f, 512.0f};
inline constexpr auto kPagePadding = vglx::Vector2 {4.0f, 4.0f};
inline constexpr auto kSlotSize = kPageSize + kPagePadding;
inline constexpr auto kAtlasSlots = vglx::Vector2 {6.0f, 6.0f};

struct PageSlot {
    int x;
    int y;
    auto operator<=>(const PageSlot&) const = default;
};

struct PageRequest {
    uint32_t lod;
    int x;
    int y;
    auto operator<=>(const PageRequest&) const = default;
};

struct ResidencyDecision {
    std::optional<PageSlot> slot;
    std::optional<PageRequest> evicted;
};

namespace std {

template<>
struct hash<PageRequest> {
    auto operator()(const PageRequest& r) const noexcept -> size_t {
        auto key =  (uint64_t(r.lod) << 42) ^
                    (uint64_t(uint32_t(r.x)) << 21) ^
                    (uint64_t(uint32_t(r.y)));
        return hash<uint64_t>{}(key);
    }
};

}
