/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024  - Present, Shlomi Nissan
===========================================================================
*/

#include <print>
#include <bit>
#include <fstream>
#include <filesystem>
#include <string_view>

#include <vglx/vglx.hpp>

#include "globals.hpp"
#include "page_manager.hpp"

#include "overlay.hpp"
#include "scene.hpp"

auto main(int argc, char** argv) -> int {
    bool checker = argc == 2 && std::string_view(argv[1]) == "--checker";
    if (argc > 1 && !checker) {
        std::println(stderr, "Usage: virtual-textures [--checker]");
        return 1;
    }
    namespace fs = std::filesystem;
    if (!fs::exists("assets/snowy_mountain.obj")) {
        const auto beside_executable = fs::absolute(argv[0]).parent_path();
        if (fs::exists(beside_executable / "assets/snowy_mountain.obj")) fs::current_path(beside_executable);
    }
    int grid_size = 16; // The original 8192 x 8192 checker diagnostic.
    if (!checker) {
        std::ifstream descriptor("assets/mountain/grid.txt");
        if (!(descriptor >> grid_size) || grid_size < 1 || grid_size > 256 ||
            !std::has_single_bit(static_cast<unsigned>(grid_size))) {
            std::println(stderr, "Missing or invalid assets/mountain/grid.txt. Run from the assets parent directory.");
            return 1;
        }
    }
    auto window = vglx::Window {{
        .title = "Snowy Mountain | VGLX Virtual Textures",
        .width = kWindowWidth,
        .height = kWindowHeight,
        .vsync = true
    }};

    if (auto result = window.Initialize(); !result.has_value()) {
        std::println(stderr, "{}", result.error());
        return 1;
    }

    auto renderer = vglx::Renderer {{
        .sample_count = kSampleCount,
        .clear_color = 0x000000,
        .auto_clear = false,
        .tone_mapping = vglx::Renderer::ToneMapping::ACESFilmic,
        .shadow_map = vglx::Renderer::ShadowMap::PCF
    }};

    if (auto result = renderer.Initialize(window); !result.has_value()) {
        std::println(stderr, "{}", result.error());
        return 1;
    }

    auto feedback_target = vglx::RenderTarget::Create({
        .width = kWindowWidth / 4,
        .height = kWindowHeight / 4,
        .format = vglx::Texture::Format::R32UI,
        .has_depth = true,
        .enable_readback = true
    });

    auto page_manager = PageManager {grid_size, checker};

    auto timer = vglx::FrameTimer {true};

    auto mesh = vglx::LoadMesh("assets/snowy_mountain.obj");
    if (!mesh) {
        std::println(stderr, "{}", mesh.error());
        return 1;
    }
    auto scene = std::make_unique<Scene>(page_manager, grid_size, std::move(*mesh));
    scene->atlas_view = checker ? 1 : 0;

    auto camera = vglx::PerspectiveCamera::Create({
        .fov = vglx::math::DegToRad(60.0f),
        .aspect = window.AspectRatio(),
        .near = 0.1f,
        .far = 1000.0f
    });

    auto overlay = std::make_unique<Overlay>(page_manager.Atlases()[0]);
    auto overlay_camera = vglx::OrthographicCamera::Create({
        .left = 0.0f, .right = static_cast<float>(kWindowWidth),
        .top = 0.0f,  .bottom = static_cast<float>(kWindowHeight),
        .near = 0.1f, .far = 100.0f
    });

    scene->Add(vglx::OrbitControls::Create(camera.get(), {
        .radius = 170.0f,
        .pitch = vglx::math::DegToRad(15.0f),
        .yaw = vglx::math::DegToRad(26.0f),
        .target = kOrbitTarget,
        .pan_speed = 0.0f,
        .zoom_speed = 1.3f,
        .min_distance = 40.0f, .max_distance = 285.0f,
        .min_pitch = vglx::math::DegToRad(6.0f), .max_pitch = vglx::math::DegToRad(58.0f)
    }));

    window.OnResize([&](const vglx::ResizeParameters& params){
        if (params.window_width <= 0 || params.window_height <= 0 ||
            params.framebuffer_width <= 0 || params.framebuffer_height <= 0) return;
        camera->Resize(params.window_width, params.window_height);
        overlay_camera->Resize(params.window_width, params.window_height);
        scene->SetFeedbackScale({float(feedback_target->width) / params.framebuffer_width,
                                 float(feedback_target->height) / params.framebuffer_height});
    });

    unsigned previous_view = 4;
    while(!window.ShouldClose()) {
        window.PollEvents();
        window.BeginUIFrame();

        if (auto result = page_manager.FlushProcessingRequests(); !result) {
            std::println(stderr, "{}", result.error());
            return 1;
        }

        scene->Advance(timer.Tick());
        scene->ConstrainCamera(*camera);
        renderer.Clear(feedback_target.get());
        renderer.Render(&scene->feedback_scene, camera.get(), feedback_target.get());

        auto data = feedback_target->ReadColorData();
        const auto pixel_count = data.size() / sizeof(std::uint32_t);
        auto pixels = std::span<const std::uint32_t>(
            reinterpret_cast<const std::uint32_t*>(data.data()),
            pixel_count
        );

        page_manager.IngestFeedback(pixels);
        renderer.Clear();
        renderer.Render(scene.get(), camera.get());
        if (scene->atlas_view != previous_view) {
            constexpr std::array titles {"Snowy Mountain | VGLX Virtual Textures",
                "Snowy Mountain | Albedo atlas", "Snowy Mountain | Normal atlas", "Snowy Mountain | Roughness atlas"};
            const auto view = scene->atlas_view;
            window.SetTitle(titles[view]);
            if (view) overlay->Select(page_manager.Atlases()[view - 1], view == 3);
            previous_view = view;
        }
        if (scene->atlas_view) renderer.Render(overlay.get(), overlay_camera.get());

        window.EndUIFrame();
        window.SwapBuffers();
    }

    return 0;
}
