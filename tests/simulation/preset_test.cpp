#include <catch2/catch_all.hpp>

import std;
import ecosim.simulation;

using namespace ecosim;

namespace {
    // Même création que l'application, avec une graine fixe. Sans les workers, la partie est la même.
    Simulation Run(const Preset preset, const std::uint32_t seed, const int generations,
                   const bool workers = true) {
        constexpr int width{42};
        constexpr int height{26};
        SimulationSettings settings = PresetSettings(preset, width, height);
        settings.workersEnabled = workers ? 1 : 0;
        Simulation simulation = CreateRandomSimulation(width, height, settings, seed);
        while (!simulation.IsFinished() && simulation.GetGeneration() < generations) simulation.Step();
        return simulation;
    }

    // Joue les cartes de graines 1 a count, plusieurs a la fois, et compte celles qui gardent toutes les especes.
    int CompleteMaps(const Preset preset, const std::uint32_t count, const int generations) {
        std::atomic<std::uint32_t> next{1};
        std::atomic<int> complete{0};
        {
            std::vector<std::jthread> threads;
            const unsigned parallel = std::max(1u, std::thread::hardware_concurrency());
            for (unsigned i = 0; i < parallel; ++i) {
                threads.emplace_back([&] {
                    for (std::uint32_t seed = next++; seed <= count; seed = next++) {
                        // Les cartes tournent deja en parallele : chacune se calcule sur un seul thread.
                        const Simulation simulation = Run(preset, seed, generations, false);
                        complete += std::ranges::all_of(SpeciesCatalog(), [&simulation](const SpeciesInfo& species) {
                            return simulation.Count(species.kind) > 0;
                        });
                    }
                });
            }
        }
        return complete;
    }
}

TEST_CASE("Equilibre : les quatre especes sont le plus souvent la apres 400 generations", "[preset]") {
    // Environ 7 cartes sur 10 gardent tout le monde. Un autre compilateur arrondit les calculs autrement et
    // joue donc d'autres parties : la marge doit couvrir cette part de hasard. Sur 40 cartes, on en exige 20 :
    // avec 7 chances sur 10 par carte, un echec par malchance arrive moins d'une fois sur 100.
    const int complete = CompleteMaps(Preset::Balance, 40, 400);
    CAPTURE(complete);
    REQUIRE(complete >= 20);
}

TEST_CASE("Famine : les cerfs et les lapins disparaissent, surtout de faim", "[preset]") {
    for (const std::uint32_t seed : {1u, 2u, 3u}) {
        // Les cerfs depensent peu : les derniers ne meurent de faim que vers 200 generations.
        const Simulation simulation = Run(Preset::Famine, seed, 250);
        for (const AnimalKind kind : {AnimalKind::Deer, AnimalKind::Rabbit}) {
            const LifeEvents& events = simulation.Stats().Total(kind);
            REQUIRE(simulation.Count(kind) == 0);
            REQUIRE(events.starved > events.eaten);
        }
    }
}

TEST_CASE("Invasion : les cerfs et les lapins sont rapidement manges", "[preset]") {
    for (const std::uint32_t seed : {1u, 2u, 3u}) {
        const Simulation simulation = Run(Preset::Invasion, seed, 100);
        for (const AnimalKind kind : {AnimalKind::Deer, AnimalKind::Rabbit}) {
            const LifeEvents& events = simulation.Stats().Total(kind);
            REQUIRE(simulation.Count(kind) == 0);
            REQUIRE(events.eaten > events.starved);
        }
    }
}
