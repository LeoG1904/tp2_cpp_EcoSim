#include <catch2/catch_all.hpp>

import std;
import ecosim.simulation;
import ecosim.grid_habitat;

using namespace ecosim;

namespace {
    /// Une ligne de prairies d'un seul biome.
    World Strip(const Biome zone, const int length = 12) {
        World world{length, 1};
        for (int x = 0; x < length; ++x) world.At({x, 0}).SetZone(zone);
        return world;
    }
}

TEST_CASE("La carte ne reçoit des biomes que sur demande, sans rien changer d'autre", "[biome]") {
    std::mt19937 plainRng{7};
    std::mt19937 zonedRng{7};
    const World plain = GenerateRandomWorld(40, 30, plainRng, 10, 10, 3);
    const World zoned = GenerateRandomWorld(40, 30, zonedRng, 10, 10, 3, true);
    // Le même hasard est consommé.
    REQUIRE(plainRng() == zonedRng());

    std::array<int, 4> counts{};
    int prairies = 0;
    for (int y = 0; y < 30; ++y) {
        for (int x = 0; x < 40; ++x) {
            const Cell& a = plain.At({x, y});
            const Cell& b = zoned.At({x, y});
            REQUIRE(a.Zone() == Biome::Meadow);
            REQUIRE(a.Ground() == b.Ground());
            REQUIRE(a.Vegetation() == b.Vegetation());
            REQUIRE(a.Elevation() == b.Elevation());
            if (!b.IsAccessible()) {
                REQUIRE(b.Zone() == Biome::Meadow);
                continue;
            }
            ++prairies;
            ++counts[static_cast<std::size_t>(b.Zone())];
        }
    }
    const auto share = [&](const Biome zone) { return counts[static_cast<std::size_t>(zone)] * 100.0 / prairies; };
    REQUIRE(share(Biome::Desert) == Catch::Approx(20).margin(1));
    REQUIRE(share(Biome::Forest) == Catch::Approx(25).margin(1));
    REQUIRE(share(Biome::Marsh) == Catch::Approx(10).margin(1));
    REQUIRE(share(Biome::Meadow) == Catch::Approx(45).margin(1));
}

TEST_CASE("La forêt et le marais ralentissent la marche, pas le désert", "[biome]") {
    const auto travelled = [](const Biome zone) {
        const World world = Strip(zone);
        Deer deer{1, {1, 0}, 50};
        deer.Place({1.5, 0.5}, 0.0);
        deer.Advance(world, {0.0, 1.0}, 0);
        return deer.Location().x - 1.5;
    };
    const double meadow = travelled(Biome::Meadow);
    REQUIRE(meadow > 0.0);
    REQUIRE(travelled(Biome::Desert) == Catch::Approx(meadow));
    REQUIRE(travelled(Biome::Forest) == Catch::Approx(meadow * 0.8));
    REQUIRE(travelled(Biome::Marsh) == Catch::Approx(meadow * 0.5));
}

TEST_CASE("Une proie en forêt n'est repérée que de deux fois plus près, mais se capture au contact", "[biome]") {
    World world = Strip(Biome::Meadow);
    world.At({4, 0}).SetZone(Biome::Forest);
    std::vector<std::unique_ptr<Animal>> animals;
    animals.push_back(std::make_unique<Wolf>(1, Position{1, 0}, 50, AnimalOptions{}));
    animals.push_back(std::make_unique<Rabbit>(2, Position{4, 0}, 50, AnimalOptions{}));
    SimulationStats stats;
    GridHabitat habitat{world, animals, stats};
    const Animal& wolf = *animals[0];
    // La proie est à 3 cases : à découvert, une vue de 4 suffirait ; en forêt, il en faut 6.
    REQUIRE_FALSE(habitat.NearestPrey(wolf, wolf.Location(), 4.0).has_value());
    REQUIRE(habitat.NearestPrey(wolf, wolf.Location(), 6.5).has_value());
    // Hors de la forêt, la même vue la trouve.
    world.At({4, 0}).SetZone(Biome::Meadow);
    REQUIRE(habitat.NearestPrey(wolf, wolf.Location(), 4.0).has_value());
    world.At({4, 0}).SetZone(Biome::Forest);
    // La capture ne dépend pas de la vue.
    REQUIRE(habitat.CatchPrey(wolf, wolf.Location(), 3.0).has_value());
}

TEST_CASE("Le désert donne peu d'herbe et le marais deux fois plus", "[biome]") {
    World world{4, 1};
    for (int x = 0; x < 4; ++x) world.At({x, 0}).SetZone(static_cast<Biome>(x));
    for (int generation = 1; generation <= 40; ++generation) GrowVegetation(world, 1, generation, 0);
    REQUIRE(world.At({static_cast<int>(Biome::Meadow), 0}).Vegetation() == 40);
    REQUIRE(world.At({static_cast<int>(Biome::Forest), 0}).Vegetation() == 40);
    REQUIRE(world.At({static_cast<int>(Biome::Desert), 0}).Vegetation() == 10);
    REQUIRE(world.At({static_cast<int>(Biome::Marsh), 0}).Vegetation() == 80);
}

TEST_CASE("La part d'un sol se combine avec la saison", "[biome][season]") {
    const auto grown = [](const int length, const int share) {
        int total = 0;
        for (int generation = 1; generation <= 4 * length; ++generation) {
            total += SeasonalGrowth(2, generation, length, share);
        }
        return total;
    };
    // Une année de saisons de 40 générations donne exactement 160 générations normales.
    REQUIRE(grown(40, 100) == 320);
    REQUIRE(grown(40, 25) == 80);
    REQUIRE(grown(40, 200) == 640);
}

TEST_CASE("La soif monte deux fois plus vite dans le désert", "[biome]") {
    const auto waterAfterOneGeneration = [](const Biome zone) {
        SimulationSettings settings;
        World world = Strip(zone);
        // Une berge n'existe pas : personne ne peut boire.
        Simulation simulation{std::move(world), std::mt19937{1}, settings};
        simulation.AddAnimal(AnimalKind::Wolf, {3, 0}, 100);
        simulation.Step();
        return *simulation.Animals().front().hydration;
    };
    const int meadow = waterAfterOneGeneration(Biome::Meadow);
    const int lost = Animal::MaxHydration - meadow;
    REQUIRE(lost > 0);
    REQUIRE(waterAfterOneGeneration(Biome::Forest) == meadow);
    REQUIRE(waterAfterOneGeneration(Biome::Desert) == Animal::MaxHydration - 2 * lost);
}

TEST_CASE("Le réglage des biomes construit la carte de la partie", "[biome]") {
    const auto zonedCells = [](const bool enabled) {
        SimulationSettings settings;
        settings.biomesEnabled = enabled;
        const Simulation simulation = CreateRandomSimulation(30, 20, settings, 3);
        int zoned = 0;
        for (int y = 0; y < 20; ++y) {
            for (int x = 0; x < 30; ++x) zoned += simulation.Map().At(Position{x, y}).Zone() != Biome::Meadow;
        }
        return zoned;
    };
    REQUIRE(zonedCells(false) == 0);
    REQUIRE(zonedCells(true) > 100);
}
