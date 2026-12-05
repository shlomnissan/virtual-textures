/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "page_manager.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <filesystem>
#include <format>
#include <map>
#include <print>
#include <set>

namespace fs = std::filesystem;

using namespace std::chrono_literals;

namespace {

auto load_page(const PageRequest& request, bool checker) -> std::expected<PageImages, std::string> {
    const auto filename = std::format("{}_{}_{}.png", request.lod, request.x, request.y);
    constexpr std::array layers {"albedo", "normal", "orm"};
    PageImages images {};
    for (size_t i = 0; i < (checker ? 1u : layers.size()); ++i) {
        auto path = checker ? fs::path("assets/pages") / filename
                            : fs::path("assets/mountain") / layers[i] / filename;
        auto result = vglx::LoadImage(path);
        if (!result) return std::unexpected(result.error());
        if ((*result)->width != static_cast<unsigned>(kSlotSize.x) ||
            (*result)->height != static_cast<unsigned>(kSlotSize.y)) {
            return std::unexpected(std::format("Unexpected page dimensions in {}", path.string()));
        }
        images[i] = std::move(*result);
    }
    return images;
}

auto create_atlas(bool color) {
    constexpr auto atlas_size = kSlotSize * kAtlasSlots;
    auto texture = vglx::DynamicTexture2D::Create({
        .width = static_cast<int>(atlas_size.x),
        .height = static_cast<int>(atlas_size.y),
        .mips = 1,
        .format = color ? vglx::Texture::Format::SRGBA8 : vglx::Texture::Format::RGBA8,
        .color_space = color ? vglx::Texture::ColorSpace::sRGB : vglx::Texture::ColorSpace::Linear
    });
    texture->min_filter = vglx::Texture::MinFilter::Linear;
    texture->mag_filter = vglx::Texture::MagFilter::Linear;
    return texture;
}

auto constant_map(const std::array<uint8_t, 4>& value) {
    auto texture = vglx::DynamicTexture2D::Create({
        .width = 1, .height = 1, .mips = 1, .format = vglx::Texture::Format::RGBA8,
        .color_space = vglx::Texture::ColorSpace::Linear
    });
    texture->UpdateSubregion(0, 0, 0, 1, 1, value);
    return texture;
}

}

PageManager::PageManager(int grid_size, bool checker)
    : pinned_lod_(std::bit_width(static_cast<unsigned>(grid_size)) - 1),
      checker_(checker), page_cache_(pinned_lod_), page_tables_(grid_size) {
    atlases_[0] = create_atlas(true);
    atlases_[1] = checker ? constant_map({128, 128, 255, 255}) : create_atlas(false);
    atlases_[2] = checker ? constant_map({255, 200, 0, 255}) : create_atlas(false);
    RequestPage({.lod = pinned_lod_, .x = 0, .y = 0});
}

auto PageManager::IngestFeedback(const std::span<const uint32_t> feedback) -> void {
    std::map<PageRequest, unsigned> coverage;

    for (auto packed : feedback) {
        if ((packed & (1u << 31)) == 0u) continue; // empty

        packed &= ~(1u << 31); // strip valid bit
        const PageRequest request {
            packed & 0x1Fu,
            static_cast<int>((packed >> 5)  & 0xFFu),
            static_cast<int>((packed >> 13) & 0xFFu)
        };
        if (request.lod >= pinned_lod_) continue;
        const int width = 1 << (pinned_lod_ - request.lod);
        if (request.x >= width || request.y >= width) continue;
        ++coverage[request];
    }

    // Reserve one slot for the fallback. If the view exceeds the cache, keep
    // the pages covering the most pixels instead of cycling through them all.
    using Candidate = std::pair<PageRequest, unsigned>;
    std::vector<Candidate> wanted(coverage.begin(), coverage.end());
    std::stable_sort(wanted.begin(), wanted.end(), [](const auto& a, const auto& b) {
        return a.second > b.second;
    });
    const auto budget = static_cast<size_t>(kAtlasSlots.x * kAtlasSlots.y) - 1;
    if (wanted.size() > budget) wanted.resize(budget);
    for (const auto& [request, count] : wanted) {
        page_cache_.Touch(request);
    }
    for (const auto& [request, count] : wanted) {
        if (processing_requests_.size() >= 6) break;
        if (!page_tables_.IsResident(request) && !requests_.contains(request)) {
            RequestPage(request);
        }
    }

    page_tables_.SyncTables();
}

auto PageManager::RequestPage(const PageRequest& request) -> void {
    auto alloc_result = page_cache_.Acquire(request);
    if (!alloc_result.slot) {
        std::println("No evictable slot available at the moment");
        requests_.erase(request);
        return;
    }

    if (alloc_result.evicted) {
        page_tables_.Write(alloc_result.evicted.value(), 0u);
    }

    requests_.emplace(request);

    processing_requests_.emplace_back(ProcessingRequest {
        .request = request,
        .slot = alloc_result.slot.value(),
        .future = std::async(std::launch::async, load_page, request, checker_)
    });
}

auto PageManager::FlushProcessingRequests() -> std::expected<void, std::string> {
    static const auto slot_size_x = static_cast<int>(kSlotSize.x);
    static const auto slot_size_y = static_cast<int>(kSlotSize.y);

    std::expected<void, std::string> status {};
    std::erase_if(processing_requests_, [this, &status](auto& req){
        if (req.future.wait_for(0s) != std::future_status::ready) {
            return false;
        }

        auto result = req.future.get();
        if (!result.has_value()) {
            status = std::unexpected(result.error());
            page_cache_.Cancel(req.slot);
            requests_.erase(req.request);
            return true;
        }

        for (size_t i = 0; i < atlases_.size(); ++i) {
            if (!(*result)[i]) continue;
            atlases_[i]->UpdateSubregion(
                0, slot_size_x * req.slot.x, slot_size_y * req.slot.y,
                slot_size_x, slot_size_y,
                std::get<std::vector<uint8_t>>((*result)[i]->data)
            );
        }

        auto entry = uint32_t {
            0x1 | ((req.slot.x & 0xFFu) << 1) | ((req.slot.y & 0xFFu) << 9)
        };

        page_tables_.Write(req.request, entry);
        page_cache_.Commit(req.request, req.slot);
        requests_.erase(req.request);

        return true;
    });
    return status;
}

auto PageManager::GetPageTablesTexture() -> std::shared_ptr<vglx::DynamicTexture2D> {
    return page_tables_.tex_tables_;
}
