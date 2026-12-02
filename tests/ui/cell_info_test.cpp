#include <catch2/catch_all.hpp>

import std;
import ecosim.cell_info;
import ecosim.layout;

using namespace ecosim;

TEST_CASE("Le panneau decrit le terrain et les animaux de la case", "[cell_info]") {
    World world{2, 1};
    world.GetCell({0, 0}).SetVegetation(42);
    world.GetCell({1, 0}) = Cell{Terrain::Eau};
    SimulationSettings plain;
    plain.geneticsEnabled = false;
    Simulation simulation{std::move(world), std::mt19937{1}, plain};
    simulation.AddAnimal(AnimalKind::Deer, {0, 0}, 60);
    simulation.AddAnimal(AnimalKind::Wolf, {0, 0}, 70);

    const auto prairie = DescribeCell(simulation.Snapshot(), {0, 0});
    REQUIRE(prairie.size() == 6);
    REQUIRE(prairie[0] == "Case : colonne 1, ligne 1");
    REQUIRE(prairie[1] == "Terrain : Prairie");
    REQUIRE(prairie[2].ends_with("42 / 100"));
    REQUIRE(prairie[3].starts_with("Cerfs : 1"));
    // Un animal qui vient d'etre place est un jeune.
    REQUIRE(prairie[4].starts_with("Cerf jeune femelle "));
    // La soif est active : le panneau donne aussi l'eau de chaque animal.
    REQUIRE(prairie[4].ends_with("énergie 60, eau 100"));
    REQUIRE(prairie[5].ends_with("énergie 70, eau 100"));

    const auto water = DescribeCell(simulation.Snapshot(), {1, 0});
    REQUIRE(water.size() == 4);
    REQUIRE(water[1] == "Terrain : Eau");
    REQUIRE(water[2] == "Inaccessible aux animaux");
}

TEST_CASE("Soif coupee, le panneau ne parle pas d'eau", "[cell_info]") {
    SimulationSettings settings;
    settings.thirstEnabled = false;
    Simulation simulation{World{1, 1}, std::mt19937{1}, settings};
    simulation.AddAnimal(AnimalKind::Deer, {0, 0}, 60);
    REQUIRE(DescribeCell(simulation.Snapshot(), {0, 0})[4].ends_with("énergie 60"));
}

TEST_CASE("Le panneau precise le palier au-dessus du sol", "[cell_info]") {
    World world{1, 1};
    world.GetCell({0, 0}).SetElevation(2);
    Simulation simulation{std::move(world), std::mt19937{1}};
    REQUIRE(DescribeCell(simulation.Snapshot(), {0, 0})[1] == "Terrain : Prairie, palier 2");
}

TEST_CASE("Avec la genetique, le panneau donne les genes et liste moins d'animaux", "[cell_info]") {
    Simulation simulation{World{1, 1}, std::mt19937{2}};
    for (std::size_t i = 0; i < MaxListedWithGenes + 3; ++i) simulation.AddAnimal(AnimalKind::Deer, {0, 0});

    const SimulationSnapshot snapshot = simulation.Snapshot();
    const auto lines = DescribeCell(snapshot, {0, 0});
    REQUIRE(lines.size() == 4 + 2 * MaxListedWithGenes + 1);
    const Genes genes = *snapshot.animals.front().genes;
    REQUIRE(lines[5] == std::format("      vitesse {} %, vue {} %, taille {} %", genes.speed, genes.vision,
                                    genes.size));
    REQUIRE(lines.back() == "Autres animaux : 3");
    // Le panneau a place pour toutes ces lignes, espacees de 22 pixels.
    REQUIRE(14 + 22 * static_cast<int>(lines.size()) <= CellPanel(1280, 720, false).height);
}

TEST_CASE("Une case tres peuplee limite la liste", "[cell_info]") {
    SimulationSettings plain;
    plain.geneticsEnabled = false;
    Simulation simulation{World{1, 1}, std::mt19937{2}, plain};
    for (std::size_t i = 0; i < MaxListedAnimals + 3; ++i) simulation.AddAnimal(AnimalKind::Deer, {0, 0});

    const auto lines = DescribeCell(simulation.Snapshot(), {0, 0});
    REQUIRE(lines.size() == 4 + MaxListedAnimals + 1);
    REQUIRE(lines.back() == "Autres animaux : 3");
}
