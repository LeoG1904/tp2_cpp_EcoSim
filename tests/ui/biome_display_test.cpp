#include <catch2/catch_all.hpp>

import std;
import ecosim.scene3d;
import ecosim.species_style;
import ecosim.settings_form;
import ecosim.controller;
import ecosim.layout;
import ecosim.cell_info;

using namespace ecosim;

TEST_CASE("Chaque biome a son nom, sa couleur et la liste de ses effets", "[biome][style]") {
    REQUIRE(BiomeName(Biome::Meadow) == "Prairie");
    REQUIRE(BiomeName(Biome::Desert) == "Désert");
    constexpr Color grass{80, 180, 70};
    const Color meadow = BiomeTint(grass, Biome::Meadow);
    REQUIRE((meadow.red == grass.red && meadow.green == grass.green && meadow.blue == grass.blue));
    // Le désert tire vers le sable, la forêt est plus sombre.
    REQUIRE(BiomeTint(grass, Biome::Desert).red > grass.red + 80);
    REQUIRE(BiomeTint(grass, Biome::Forest).green < grass.green - 50);

    REQUIRE(BiomeLabels(Biome::Meadow).empty());
    REQUIRE(BiomeLabels(Biome::Forest) == std::vector<std::string>{"Proies repérées : 50 %", "Marche : 80 %"});
    REQUIRE(BiomeLabels(Biome::Desert) == std::vector<std::string>{"Herbe : 25 %", "Soif : 200 %"});
    REQUIRE(BiomeLabels(Biome::Marsh) == std::vector<std::string>{"Herbe : 200 %", "Marche : 50 %"});
    REQUIRE(BiomeButtonLabel(false) == "Biomes : coupés");
    REQUIRE(BiomeButtonLabel(true) == "Biomes : activés");
    REQUIRE(BiomeSummary(false) != BiomeSummary(true));
}

TEST_CASE("Le bouton des biomes les active puis les coupe", "[biome][controller]") {
    UiController controller{1920, 1080, 40};
    SimulationSettings settings = DefaultSettings(48, 27);
    RawInput click;
    click.click = PointerPosition{BiomeButton(1920, 1080).x + 1, BiomeButton(1920, 1080).y + 1};
    controller.Handle(click, true, false, settings);
    REQUIRE(settings.biomesEnabled);
    controller.Handle(click, true, false, settings);
    REQUIRE_FALSE(settings.biomesEnabled);
}

TEST_CASE("Les encadrés des saisons et des biomes sont côte à côte, chacun avec son bouton", "[biome][layout]") {
    for (const auto& [width, height] : {std::pair{1366, 768}, std::pair{1920, 1080}}) {
        const UiRect seasons = SeasonPanel(width, height);
        const UiRect biomes = BiomePanel(width, height);
        REQUIRE(seasons.x + seasons.width < biomes.x);
        REQUIRE(biomes.x + biomes.width <= width);
        REQUIRE((biomes.y == seasons.y && biomes.height == seasons.height));
        for (const auto& [panel, button] : {std::pair{seasons, SeasonButton(width, height)},
                                            std::pair{biomes, BiomeButton(width, height)}}) {
            REQUIRE(button.x >= panel.x);
            REQUIRE(button.x + button.width <= panel.x + panel.width);
            REQUIRE(button.y >= panel.y);
        }
    }
}

TEST_CASE("Le panneau d'une case nomme son biome", "[biome][cell_info]") {
    World world{4, 4};
    world.At({1, 1}).SetZone(Biome::Marsh);
    Simulation simulation{std::move(world), std::mt19937{1}};
    const SimulationSnapshot snapshot = simulation.Snapshot();
    REQUIRE(DescribeCell(snapshot, {1, 1})[1] == "Terrain : Marais");
    REQUIRE(DescribeCell(snapshot, {0, 0})[1] == "Terrain : Prairie");
}

TEST_CASE("En 3D, la forêt porte des arbres et plus de touffes", "[biome][scene3d]") {
    World world{6, 4};
    for (int x = 0; x < 6; ++x) {
        world.At({x, 1}).SetVegetation(80);
        world.At({x, 1}).SetZone(Biome::Forest);
        world.At({x, 2}).SetVegetation(80);
    }
    const auto faces = BuildScene(world, {}, 1.0, OrbitCamera{6, 4}, {1280, 720}, std::nullopt);
    const auto count = [&](const FaceKind kind) {
        return std::ranges::count(faces, kind, &Face::kind);
    };
    // Six arbres de trois blocs, chacun montrant au moins son dessus et un côté.
    REQUIRE(count(FaceKind::Tree) >= 6 * 3 * 2);
    // Seules les six prairies ordinaires ont des touffes.
    REQUIRE(count(FaceKind::Grass) == 6 * GrassTuftCount(80));
    REQUIRE(count(FaceKind::Puddle) == 0);
    // Une case de marais reçoit sa flaque.
    world.At({0, 0}).SetZone(Biome::Marsh);
    const auto wet = BuildScene(world, {}, 1.0, OrbitCamera{6, 4}, {1280, 720}, std::nullopt);
    REQUIRE(std::ranges::count(wet, FaceKind::Puddle, &Face::kind) == 1);
}
