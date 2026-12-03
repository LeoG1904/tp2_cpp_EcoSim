#include <catch2/catch_all.hpp>

import std;
import ecosim.simulation;

using namespace ecosim;

namespace {
    /// L'herbe totale gagnée par une prairie entre deux générations incluses.
    int Grown(const int growth, const int first, const int last, const int length) {
        int total = 0;
        for (int generation = first; generation <= last; ++generation) total += SeasonalGrowth(growth, generation, length);
        return total;
    }
}

TEST_CASE("Les saisons se suivent, du printemps à l'hiver, puis recommencent", "[season]") {
    REQUIRE_FALSE(SeasonAt(1, 0).has_value());
    REQUIRE_FALSE(SeasonAt(50, -3).has_value());
    // La génération 0, l'état de départ, est au printemps.
    REQUIRE(SeasonAt(0, 10) == Season::Spring);
    REQUIRE(SeasonAt(1, 10) == Season::Spring);
    REQUIRE(SeasonAt(10, 10) == Season::Spring);
    REQUIRE(SeasonAt(11, 10) == Season::Summer);
    REQUIRE(SeasonAt(21, 10) == Season::Autumn);
    REQUIRE(SeasonAt(31, 10) == Season::Winter);
    REQUIRE(SeasonAt(40, 10) == Season::Winter);
    REQUIRE(SeasonAt(41, 10) == Season::Spring);
}

TEST_CASE("Sur une année, les effets des saisons valent la normale en moyenne", "[season]") {
    int growth = 0;
    int births = 0;
    for (const Season season : Seasons) {
        growth += EffectsOf(season).growthPercent;
        births += EffectsOf(season).birthPercent;
    }
    REQUIRE(growth == 400);
    REQUIRE(births == 400);
}

TEST_CASE("La repousse d'une saison est répartie exactement sur ses générations", "[season]") {
    // Sans saisons, rien ne change.
    REQUIRE(SeasonalGrowth(3, 17, 0) == 3);
    for (const int growth : {1, 2, 5}) {
        for (const int length : {10, 25, 50}) {
            CAPTURE(growth, length);
            REQUIRE(Grown(growth, 1, length, length) == growth * 200 * length / 100);
            REQUIRE(Grown(growth, length + 1, 2 * length, length) == growth * 130 * length / 100);
            REQUIRE(Grown(growth, 2 * length + 1, 3 * length, length) == growth * 70 * length / 100);
            REQUIRE(Grown(growth, 3 * length + 1, 4 * length, length) == 0);
        }
    }
    // Avec une durée de 10 et une repousse de 1, une année donne exactement autant d'herbe que sans saisons.
    REQUIRE(Grown(1, 1, 40, 10) == 40);
}

TEST_CASE("La chance de naissance suit la saison, sans dépasser 100 %", "[season]") {
    REQUIRE(SeasonalBirthChance(20, std::nullopt) == 0.2);
    REQUIRE(SeasonalBirthChance(20, Season::Spring) == Catch::Approx(0.3));
    REQUIRE(SeasonalBirthChance(20, Season::Winter) == Catch::Approx(0.1));
    REQUIRE(SeasonalBirthChance(90, Season::Spring) == 1.0);
}

TEST_CASE("La simulation fait repousser l'herbe et mesure la saison de chaque génération", "[season]") {
    SimulationSettings settings;
    settings.seasonLength = 5;
    settings.vegetationGrowth = 2;
    settings.thirstEnabled = false;
    Simulation simulation{World{6, 6}, std::mt19937{1}, settings};
    // Un loup ne mange pas d'herbe : il garde la partie en vie sans toucher à la végétation.
    simulation.AddAnimal(AnimalKind::Wolf, {3, 3}, 100);
    REQUIRE(simulation.Stats().History().back().season == Season::Spring);
    int expected = 0;
    for (int generation = 1; generation <= 12; ++generation) {
        simulation.Step();
        expected += SeasonalGrowth(2, generation, 5);
        CAPTURE(generation);
        REQUIRE(simulation.Map().At(Position{0, 0}).Vegetation() == expected);
        REQUIRE(simulation.Stats().History().back().season == SeasonAt(generation, 5));
    }
    REQUIRE(simulation.Snapshot().history.back().season == Season::Autumn);
}

TEST_CASE("Sans saisons, les mesures n'en portent aucune", "[season]") {
    SimulationSettings settings;
    Simulation simulation{World{4, 4}, std::mt19937{1}, settings};
    simulation.AddAnimal(AnimalKind::Wolf, {1, 1});
    simulation.Step();
    REQUIRE_FALSE(simulation.Stats().History().back().season.has_value());
}
