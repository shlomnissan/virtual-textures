/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#pragma once

#include <vglx/vglx.hpp>
#include "page_manager.hpp"

class Scene : public vglx::Scene {
public:
    Scene(PageManager& pages, int grid_size, std::unique_ptr<vglx::Node> terrain_root);

    vglx::Scene feedback_scene;
    unsigned atlas_view {0}; // Off, albedo, normals, roughness.
    auto SetFeedbackScale(vglx::Vector2 scale) -> void;
    auto ConstrainCamera(vglx::Camera& camera) const -> void;
    auto OnKeyboardEvent(vglx::KeyboardEvent* event) -> void override;
    auto OnUpdate(float delta) -> void override;

private:
    // The supplied OBJ is a regular 512 x 512 quad height field.
    static constexpr int kTerrainCells = 512;
    vglx::Box3 terrain_bounds_;
    std::vector<float> heights_;
    std::shared_ptr<vglx::ShaderMaterial> feedback_material_ {};
    std::shared_ptr<vglx::ShaderMaterial> sky_, snow_;
    vglx::InstancedMesh* flakes_ {};
    float time_ {};
};
