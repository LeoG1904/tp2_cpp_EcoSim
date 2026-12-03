#include <catch2/catch_all.hpp>

import std;
import ecosim.backdrop;
import ecosim.cell_info;
import ecosim.controller;
import ecosim.layout;
import ecosim.settings_form;

using namespace ecosim;

namespace {
    constexpr Viewport Screen{1280, 720};

    std::size_t CountOf(const std::vector<Face>& faces, const FaceKind kind) {
        return static_cast<std::size_t>(std::ranges::count(faces, kind, &Face::kind));
    }

    // Une petite île : un anneau de mer autour de quatre cases sur trois.
    World SmallIsland() {
        World world{6, 5};
        for (int y = 0; y < 5; ++y) {
            for (int x = 0; x < 6; ++x) {
                if (x > 0 && x < 5 && y > 0 && y < 4) continue;
                world.At({x, y}) = Cell{Terrain::Eau};
                world.At({x, y}).MarkSea();
            }
        }
        return world;
    }
}

TEST_CASE("Une partie commence sur une ile, prereglages compris, et l'accueil la coupe", "[island][controller]") {
    REQUIRE(DefaultSettings(42, 26).islandEnabled);
    for (const Preset preset : Presets) REQUIRE(PresetSettings(preset, 42, 26).islandEnabled);
    REQUIRE(CreateRandomSimulation(42, 26, DefaultSettings(42, 26), 1).Snapshot().world.IsIsland());
    REQUIRE(IslandButtonLabel(true) == "Île : activée");
    REQUIRE(IslandButtonLabel(false) == "Île : coupée");

    UiController controller{1920, 1080, 40};
    SimulationSettings settings = DefaultSettings(48, 27);
    RawInput click;
    click.click = PointerPosition{IslandButton(1920, 1080).x + 1, IslandButton(1920, 1080).y + 1};
    controller.Handle(click, true, false, settings);
    REQUIRE_FALSE(settings.islandEnabled);
    REQUIRE_FALSE(CreateRandomSimulation(48, 27, settings, 1).Snapshot().world.IsIsland());
    controller.Handle(click, true, false, settings);
    REQUIRE(settings.islandEnabled);
}

TEST_CASE("Le bouton de l'ile ne recouvre pas les prereglages", "[island][layout]") {
    for (const auto& [width, height] : {std::pair{1280, 720}, std::pair{1366, 768}, std::pair{1920, 1080}}) {
        const UiRect island = IslandButton(width, height);
        CAPTURE(width, height);
        REQUIRE(island.x >= 0);
        REQUIRE(island.x + island.width < PresetButton(width, height, 0).x);
        REQUIRE(island.y + island.height <= height);
    }
}

TEST_CASE("Le panneau d'une case distingue la mer d'un lac", "[island][cell_info]") {
    World world = SmallIsland();
    world.At({2, 2}) = Cell{Terrain::Eau};
    Simulation simulation{std::move(world), std::mt19937{1}};
    const SimulationSnapshot snapshot = simulation.Snapshot();
    REQUIRE(DescribeCell(snapshot, {0, 0})[1] == "Terrain : Mer");
    REQUIRE(DescribeCell(snapshot, {2, 2})[1] == "Terrain : Eau");
}

TEST_CASE("En 3D, la mer n'a pas de dalles et la cote basse a du sable", "[island][scene3d]") {
    World world = SmallIsland();
    const OrbitCamera camera{6, 5};
    const auto faces = BuildScene(world, {}, 1.0, camera, Screen, std::nullopt);
    // Seules les 12 cases de terre ont un sol ; le tour de l'île a 14 côtés au bord de la mer.
    REQUIRE(CountOf(faces, FaceKind::Ground) == 12);
    REQUIRE(CountOf(faces, FaceKind::Beach) == 14);
    // La mer est plus basse : la côte montre un flanc, du seul côté vu par la caméra de départ.
    REQUIRE(CountOf(faces, FaceKind::Cliff) >= 4);

    // La mer choisie reste encadrée, par quatre bandes.
    const auto selected = BuildScene(world, {}, 1.0, camera, Screen, Position{0, 0});
    REQUIRE(CountOf(selected, FaceKind::Selection) == 4);
    REQUIRE(CountOf(selected, FaceKind::Ground) == 12);

    // Une côte haute est une falaise, sans sable.
    for (int x = 1; x < 5; ++x) {
        for (int y = 1; y < 4; ++y) world.At({x, y}).SetElevation(BeachLevel + 1);
    }
    REQUIRE(CountOf(BuildScene(world, {}, 1.0, camera, Screen, std::nullopt), FaceKind::Beach) == 0);
}

TEST_CASE("Le decor d'une ile suit sa cote, sans socle", "[island][backdrop]") {
    const World island = SmallIsland();
    const World plain{6, 5};
    OrbitCamera camera{6, 5};
    camera.Rotate(0.0, -2.0);
    const auto around = BuildBackdrop(camera, island, Screen, 0.0);
    const auto walls = BuildBackdrop(camera, plain, Screen, 0.0);
    // 10 cases de côte, trois ronds de deux polygones chacune, puis le fond : 3 lignes dans chacun des deux blocs.
    REQUIRE(CountOf(around, FaceKind::Shore) == 10 * 3 * 2 + 6);
    REQUIRE(CountOf(walls, FaceKind::Shore) != CountOf(around, FaceKind::Shore));
    // L'écume bouge avec le temps.
    const auto shapes = [](const std::vector<Face>& faces) {
        std::vector<int> points;
        for (const Face& face : faces) {
            if (face.kind != FaceKind::Shore) continue;
            for (std::size_t i = 0; i < face.pointCount; ++i) points.push_back(face.points[i].x);
        }
        return points;
    };
    REQUIRE(shapes(around) == shapes(BuildBackdrop(camera, island, Screen, 0.0)));
    REQUIRE(shapes(around) != shapes(BuildBackdrop(camera, island, Screen, 2.0)));
}

TEST_CASE("Un lac a le meme dessin que la mer, avec ou sans ile", "[island][scene3d][backdrop]") {
    World lake{6, 5};
    lake.At({2, 2}) = Cell{Terrain::Eau};
    World island = SmallIsland();
    island.At({2, 2}) = Cell{Terrain::Eau};
    const OrbitCamera camera{6, 5};

    // Pas de dalle sur le lac, du sable sur ses quatre rives.
    const auto faces = BuildScene(lake, {}, 1.0, camera, Screen, std::nullopt);
    REQUIRE(CountOf(faces, FaceKind::Ground) == 29);
    REQUIRE(CountOf(faces, FaceKind::Beach) == 4);
    REQUIRE(CountOf(faces, FaceKind::Water) == 0);
    const auto around = BuildScene(island, {}, 1.0, camera, Screen, std::nullopt);
    REQUIRE(CountOf(around, FaceKind::Ground) == 11);
    REQUIRE(CountOf(around, FaceKind::Beach) > 14);

    // Sans île, le décor ajoute la surface du lac et les ronds de ses quatre rives.
    const World dry{6, 5};
    OrbitCamera low{6, 5};
    low.Rotate(0.0, -2.0);
    const auto with = BuildBackdrop(low, lake, Screen, 0.0);
    REQUIRE(CountOf(with, FaceKind::Shore) > CountOf(BuildBackdrop(low, dry, Screen, 0.0), FaceKind::Shore) + 4 * 3);
}

TEST_CASE("L'eau en hauteur, creee par une source, a les memes teintes qu'un lac", "[island][scene3d][backdrop]") {
    World world{6, 5};
    for (int y = 0; y < 5; ++y) {
        for (int x = 0; x < 6; ++x) world.At({x, y}).SetElevation(3);
    }
    world.At({2, 2}) = Cell{Terrain::Eau};
    world.At({2, 2}).SetElevation(3);
    const OrbitCamera camera{6, 5};
    const auto faces = BuildScene(world, {}, 1.0, camera, Screen, std::nullopt);
    // Une nappe et ses rivages ; pas de sable à cette hauteur.
    REQUIRE(CountOf(faces, FaceKind::Water) > 1);
    REQUIRE(CountOf(faces, FaceKind::Beach) == 0);
    REQUIRE(CountOf(faces, FaceKind::Ground) == 29);

    const auto colorsOf = [](const std::vector<Face>& all, const FaceKind kind) {
        std::set<std::array<int, 3>> colors;
        for (const Face& face : all) {
            if (face.kind == kind) colors.insert({face.color.red, face.color.green, face.color.blue});
        }
        return colors;
    };
    // Les trois mêmes teintes que les rivages d'un lac au niveau le plus bas, dans la scène comme dans le décor.
    World lake{6, 5};
    lake.At({2, 2}) = Cell{Terrain::Eau};
    const auto high = colorsOf(faces, FaceKind::Water);
    const auto low = colorsOf(BuildBackdrop(camera, lake, Screen, 0.0), FaceKind::Shore);
    REQUIRE(high.size() == 3);
    for (const Color band : WaterLookOf(std::nullopt).bands) {
        REQUIRE(high.contains({band.red, band.green, band.blue}));
        REQUIRE(low.contains({band.red, band.green, band.blue}));
    }
}
