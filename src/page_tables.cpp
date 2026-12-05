/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "page_tables.hpp"

#include <span>

PageTables::PageTables(int grid_size) : grid_size_(grid_size) {
    for (int width = grid_size; width > 0; width >>= 1) {
        tables_.emplace_back(width * width, 0u);
    }

    tex_tables_ = vglx::DynamicTexture2D::Create({
        .width = grid_size,
        .height = grid_size,
        .mips = static_cast<unsigned>(tables_.size()),
        .format = vglx::Texture::Format::R32UI,
        .color_space = vglx::Texture::ColorSpace::Linear
    });
}

auto PageTables::Write(const PageRequest& request, uint32_t entry) -> void {
    if (request.lod >= tables_.size()) return;

    const auto idx = request.y * (grid_size_ >> request.lod) + request.x;
    tables_[request.lod][idx] = entry;
}

auto PageTables::SyncTables() -> void {
    for (size_t i = 0; i < tables_.size(); ++i) {
        auto bytes = std::span<const std::uint8_t>(
            reinterpret_cast<const std::uint8_t*>(tables_[i].data()),
            tables_[i].size() * sizeof(std::uint32_t)
        );

        tex_tables_->UpdateSubregion(
            static_cast<int>(i),
            0,
            0,
            grid_size_ >> i,
            grid_size_ >> i,
            bytes
        );
    }
}

auto PageTables::IsResident(const PageRequest& request) const -> bool {
    const auto idx = request.y * (grid_size_ >> request.lod) + request.x;
    return static_cast<bool>(tables_[request.lod][idx] & 1);
}
