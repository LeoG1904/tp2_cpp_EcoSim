#include <catch2/catch_all.hpp>

import std;
import ecosim.simulation;

using namespace ecosim;

TEST_CASE("La simulation s'arrete a la generation ou le dernier animal meurt", "[simulation]") {
    // Sans genetique, la derniere energie du cerf est depensee des la premiere generation.
    SimulationSettings settings;
    settings.geneticsEnabled = false;
    Simulation simulation{World{1, 1}, std::mt19937{3}, settings};
    simulation.AddAnimal(AnimalKind::Deer, {0, 0}, 1);
    REQUIRE_FALSE(simulation.IsFinished());

    simulation.Step();
    REQUIRE(simulation.IsFinished());
    REQUIRE(simulation.Generation() == 1);
    REQUIRE(simulation.Count(AnimalKind::Deer) == 0);
    REQUIRE(simulation.Count(AnimalKind::Wolf) == 0);
    REQUIRE(simulation.Stats().History().size() == 2);
    REQUIRE(simulation.Stats().History().back().species[AnimalKind::Deer].population == 0);
    REQUIRE(simulation.Stats().History().back().species[AnimalKind::Wolf].population == 0);

    const int vegetation = simulation.Map().At({0, 0}).Vegetation();
    for (int i = 0; i < 10; ++i) simulation.Step();
    REQUIRE(simulation.Generation() == 1);
    REQUIRE(simulation.Stats().History().size() == 2);
    REQUIRE(simulation.Map().At({0, 0}).Vegetation() == vegetation);
}
