#include <catch2/catch_all.hpp>

import std;
import ecosim.simulation;

using namespace ecosim;

TEST_CASE("La generation 0 mesure les animaux et la vegetation des prairies", "[stats]") {
    World world{3, 1};
    world.GetCell({0, 0}).SetVegetation(30);
    world.GetCell({1, 0}).SetVegetation(20);
    world.GetCell({2, 0}) = Cell{Terrain::Eau, 90};
    Simulation simulation{std::move(world), std::mt19937{1}};
    simulation.AddAnimal(AnimalKind::Deer, {0, 0}, 40);
    simulation.AddAnimal(AnimalKind::Deer, {0, 0}, 60);

    const auto& history = simulation.Stats().History();
    REQUIRE(history.size() == 1);
    REQUIRE(history.back().vegetation == 50);
    REQUIRE(history.back().species[AnimalKind::Deer].population == 2);
    REQUIRE(history.back().species[AnimalKind::Deer].energy == 50.0);
    REQUIRE(history.back().species[AnimalKind::Wolf].energy == 0.0);
    // Les animaux placés au départ ne sont pas des naissances.
    REQUIRE(simulation.Stats().Total(AnimalKind::Deer).births == 0);
}

TEST_CASE("Une proie capturee est comptee comme mangee", "[stats]") {
    Simulation simulation{World{1, 1}, std::mt19937{2}};
    simulation.AddAnimal(AnimalKind::Deer, {0, 0});
    simulation.AddAnimal(AnimalKind::Wolf, {0, 0});
    simulation.Step();

    const LifeEvents& events = simulation.Stats().Total(AnimalKind::Deer);
    REQUIRE(events.eaten == 1);
    REQUIRE(events.Deaths() == 1);
}

TEST_CASE("La faim et la vieillesse sont distinguees", "[stats]") {
    // Sans genetique, la derniere energie du cerf est depensee des la premiere generation.
    SimulationSettings exact;
    exact.geneticsEnabled = false;
    Simulation hungry{World{1, 1}, std::mt19937{3}, exact};
    hungry.AddAnimal(AnimalKind::Deer, {0, 0}, 1);
    hungry.Step();
    REQUIRE(hungry.Stats().Total(AnimalKind::Deer).starved == 1);
    REQUIRE(hungry.Stats().Total(AnimalKind::Deer).diedOfAge == 0);

    // Un lapin sterile et bien nourri vit jusqu'a son age maximum.
    SimulationSettings settings;
    settings.vegetationGrowth = 20;
    // Sans eau sur cette carte : la soif le tuerait avant la vieillesse.
    settings.thirstEnabled = false;
    settings.species[AnimalKind::Rabbit].options.birthPercent = 0;
    Simulation old{World{1, 1}, std::mt19937{4}, settings};
    old.AddAnimal(AnimalKind::Rabbit, {0, 0});
    for (int i = 0; i < Rabbit::Traits.maxAge; ++i) old.Step();
    REQUIRE(old.Stats().Total(AnimalKind::Rabbit).diedOfAge == 1);
    REQUIRE(old.Stats().Total(AnimalKind::Rabbit).starved == 0);
}

TEST_CASE("Les evenements de la derniere generation sont remis a zero", "[stats]") {
    Simulation simulation{World{1, 1}, std::mt19937{5}};
    simulation.AddAnimal(AnimalKind::Deer, {0, 0}, 1);
    simulation.AddAnimal(AnimalKind::Wolf, {0, 0}, 100);
    simulation.Step();
    REQUIRE(simulation.Stats().LastGeneration(AnimalKind::Deer).Deaths() == 1);

    simulation.Step();
    REQUIRE(simulation.Stats().LastGeneration(AnimalKind::Deer).Deaths() == 0);
    REQUIRE(simulation.Stats().Total(AnimalKind::Deer).Deaths() == 1);
}

TEST_CASE("A chaque generation, effectifs = anciens + naissances - morts", "[stats]") {
    for (const unsigned seed : {1u, 2u, 3u, 42u}) {
        std::mt19937 rng{seed};
        World world = GenerateRandomWorld(24, 14, rng);
        Simulation simulation{std::move(world), std::mt19937{rng()}};
        simulation.Seed(AnimalKind::Deer, 60);
        simulation.Seed(AnimalKind::Wolf, 8);
        while (!simulation.IsFinished() && simulation.GetGeneration() < 300) {
            const std::size_t herbivores = simulation.Count(AnimalKind::Deer);
            const std::size_t predators = simulation.Count(AnimalKind::Wolf);
            simulation.Step();
            const LifeEvents& h = simulation.Stats().LastGeneration(AnimalKind::Deer);
            const LifeEvents& p = simulation.Stats().LastGeneration(AnimalKind::Wolf);
            REQUIRE(simulation.Count(AnimalKind::Deer) == herbivores + h.births - h.Deaths());
            REQUIRE(simulation.Count(AnimalKind::Wolf) == predators + p.births - p.Deaths());
            REQUIRE(p.eaten == 0);
            // L'historique garde les evenements de chaque generation pour les graphiques.
            REQUIRE(simulation.Stats().History().back().species[AnimalKind::Deer].events.births == h.births);
            REQUIRE(simulation.Stats().History().back().species[AnimalKind::Wolf].events.Deaths() == p.Deaths());
        }
    }
}
