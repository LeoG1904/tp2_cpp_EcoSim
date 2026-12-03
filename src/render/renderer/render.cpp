/**
 * @file
 * @brief Choix des fonctions de dessin à chaque image.
 */
module;

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

module ecosim.render;

import std;

namespace ecosim {
    Win32Renderer::Win32Renderer(const Win32Window& target, const UiController& controller,
                                 const int cellSize)
        : controller{controller}, window{target.Handle()}, width{target.Width()},
          height{target.Height()}, cellSize{cellSize} {}

    void Win32Renderer::DrawHome(const SimulationSettings& settings, const std::string_view notice) {
        Canvas canvas{window, width, height};
        if (controller.IsShowingHistory() && controller.History()) {
            DrawHistoryScreen(canvas, *controller.History(), controller.OpenedRecord(), controller.HistoryScroll(),
                              controller.Pointer());
        } else {
            DrawHomeScreen(canvas, settings, controller.Editor(), cellSize, notice,
                           controller.BenchmarkGenerations(),
                           controller.History() ? controller.History()->Records().size() : 0);
        }
        Finish(canvas);
    }

    void Win32Renderer::DrawSimulation(const SimulationSnapshot& simulation, const PlaybackState& playback) {
        Canvas canvas{window, width, height};
        // L'écran affiché est un choix de navigation, fait par le contrôleur.
        if (controller.IsShowingStats() && playback.benchmark) {
            DrawBenchmarkScreen(canvas, *playback.benchmark, simulation, controller.Pointer());
        } else if (controller.IsShowingStats()) {
            DrawStatsScreen(canvas, simulation, playback, controller.Charts(), controller.Pointer());
        } else {
            if (!gpu) gpu = std::make_unique<GpuScene>();
            if (!workers) workers = std::make_unique<WorkerPool>(WorkerPool::RecommendedWorkers());
            if (controller.IsShowing3D()) {
                DrawOrbitMap(canvas, simulation, playback.progress, controller.SelectedCell(),
                             controller.Camera(), gpu.get(), workers.get(), &sceneBuilder, playback.time);
            } else {
                DrawFlatMap(canvas, simulation, playback.progress, controller.SelectedCell(),
                            controller.Flat(), ground, gpu.get(), workers.get());
            }
            // Avant les compteurs et les boutons : les animations ne les voilent pas.
            const std::vector<EffectSprite> sprites = BuildEffects(
                simulation.world, playback.effects, playback.time, controller.Flat(),
                controller.IsShowing3D() ? &controller.Camera() : nullptr, {canvas.Width(), canvas.Height()});
            effectPainter.Draw(canvas.Context(), sprites, canvas.Width(), canvas.Height());
            DrawHud(canvas, simulation, playback, controller.IsShowing3D(), controller.PlacingKind(),
                    controller.CastingPower(), controller.IsPowerMenuOpen());
            DrawCellPanel(canvas, simulation, controller.SelectedCell(), controller.IsCellPanelOnLeft());
        }
        if (controller.IsExitDialogOpen()) DrawExitDialog(canvas);
        Finish(canvas);
    }

    void Win32Renderer::Finish(const Canvas& canvas) {
        canvas.Present();
        Sleep(16);
    }
}
