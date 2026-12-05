/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024  - Present, Shlomi Nissan
===========================================================================
*/

#include "overlay.hpp"
#include <atlas_frag.h>
#include <feedback_vert.h>

namespace {

constexpr auto kPreviewSize = 128.0f;
constexpr auto kBorderSize = 4.0f;
constexpr auto kMargin = 10.0f;

auto create_quad(float size, std::shared_ptr<vglx::Material> material, int render_order) {
    material->depth_test = false;

    auto quad = vglx::Mesh::Create(
        vglx::PlaneGeometry::Create({
            .width = size,
            .height = size,
            .orientation = vglx::PlaneGeometry::Orientation::FaceZ
        }),
        material
    );

    quad->render_order = render_order;

    const auto center = kMargin + kPreviewSize * 0.5f;
    quad->transform.SetPosition({center, center, -1.0f});

    // The pixel-space camera is y-down which mirrors the quad vertically.
    // Negative y-scale restores the texture orientation and screen winding.
    quad->transform.SetScale({1.0f, -1.0f, 1.0f});

    return quad;
}

}

Overlay::Overlay(std::shared_ptr<vglx::DynamicTexture2D> tex_atlas) {
    preview_ = vglx::ShaderMaterial::Create({
        _SHADER_feedback_vert, _SHADER_atlas_frag, {{"u_RoughnessOnly", false}}, {{"u_Atlas", tex_atlas}}
    });
    Add(create_quad(kPreviewSize + kBorderSize * 2.0f, vglx::UnlitMaterial::Create({.color = 0x000000u}), 0));
    Add(create_quad(kPreviewSize, preview_, 1));
}

auto Overlay::Select(std::shared_ptr<vglx::DynamicTexture2D> atlas, bool roughness) -> void {
    preview_->SetTexture("u_Atlas", std::move(atlas));
    preview_->SetUniform("u_RoughnessOnly", roughness);
}
