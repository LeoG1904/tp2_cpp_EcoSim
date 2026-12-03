/**
 * @file
 * @brief Ajout, comptage et mesure des animaux.
 */
module ecosim.simulation;

import std;

namespace ecosim {
    const World& Simulation::Map() const noexcept { return world; }
    int Simulation::Generation() const noexcept { return generation; }

    std::size_t Simulation::Count(const AnimalKind kind) const {
        return static_cast<std::size_t>(std::ranges::count_if(animals, [kind](const auto& animal) {
            return animal->Kind() == kind;
        }));
    }

    bool Simulation::IsFinished() const noexcept { return animals.empty(); }

    std::vector<AnimalSnapshot> Simulation::Animals() const {
        std::vector<AnimalSnapshot> result;
        result.reserve(animals.size());
        const bool thirst = HasThirst();
        const bool genetics = HasGenetics();
        for (const auto& animal : animals) {
            result.push_back({animal->Id(), animal->CellUnder(), animal->Kind(),
                              animal->Age(), animal->Energy(),
                              animal->Trajectory(), animal->ParentId(), animal->Gender(),
                              thirst ? std::optional<int>{animal->Hydration()} : std::nullopt,
                              genetics ? std::optional<Genes>{animal->Genome()} : std::nullopt,
                              animal->IsSick()});
        }
        return result;
    }

    const SimulationStats& Simulation::Stats() const noexcept { return stats; }

    SimulationSnapshot Simulation::Snapshot() const {
        return {world, Animals(), generation, stats.History()};
    }

    std::size_t SimulationSnapshot::Count(const AnimalKind kind) const {
        return static_cast<std::size_t>(std::ranges::count(animals, kind, &AnimalSnapshot::kind));
    }

    bool SimulationSnapshot::IsFinished() const noexcept { return animals.empty(); }

    PopulationSample Simulation::Measure() const {
        PopulationSample sample{generation};
        sample.season = SeasonAt(generation, settings.seasonLength);
        for (const auto& animal : animals) {
            SpeciesSample& species = sample.species[animal->Kind()];
            ++species.population;
            species.energy += animal->Energy();
            species.speedGene += animal->Genome().speed;
            species.visionGene += animal->Genome().vision;
            species.sizeGene += animal->Genome().size;
        }
        for (SpeciesSample& species : sample.species.values) {
            if (species.population == 0) continue;
            const double count = static_cast<double>(species.population);
            for (double* mean : {&species.energy, &species.speedGene, &species.visionGene, &species.sizeGene}) {
                *mean /= count;
            }
        }
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) {
                const Cell& cell = world.At(Position{x, y});
                if (cell.IsAccessible()) sample.vegetation += cell.Vegetation();
            }
        }
        return sample;
    }

    void Simulation::AddAnimal(const AnimalKind kind, const Position position,
                               const std::optional<int> energy) {
        Spawn(kind, position, energy);
        stats.RecordSample(Measure());
    }

    void Simulation::Spawn(const AnimalKind kind, const Position position,
                           const std::optional<int> energy) {
        if (!world.IsInside(position) || !world.At(position).IsAccessible()) {
            throw std::invalid_argument{"Un animal doit naître sur une prairie"};
        }
        animals.push_back(SpeciesOf(kind).create(nextId, position,
                                                 energy.value_or(Animal::StartingEnergy),
                                                 settings.species[kind].options));
        animals.back()->SetGender(placed[kind]++ % 2 == 0 ? Sex::Female : Sex::Male);
        if (HasGenetics()) animals.back()->SetGenome(RandomFounderGenes(geneRng));
        ++nextId;
    }

    void Simulation::Seed(const AnimalKind kind, const int count) {
        if (count < 0) throw std::invalid_argument{"Population initiale négative"};
        if (count == 0) return;

        std::vector<Position> accessible;
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) {
                const Position position{x, y};
                if (world.At(position).IsAccessible()) accessible.push_back(position);
            }
        }
        if (accessible.empty()) throw std::runtime_error{"Aucune prairie pour les animaux"};

        std::uniform_int_distribution<std::size_t> pick{0, accessible.size() - 1};
        // Les animaux ne partent pas du centre exact des cases.
        std::uniform_real_distribution<double> within{0.2, 0.8};
        std::uniform_real_distribution<double> direction{-std::numbers::pi, std::numbers::pi};
        for (int i = 0; i < count; ++i) {
            const Position cell = accessible[pick(rng)];
            Spawn(kind, cell, std::nullopt);
            const double x = cell.x + within(rng);
            const double y = cell.y + within(rng);
            animals.back()->Place({x, y}, direction(rng));
        }
        stats.RecordSample(Measure());
    }

    Simulation CreateRandomSimulation(const int width, const int height,
                                      const SimulationSettings& settings, const std::uint32_t seed) {
        std::mt19937 rng{seed};
        World world = GenerateRandomWorld(width, height, rng,
                                          settings.waterPercent, settings.obstaclePercent,
                                          settings.reliefLevels, settings.biomesEnabled,
                                          settings.islandEnabled);
        Simulation simulation{std::move(world), std::mt19937{static_cast<std::uint32_t>(rng())},
                              settings};
        for (const SpeciesInfo& info : SpeciesCatalog()) {
            simulation.Seed(info.kind, settings.species[info.kind].initialCount);
        }
        return simulation;
    }
}
