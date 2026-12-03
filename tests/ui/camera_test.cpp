#include <catch2/catch_all.hpp>

import std;
import ecosim.layout;
import ecosim.camera;
import ecosim.controller;

using namespace ecosim;

namespace {
    constexpr Viewport Screen{1920, 1080};

    RawInput Click(const int x, const int y) {
        RawInput input;
        input.click = PointerPosition{x, y};
        return input;
    }
}

TEST_CASE("Le centre de la carte est au centre de l'ecran", "[camera]") {
    const OrbitCamera camera{48, 27};
    const auto centre = camera.Project({24.0, 0.0, 13.5}, Screen);
    REQUIRE(centre.has_value());
    REQUIRE(centre->x == 960);
    REQUIRE(centre->y == 540);
}

TEST_CASE("Cliquer sur le dessin d'une case la retrouve, sous tous les angles", "[camera]") {
    OrbitCamera camera{48, 27};
    for (int turn = 0; turn < 12; ++turn) {
        for (const Position cell : {Position{0, 0}, Position{47, 26}, Position{20, 9}}) {
            const auto point = camera.Project({cell.x + 0.5, 0.0, cell.y + 0.5}, Screen);
            REQUIRE(point.has_value());
            REQUIRE(camera.PickCell(*point, Screen) == cell);
        }
        camera.Rotate(0.55, turn % 2 == 0 ? 0.2 : -0.2);
    }
}

TEST_CASE("Avec du relief, le dessus et le flanc d'une case haute la designent", "[camera]") {
    World world{12, 12};
    const Position hill{6, 6};
    world.At(hill).SetElevation(3);
    OrbitCamera camera{12, 12};
    const double top = 3 * LevelHeight;

    const auto above = camera.Project({6.5, top, 6.5}, Screen);
    REQUIRE(above.has_value());
    REQUIRE(camera.PickCell(*above, Screen, &world) == hill);
    // Sans la carte, le même point tombe plus loin sur le sol plat.
    REQUIRE(camera.PickCell(*above, Screen) != hill);

    // La caméra de départ voit le flanc du côté des grandes lignes.
    const auto side = camera.Project({6.5, top * 0.5, 7.0}, Screen);
    REQUIRE(side.has_value());
    REQUIRE(camera.PickCell(*side, Screen, &world) == hill);

    const auto ground = camera.Project({2.5, 0.0, 8.5}, Screen);
    REQUIRE(ground.has_value());
    REQUIRE(camera.PickCell(*ground, Screen, &world) == Position{2, 8});
}

TEST_CASE("Un clic dans le ciel ne choisit aucune case", "[camera]") {
    OrbitCamera camera{48, 27};
    camera.Rotate(0.0, -5.0);
    REQUIRE_FALSE(camera.PickCell({960, 0}, Screen).has_value());
}

TEST_CASE("L'inclinaison et le zoom restent limites, puis se reinitialisent", "[camera]") {
    OrbitCamera camera{48, 27};
    const double distance = camera.Distance();
    camera.Rotate(0.0, 10.0);
    REQUIRE(camera.Pitch() == OrbitCamera::MaxPitch);
    camera.Rotate(0.0, -10.0);
    REQUIRE(camera.Pitch() == OrbitCamera::MinPitch);

    camera.Zoom(100);
    const double closest = camera.Distance();
    REQUIRE(closest > 0.0);
    REQUIRE(closest < distance);
    camera.Zoom(-100);
    REQUIRE(camera.Distance() > distance);
    REQUIRE(camera.Position3d().y > 0.0);

    camera.Reset();
    REQUIRE(camera.Distance() == distance);
}

TEST_CASE("Le bouton bascule en 3D ; le clic droit et la molette pilotent la camera", "[camera]") {
    UiController controller{1920, 1080, 40};
    SimulationSettings settings;
    RawInput drag;
    drag.rotating = true;
    drag.pointer = PointerPosition{500, 500};
    drag.wheel = 1;
    const double distance = controller.Camera().Distance();

    // En 2D, la camera ne bouge pas.
    controller.Handle(drag, false, false, settings);
    REQUIRE(controller.Camera().Distance() == distance);

    const UiRect view = ViewButton(1920);
    controller.Handle(Click(view.x + 1, view.y + 1), false, false, settings);
    REQUIRE(controller.IsShowing3D());

    controller.Handle(drag, false, false, settings);
    REQUIRE(controller.Camera().Distance() < distance);
    REQUIRE(controller.Camera().Yaw() == 0.0);
    drag.wheel = 0;
    drag.pointer = PointerPosition{400, 500};
    controller.Handle(drag, false, false, settings);
    REQUIRE(controller.Camera().Yaw() > 0.0);

    const UiRect recenter = RecenterButton(1920);
    controller.Handle(Click(recenter.x + 1, recenter.y + 1), false, false, settings);
    REQUIRE(controller.Camera().Yaw() == 0.0);
    REQUIRE(controller.Camera().Distance() == distance);

    controller.Handle(Click(view.x + 1, view.y + 1), false, false, settings);
    REQUIRE_FALSE(controller.IsShowing3D());
}

TEST_CASE("En 3D, un clic choisit la case visee", "[camera]") {
    UiController controller{1920, 1080, 40};
    SimulationSettings settings;
    const UiRect view = ViewButton(1920);
    controller.Handle(Click(view.x + 1, view.y + 1), false, false, settings);

    const auto point = controller.Camera().Project({10.5, 0.0, 8.5}, Screen);
    REQUIRE(point.has_value());
    controller.Handle(Click(point->x, point->y), false, false, settings);
    REQUIRE(controller.SelectedCell() == Position{10, 8});
    REQUIRE_FALSE(controller.IsCellPanelOnLeft());
}

TEST_CASE("Une camera figee projette comme la camera", "[camera]") {
    OrbitCamera camera{20, 14};
    camera.Rotate(0.7, -0.2);
    camera.Zoom(2);
    constexpr Viewport Frozen{1280, 720};
    const CameraFrame frame = camera.Frame(Frozen);
    for (const Vec3 point : {Vec3{0.0, 0.0, 0.0}, Vec3{10.0, 0.5, 7.0}, Vec3{19.5, 1.2, 13.5}, Vec3{-3.0, 0.0, 30.0}}) {
        const auto direct = camera.Project(point, Frozen);
        const auto frozen = frame.Project(point);
        REQUIRE(direct.has_value() == frozen.has_value());
        if (direct) {
            REQUIRE(direct->x == frozen->x);
            REQUIRE(direct->y == frozen->y);
        }
    }
    // Un point derriere la camera n'est pas projete.
    const Vec3 eye = camera.Position3d();
    REQUIRE_FALSE(frame.Project({eye.x * 2.0 - 10.0, eye.y * 2.0, eye.z * 2.0 - 7.0}).has_value());
}

TEST_CASE("Zoomee et penchee a fond, la camera reste au-dessus des plus hauts sommets", "[camera]") {
    for (const int size : {10, 42, 200}) {
        OrbitCamera camera{size, size};
        camera.Zoom(100);
        camera.Rotate(0.0, -10.0);
        REQUIRE(camera.Position3d().y > HeightOfLevel(Cell::MaxElevation));
    }
}

TEST_CASE("Les marches des sommets sont deux fois plus hautes, et se cliquent", "[camera]") {
    for (int level = 0; level <= 4; ++level) REQUIRE(HeightOfLevel(level) == Catch::Approx(level * LevelHeight));
    REQUIRE(HeightOfLevel(5) - HeightOfLevel(4) == Catch::Approx(2 * LevelHeight));

    World world{12, 12};
    const Position peak{6, 6};
    world.At(peak).SetElevation(Cell::MaxElevation);
    const OrbitCamera camera{12, 12};
    const double top = HeightOfLevel(Cell::MaxElevation);
    // Le dessus, puis plusieurs points de son flanc, du haut en bas.
    for (const Vec3 point : {Vec3{6.5, top, 6.5}, Vec3{6.5, top * 0.8, 7.0}, Vec3{6.5, top * 0.45, 7.0},
                             Vec3{6.5, top * 0.15, 7.0}}) {
        const auto screen = camera.Project(point, Screen);
        REQUIRE(screen.has_value());
        REQUIRE(camera.PickCell(*screen, Screen, &world) == peak);
    }
}
