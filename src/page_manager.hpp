/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include <expected>
#include <array>
#include <future>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <vglx/vglx.hpp>

#include "globals.hpp"
#include "page_tables.hpp"
#include "page_cache.hpp"

// One slot and one residency bit cover all three material layers.
using MaterialAtlases = std::array<std::shared_ptr<vglx::DynamicTexture2D>, 3>;
using PageImages = std::array<std::shared_ptr<vglx::Image>, 3>;

struct ProcessingRequest {
    PageRequest request;
    PageSlot slot;
    std::future<std::expected<PageImages, std::string>> future;
};

class PageManager {
public:
    PageManager(int grid_size, bool checker);

    auto IngestFeedback(const std::span<const uint32_t> feedback) -> void;

    auto RequestPage(const PageRequest& request) -> void;

    auto FlushProcessingRequests() -> std::expected<void, std::string>;

    auto Atlases() const -> const MaterialAtlases& { return atlases_; }

    auto GetPageTablesTexture() -> std::shared_ptr<vglx::DynamicTexture2D>;

private:
    unsigned pinned_lod_;
    bool checker_;
    PageCache page_cache_;

    PageTables page_tables_;

    MaterialAtlases atlases_;

    std::vector<ProcessingRequest> processing_requests_ {};

    std::set<PageRequest> requests_ {};
};
