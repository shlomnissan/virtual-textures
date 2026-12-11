/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024  - Present, Shlomi Nissan
===========================================================================
*/

#include "overlay.hpp"

namespace {

constexpr auto kPreviewSize = 128.0f;
constexpr auto kBorderSize = 4.0f;
constexpr auto kMargin = 10.0f;

}

Overlay::Overlay(std::shared_ptr<vglx::DynamicTexture2D> tex_atlas) {
    transform.SetPosition({kMargin, kMargin});

    auto border = vglx::Sprite::Create(vglx::Texture2D::Create(vglx::Image::Create({
        .data = std::vector<uint8_t> {0, 0, 0, 255},
        .width = 1,
        .height = 1
    })));

    const auto border_size = kPreviewSize + kBorderSize * 2.0f;
    border->transform.SetPosition({-kBorderSize, -kBorderSize});
    border->transform.SetScale({border_size, border_size});
    Add(std::move(border));

    auto preview = vglx::Sprite::Create(tex_atlas);
    preview->transform.SetScale({
        kPreviewSize / static_cast<float>(tex_atlas->width),
        kPreviewSize / static_cast<float>(tex_atlas->height)
    });

    Add(std::move(preview));
}
