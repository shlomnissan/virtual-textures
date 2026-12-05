/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "scene.hpp"

#include <bit>
#include <algorithm>
#include <cmath>

#include <feedback_frag.h>
#include <feedback_vert.h>
#include <material_frag.h>
#include <material_vert.h>
#include <snow_frag.h>
#include <snow_vert.h>
#include <sphere_frag.h>
#include <sphere_vert.h>

Scene::Scene(PageManager& pages, int grid_size, std::unique_ptr<vglx::Node> terrain_root) {
    const auto grid = vglx::Vector2 {float(grid_size), float(grid_size)};
    const auto max_mip = static_cast<int>(std::bit_width(static_cast<unsigned>(grid_size))) - 1;
    const auto& atlas = pages.Atlases();
    auto material = vglx::ShaderMaterial::Create({
        _SHADER_material_vert, _SHADER_material_frag,
        {
            {"u_MaxMip", max_mip}, {"u_PageSize", kPageSize}, {"u_Border", kPagePadding * 0.5f},
            {"u_TerrainMaterial.Color", vglx::Color{0xFFFFFFu}}, {"u_TerrainMaterial.Metallic", 1.0f},
            {"u_TerrainMaterial.Roughness", 1.0f}, {"u_TerrainNormalIntensity", 0.65f},
            {"u_TerrainAOIntensity", 1.0f}, {"u_TerrainEmissiveColor", vglx::Color{0x000000u}},
            {"u_TerrainEmissiveIntensity", 0.0f}
        },
        {
            {"u_ColorAtlas", atlas[0]}, {"u_NormalAtlas", atlas[1]}, {"u_OrmAtlas", atlas[2]},
            {"u_PageTable", pages.GetPageTablesTexture()}
        }
    });
    feedback_material_ = vglx::ShaderMaterial::Create({
        _SHADER_feedback_vert, _SHADER_feedback_frag,
        {
            {"u_VirtualSize", grid * kPageSize}, {"u_PageGrid", grid},
            {"u_MinMaxMipLevel", vglx::Vector2{0.0f, float(max_mip)}},
            {"u_BufferScreenRatio", vglx::Vector2{0.25f, 0.25f}}
        }
    });

    auto* terrain = static_cast<vglx::Mesh*>(terrain_root->GetChildren().front().get());
    constexpr float scale = 30.0f;
    terrain->SetMaterial(material);
    terrain->transform.SetScale(scale);
    terrain->cast_shadow = terrain->receive_shadow = true;
    const auto geometry = terrain->GetGeometry();
    terrain_bounds_ = geometry->BoundingBox();
    terrain_bounds_.min *= scale;
    terrain_bounds_.max *= scale;
    const auto extent = terrain_bounds_.max - terrain_bounds_.min;
    heights_.resize((kTerrainCells + 1) * (kTerrainCells + 1), terrain_bounds_.max.y);
    const auto& vertices = geometry->GetAttribute(vglx::BufferAttribute::kPosition)->GetData();
    for (size_t i = 0; i < vertices.size(); i += 3) {
        const int col = std::lround((vertices[i] * scale - terrain_bounds_.min.x) / extent.x * kTerrainCells);
        const int row = std::lround((vertices[i + 2] * scale - terrain_bounds_.min.z) / extent.z * kTerrainCells);
        heights_[row * (kTerrainCells + 1) + col] = vertices[i + 1] * scale;
    }
    auto* feedback = feedback_scene.Add(vglx::Mesh::Create(geometry, feedback_material_));
    feedback->transform.SetScale(scale);
    Add(std::move(terrain_root));

    const auto sun_direction = vglx::Normalize(vglx::Vector3{-0.68f, 0.155f, -0.71f});
    auto* sun = Add(vglx::DirectionalLight::Create({
        .color = vglx::Color{1.0f, 0.81f, 0.61f}, .intensity = 3.1f, .cast_shadow = true
    }));
    sun->transform.SetPosition(sun_direction * 540.0f);
    sun->shadow.extent = 385.0f;
    sun->shadow.far = 1020.0f;
    sun->shadow.map_size = 2048;
    sun->shadow.bias = 0.00045f;
    sun->shadow.radius = 1.4f;
    sun->shadow.auto_update = false;
    sun->shadow.needs_update = true;
    Add(vglx::AmbientLight::Create({.color = vglx::Color{0.44f, 0.57f, 0.80f}, .intensity = 0.65f}));
    auto* sky_fill = Add(vglx::DirectionalLight::Create({
        .color = vglx::Color{0.61f, 0.77f, 1.0f}, .intensity = 1.45f
    }));
    sky_fill->transform.SetPosition({0.75f, 0.85f, 0.45f});
    fog = vglx::Fog::CreateExponential({.color = vglx::Color{0.42f, 0.52f, 0.65f}, .density = 0.0014f});

    sky_ = vglx::ShaderMaterial::Create({
        _SHADER_sphere_vert, _SHADER_sphere_frag, {{"u_SunDirection", sun_direction}, {"u_Time", 0.0f}}
    });
    sky_->side = vglx::Material::Side::Back;
    sky_->fog = false;
    auto* sky = Add(vglx::Mesh::Create(vglx::SphereGeometry::Create({.radius = 1.0f}), sky_));
    sky->frustum_culled = false;
    sky->render_order = 1;

    snow_ = vglx::ShaderMaterial::Create({_SHADER_snow_vert, _SHADER_snow_frag, {{"u_Time", 0.0f}}});
    snow_->transparent = true;
    snow_->side = vglx::Material::Side::TwoSided;
    auto quad = vglx::PlaneGeometry::Create({.orientation = vglx::PlaneGeometry::Orientation::FaceZ});
    flakes_ = Add(vglx::InstancedMesh::Create(quad, snow_, 900));
    flakes_->frustum_culled = false;
}

auto Scene::SetFeedbackScale(vglx::Vector2 scale) -> void {
    feedback_material_->SetUniform("u_BufferScreenRatio", scale);
}

auto Scene::ConstrainCamera(vglx::Camera& camera) const -> void {
    auto eye = camera.transform.position;
    const auto& lo = terrain_bounds_.min;
    const auto& hi = terrain_bounds_.max;
    eye.x = std::clamp(eye.x, lo.x + 2.0f, hi.x - 2.0f);
    eye.z = std::clamp(eye.z, lo.z + 2.0f, hi.z - 2.0f);
    const int col = static_cast<int>((eye.x - lo.x) / (hi.x - lo.x) * kTerrainCells);
    const int row = static_cast<int>((eye.z - lo.z) / (hi.z - lo.z) * kTerrainCells);
    const int stride = kTerrainCells + 1;
    const int i = row * stride + col;
    // The higher of the four corners bounds both triangles, regardless of their diagonal.
    const float ground = std::max({heights_[i], heights_[i + 1], heights_[i + stride], heights_[i + stride + 1]});
    eye.y = std::max(eye.y, ground + 2.0f);
    if (eye != camera.transform.position) {
        camera.transform.SetPosition(eye);
        camera.LookAt(kOrbitTarget);
    }
}

auto Scene::OnUpdate(float delta) -> void {
    time_ += delta;
    sky_->SetUniform("u_Time", time_);
    snow_->SetUniform("u_Time", time_);
}

auto Scene::OnKeyboardEvent(vglx::KeyboardEvent* event) -> void {
    if (event->type != vglx::KeyboardEvent::Type::Pressed) return;
    if (event->key == vglx::Key::Tab) atlas_view = (atlas_view + 1) % 4;
    if (event->key == vglx::Key::S) flakes_->SetDrawCount(flakes_->GetDrawCount() ? 0 : flakes_->GetCount());
}
