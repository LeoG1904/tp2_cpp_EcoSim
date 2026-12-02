#include <catch2/catch_all.hpp>

import std;
import ecosim.simulation;
import ecosim.grid_habitat;
import ecosim.deer;
import ecosim.rabbit;
import ecosim.wolf;
import ecosim.predator;

using namespace ecosim;

namespace {
    template <typename Species>
    std::unique_ptr<Species> With(const Genes genes, const std::uint64_t id = 1, const int energy = 50) {
        auto animal = std::make_unique<Species>(id, Position{5, 5}, energy);
        animal->SetGenes(genes);
        return animal;
    }

    bool InLimits(const Genes& genes, const int low, const int high) {
        for (const int gene : {genes.speed, genes.vision, genes.size}) {
            if (gene < low || gene > high) return false;
        }
        return true;
    }
}

TEST_CASE("Les animaux de depart different peu, un petit herite de ses parents puis mute", "[genetics]") {
    std::mt19937 rng{1};
    std::set<int> speeds;
    for (int i = 0; i < 500; ++i) {
        const Genes founder = RandomFounderGenes(rng);
        REQUIRE(InLimits(founder, 100 - Genes::FounderSpread, 100 + Genes::FounderSpread));
        speeds.insert(founder.speed);
    }
    REQUIRE(speeds.size() == 2 * Genes::FounderSpread + 1);

    const Genes mother{80, 80, 80};
    const Genes father{120, 120, 120};
    int fromMother = 0;
    int fromFather = 0;
    for (int i = 0; i < 500; ++i) {
        const Genes child = InheritGenes(mother, father, rng);
        // Chaque gene est proche de l'un des parents, jamais de leur moyenne.
        for (const int gene : {child.speed, child.vision, child.size}) {
            const bool hers = std::abs(gene - mother.speed) <= Genes::MutationStep;
            const bool his = std::abs(gene - father.speed) <= Genes::MutationStep;
            REQUIRE(hers != his);
            fromMother += hers;
            fromFather += his;
        }
    }
    REQUIRE(fromMother > 600);
    REQUIRE(fromFather > 600);
    for (int i = 0; i < 200; ++i) {
        REQUIRE(InLimits(InheritGenes({70, 130, 70}, {70, 130, 70}, rng), Genes::Minimum, Genes::Maximum));
    }
}

TEST_CASE("Les genes restent entre leurs limites", "[genetics]") {
    const auto animal = With<Deer>({10, 500, 100});
    REQUIRE(animal->GetGenes() == Genes{Genes::Minimum, Genes::Maximum, 100});
}

TEST_CASE("La vitesse allonge le trajet", "[genetics]") {
    const World world{20, 20};
    const auto travel = [&world](const int speed) {
        const auto animal = With<Deer>({speed, 100, 100});
        animal->Place({5.5, 5.5}, 0.0);
        for (int tick = 0; tick < TicksPerGeneration; ++tick) animal->Advance(world, {0.0, 1.0}, tick);
        return Distance({5.5, 5.5}, animal->GetLocation());
    };
    REQUIRE(travel(130) == Catch::Approx(travel(100) * 1.3));
    REQUIRE(travel(70) == Catch::Approx(travel(100) * 0.7));
}

TEST_CASE("La vue porte plus ou moins loin", "[genetics]") {
    SimulationStats stats;
    DecisionRng rng{1};
    // Un loup avec un point de flair voit une proie a 3 cases, droit au sud.
    const auto chases = [&](const int vision, const int distance) {
        World world{20, 20};
        std::vector<std::unique_ptr<Animal>> animals;
        animals.push_back(std::make_unique<Wolf>(1, Position{5, 5}, Animal::StartingEnergy, AnimalOptions{20, 1}));
        animals.push_back(std::make_unique<Rabbit>(2, Position{5, 5 + distance}));
        animals.front()->SetGenes({100, vision, 100});
        const GridHabitat habitat{world, animals, stats};
        return animals.front()->Steer(habitat, rng).pace == 1.0;
    };
    // Vue 2,5 plus flair 1 : 3,5 cases au naturel, 2,45 a 70 %, 4,55 a 130 %.
    REQUIRE(chases(100, 3));
    REQUIRE_FALSE(chases(70, 3));
    REQUIRE_FALSE(chases(100, 4));
    REQUIRE(chases(130, 4));
}

TEST_CASE("Chaque avantage coute de l'energie, fractions comprises", "[genetics]") {
    REQUIRE(With<Deer>({100, 100, 100})->GetUpkeepPercent() == 100);
    REQUIRE(With<Deer>({110, 100, 100})->GetUpkeepPercent() == 110);
    REQUIRE(With<Deer>({100, 110, 100})->GetUpkeepPercent() == 105);
    REQUIRE(With<Deer>({100, 100, 110})->GetUpkeepPercent() == 110);
    REQUIRE(With<Deer>({130, 130, 130})->GetUpkeepPercent() == 175);
    REQUIRE(With<Deer>({70, 70, 70})->GetUpkeepPercent() == 25);

    const auto spent = [](const Genes genes, const int generations) {
        const auto animal = With<Deer>(genes, 1, 60);
        for (int i = 0; i < generations; ++i) animal->SpendGeneration();
        return 60 - animal->GetEnergy();
    };
    REQUIRE(spent({100, 100, 100}, 10) == 10 * Deer::Traits.energyLoss);
    // 1 point a 110 % : 1,1 par generation, soit 11 en dix generations, sans rien perdre en arrondis.
    REQUIRE(spent({110, 100, 100}, 10) == 11);
    REQUIRE(spent({90, 100, 100}, 10) == 9);
}

TEST_CASE("La taille change les reserves, le corps et le seuil de reproduction", "[genetics]") {
    const auto big = With<Deer>({100, 100, 130}, 1, 100);
    const auto small = With<Deer>({100, 100, 70}, 2, 100);
    REQUIRE(big->GetMaxEnergy() == 130);
    REQUIRE(small->GetMaxEnergy() == 70);
    // Une reserve plus petite ne garde pas l'energie en trop.
    REQUIRE(small->GetEnergy() == 70);
    big->ReceiveMeal(500);
    REQUIRE(big->GetEnergy() == 130);
    REQUIRE(big->GetBodyRadius() == Catch::Approx(Deer::Traits.bodyRadius * 1.3));
    REQUIRE(big->GetReproductionEnergy() == Deer::Traits.reproductionEnergy * 130 / 100);
    // Chacun peut encore atteindre son seuil avec sa propre reserve.
    REQUIRE(small->GetReproductionEnergy() <= small->GetMaxEnergy());
    REQUIRE(big->GetReproductionEnergy() <= big->GetMaxEnergy());
}

TEST_CASE("Une grande proie nourrit davantage son chasseur", "[genetics]") {
    const auto meal = [](const int size) {
        World world{8, 8};
        SimulationStats stats;
        std::vector<std::unique_ptr<Animal>> animals;
        animals.push_back(std::make_unique<Wolf>(1, Position{3, 3}));
        animals.push_back(std::make_unique<Deer>(2, Position{3, 3}));
        animals.back()->SetGenes({100, 100, size});
        GridHabitat habitat{world, animals, stats};
        return *habitat.CatchPrey(*animals.front(), animals.front()->GetLocation(), Predator::Reach);
    };
    REQUIRE(meal(100) == 100);
    REQUIRE(meal(130) == 130);
    REQUIRE(meal(70) == 70);
}

TEST_CASE("Meme tres grands, les corps restent cherches et les proies capturables", "[genetics]") {
    for (const SpeciesInfo& species : SpeciesCatalog()) {
        REQUIRE(species.bodyRadius * Genes::Maximum / 100.0 <= MaxBodyRadius + 1e-9);
    }
    // Ecartes au plus, un loup lent atteint encore la proie en un petit pas.
    const double apart = (Wolf::Traits.bodyRadius + Deer::Traits.bodyRadius) * Genes::Maximum / 100.0;
    const double slowestStep = Wolf::Traits.speed / 100.0 * Genes::Minimum / 100.0 / TicksPerGeneration;
    REQUIRE(apart - slowestStep < Predator::Reach);
}

TEST_CASE("La genetique ne change ni la carte ni les places de depart", "[genetics]") {
    SimulationSettings off = DefaultSettings(42, 26);
    off.geneticsEnabled = false;
    const SimulationSnapshot plain = CreateRandomSimulation(42, 26, off, 9).Snapshot();
    const SimulationSnapshot varied = CreateRandomSimulation(42, 26, DefaultSettings(42, 26), 9).Snapshot();

    REQUIRE(plain.animals.size() == varied.animals.size());
    std::set<int> sizes;
    for (std::size_t i = 0; i < plain.animals.size(); ++i) {
        REQUIRE(plain.animals[i].path == varied.animals[i].path);
        REQUIRE_FALSE(plain.animals[i].genes.has_value());
        sizes.insert(varied.animals[i].genes->size);
    }
    REQUIRE(sizes.size() > 10);
    REQUIRE(plain.history.front().species[AnimalKind::Deer].speedGene == 100.0);
}

TEST_CASE("Les petits heritent en simulation, et les moyennes sont mesurees", "[genetics]") {
    SimulationSettings settings;
    settings.thirstEnabled = false;
    settings.vegetationGrowth = 20;
    settings.species[AnimalKind::Rabbit].options.birthPercent = 100;
    Simulation simulation{World{1, 1}, std::mt19937{3}, settings};
    simulation.AddAnimal(AnimalKind::Rabbit, {0, 0}, 100);
    simulation.AddAnimal(AnimalKind::Rabbit, {0, 0}, 100);
    std::map<std::uint64_t, Genes> known;
    int children = 0;
    for (int i = 0; i < 40 && !simulation.IsFinished(); ++i) {
        for (const AnimalSnapshot& animal : simulation.Animals()) known.emplace(animal.id, *animal.genes);
        simulation.Step();
        const auto all = simulation.Animals();
        double speed = 0.0;
        for (const AnimalSnapshot& animal : all) {
            speed += animal.genes->speed;
            if (!animal.parentId || known.contains(animal.id)) continue;
            // Chaque gene vient d'un animal deja connu, a une mutation pres.
            const bool inherited = std::ranges::any_of(known, [&animal](const auto& entry) {
                return std::abs(entry.second.speed - animal.genes->speed) <= Genes::MutationStep;
            });
            REQUIRE(inherited);
            ++children;
        }
        if (!all.empty()) {
            REQUIRE(simulation.Stats().History().back().species[AnimalKind::Rabbit].speedGene
                    == Catch::Approx(speed / static_cast<double>(all.size())));
        }
    }
    REQUIRE(children > 0);
}
