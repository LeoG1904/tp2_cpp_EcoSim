#include <catch2/catch_all.hpp>

import std;
import ecosim.scene3d;
import ecosim.flat_scene;

using namespace ecosim;

namespace {
    constexpr Viewport Screen{1280, 720};

    bool SameFace(const Face& a, const Face& b) {
        if (a.pointCount != b.pointCount || a.color.red != b.color.red || a.color.green != b.color.green
            || a.color.blue != b.color.blue || a.kind != b.kind || a.species != b.species) {
            return false;
        }
        for (std::size_t i = 0; i < a.pointCount; ++i) {
            if (a.points[i].x != b.points[i].x || a.points[i].y != b.points[i].y) return false;
        }
        return true;
    }

    bool SameScene(const std::vector<Face>& a, const std::vector<Face>& b) { return std::ranges::equal(a, b, SameFace); }

    bool SameShape(const FlatShape& a, const FlatShape& b) {
        return a.kind == b.kind && a.x == b.x && a.y == b.y && a.endX == b.endX && a.endY == b.endY && a.size == b.size
               && a.color.red == b.color.red && a.color.green == b.color.green && a.color.blue == b.color.blue;
    }

    /// Une partie avancée de quelques générations, avec du relief, de l'herbe, des rochers et des centaines d'animaux ; sans relief si flat.
    SimulationSnapshot Busy(const int width, const int height, const int seed, const bool flat) {
        Simulation simulation = CreateRandomSimulation(width, height, DefaultSettings(width, height), seed);
        for (int i = 0; i < 6; ++i) simulation.Step();
        SimulationSnapshot snapshot = simulation.Snapshot();
        if (flat) {
            for (int z = 0; z < height; ++z) {
                for (int x = 0; x < width; ++x) snapshot.world.GetCell({x, z}).SetElevation(0);
            }
        }
        return snapshot;
    }

    OrbitCamera Turned(const int width, const int height, const double yaw, const double pitch) {
        OrbitCamera camera{width, height};
        camera.Rotate(yaw, pitch);
        return camera;
    }
}

TEST_CASE("Avec des workers, la scène est la même polygone pour polygone qu'avec un seul thread", "[scene3d][workers]") {
    for (const bool flat : {false, true}) {
        const SimulationSnapshot snapshot = Busy(60, 40, 3, flat);
        REQUIRE(snapshot.animals.size() > 3 * MinAnimalsPerPacket);
        for (const auto& [yaw, pitch, progress, pick] : {std::tuple{0.0, 0.0, 0.5, false}, std::tuple{1.3, 0.2, 0.0, true},
                                                         std::tuple{-2.4, -0.3, 1.0, false}}) {
            const OrbitCamera camera = Turned(60, 40, yaw, pitch);
            const std::optional<Position> selected = pick ? std::optional<Position>{{30, 20}} : std::nullopt;
            const auto alone = BuildScene(snapshot.world, snapshot.animals, progress, camera, Screen, selected);
            REQUIRE(alone.size() > 2400);
            for (const std::size_t helpers : {0u, 3u, 7u}) {
                WorkerPool pool{helpers};
                CAPTURE(flat, yaw, helpers);
                REQUIRE(SameScene(BuildScene(snapshot.world, snapshot.animals, progress, camera, Screen, selected, &pool),
                                  alone));
            }
        }
    }
}

TEST_CASE("Un constructeur réutilise ses tampons sans changer le résultat", "[scene3d][workers]") {
    // Des cartes de tailles différentes, avec et sans relief : rien ne doit rester d'une scène à la suivante.
    const SimulationSnapshot large = Busy(60, 40, 3, false);
    const SimulationSnapshot small = Busy(16, 10, 5, false);
    const SimulationSnapshot level = Busy(40, 30, 7, true);
    WorkerPool pool{4};
    SceneBuilder together;
    SceneBuilder alone;
    for (const SimulationSnapshot* snapshot : {&large, &small, &level, &large, &level, &small}) {
        const int width = snapshot->world.GetWidth();
        const int height = snapshot->world.GetHeight();
        const OrbitCamera camera = Turned(width, height, 0.7, 0.1);
        const auto expected = BuildScene(snapshot->world, snapshot->animals, 0.5, camera, Screen, std::nullopt);
        CAPTURE(width, height);
        REQUIRE(SameScene(together.Build(snapshot->world, snapshot->animals, 0.5, camera, Screen, std::nullopt, &pool),
                          expected));
        REQUIRE(SameScene(alone.Build(snapshot->world, snapshot->animals, 0.5, camera, Screen, std::nullopt), expected));
    }
    // Cédée, la liste est celle de la dernière scène, et le constructeur reste utilisable.
    const OrbitCamera camera = Turned(60, 40, 0.7, 0.1);
    const auto expected = BuildScene(large.world, large.animals, 0.5, camera, Screen, std::nullopt);
    together.Build(large.world, large.animals, 0.5, camera, Screen, std::nullopt, &pool);
    REQUIRE(SameScene(together.TakeFaces(), expected));
    REQUIRE(SameScene(together.Build(large.world, large.animals, 0.5, camera, Screen, std::nullopt, &pool), expected));
}

TEST_CASE("Avec des workers, les formes 2D sont les mêmes forme pour forme qu'avec un seul thread", "[flat_scene][workers]") {
    // Assez d'animaux pour que les workers aident, de toutes espèces, âges et sexes, dont certains hors de l'écran.
    constexpr std::size_t Crowd{10000};
    constexpr Viewport Small{640, 480};
    const FlatView view{8, 6, Small};
    Simulation simulation{World{8, 6}, std::mt19937{1}};
    simulation.AddAnimal(AnimalKind::Deer, {3, 2});
    std::vector<AnimalSnapshot> crowd(Crowd, simulation.Snapshot().animals[0]);
    for (std::size_t i = 0; i < Crowd; ++i) {
        AnimalSnapshot& animal = crowd[i];
        animal.id = i + 1;
        animal.kind = static_cast<AnimalKind>(i % 4);
        animal.sex = i % 3 == 0 ? Sex::Male : Sex::Female;
        animal.age = static_cast<int>(i % 7);
        const double x = 0.3 + static_cast<double>(i % 97) / 97.0 * 11.0;
        const double y = 0.3 + static_cast<double>(i % 89) / 89.0 * 7.0;
        for (std::size_t step = 0; step < animal.path.size(); ++step) {
            animal.path[step] = {x + 0.02 * static_cast<double>(step), y};
        }
    }
    const auto alone = BuildFlatShapes(crowd, 0.5, view, Small);
    REQUIRE(alone.size() > Crowd);
    for (const std::size_t helpers : {0u, 3u, 7u}) {
        WorkerPool pool{helpers};
        CAPTURE(helpers);
        REQUIRE(std::ranges::equal(BuildFlatShapes(crowd, 0.5, view, Small, &pool), alone, SameShape));
    }
}
