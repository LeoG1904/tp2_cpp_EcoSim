/**
 * @file
 * @brief Le cycle d'une génération.
 */
module ecosim.simulation;

import std;
import ecosim.grid_habitat;

namespace ecosim {
    void GrowVegetation(World& world, const int growth) {
        for (int y = 0; y < world.GetHeight(); ++y) {
            for (int x = 0; x < world.GetWidth(); ++x) {
                Cell& cell = world.GetCell(Position{x, y});
                if (cell.GetTerrain() == Terrain::Prairie) {
                    cell.SetVegetation(cell.GetVegetation() + growth);
                }
            }
        }
    }

    Simulation::Simulation(World world, std::mt19937 rng, const SimulationSettings& settings)
        // La carte est déjà rangée dans le membre : les chemins sont calculés sur elle.
        : world{std::move(world)}, settings{settings}, water{this->world}, rng{std::move(rng)},
          // Tiré d'une copie : le générateur principal n'avance pas.
          geneRng{static_cast<std::uint32_t>(std::mt19937{this->rng}() ^ 0x9E3779B9u)},
          decisionSeed{static_cast<std::uint32_t>(std::mt19937{this->rng}() ^ 0x85EBCA6Bu)} {
        stats.RecordSample(Measure());
    }

    bool Simulation::HasThirst() const noexcept { return settings.thirstEnabled; }

    std::size_t Simulation::WorkerCount() const { return workers ? workers->Size() : 0; }

    std::size_t Simulation::ThreadsUsed() const noexcept { return threadsUsed; }

    bool Simulation::HasGenetics() const noexcept { return settings.geneticsEnabled; }

    /// @brief Ce que garde le tour d'un groupe (proies ou chasseurs) d'un petit pas à l'autre : la liste de ses animaux et leurs décisions.
    struct Simulation::Turn {
        /// @brief Ce que les animaux perçoivent et modifient autour d'eux.
        GridHabitat& habitat;
        /// @brief Les animaux du groupe qui joue, dans l'ordre de la liste.
        std::vector<Animal*> movers;
        /// @brief La décision de chacun.
        std::vector<Steering> decisions;
        /// @brief La case de chacun avant d'avancer.
        std::vector<Position> before;
    };

    void Simulation::PlayTurn(Turn& turn, const bool preyTurn, const int tick) {
        const bool thirst = HasThirst();
        std::vector<Animal*>& movers = turn.movers;
        movers.clear();
        for (auto& animal : animals) {
            if (animal->IsPrey() == preyTurn && animal->IsAlive()) movers.push_back(animal.get());
        }
        // D'abord tout le groupe décide : rien n'est modifié, les workers peuvent se partager la liste.
        turn.decisions.resize(movers.size());
        const std::size_t deciding = RunInPackets(workers.get(), movers.size(),
            [&](const std::size_t first, const std::size_t last) {
                for (std::size_t i = first; i < last; ++i) {
                    DecisionRng choice{DecisionSeed(decisionSeed, movers[i]->GetId(), generation, tick)};
                    turn.decisions[i] = movers[i]->Steer(turn.habitat, choice);
                }
            });
        threadsUsed = std::max(threadsUsed, deciding);
        // Puis tout le groupe avance : chacun ne modifie que lui-même, la carte est seulement lue.
        turn.before.resize(movers.size());
        const std::size_t advancing = RunInPackets(workers.get(), movers.size(),
            [&](const std::size_t first, const std::size_t last) {
                for (std::size_t i = first; i < last; ++i) {
                    Animal& animal = *movers[i];
                    turn.before[i] = animal.GetPosition();
                    animal.Advance(world, turn.decisions[i], tick);
                    // Passer sur une berge suffit pour boire.
                    if (thirst && water.CanDrink(animal.GetPosition())) animal.Drink();
                }
            });
        threadsUsed = std::max(threadsUsed, advancing);
        // Sur le seul thread de calcul : les cases sont mises à jour, toutes avant la première action.
        for (std::size_t i = 0; i < movers.size(); ++i) turn.habitat.Moved(*movers[i], turn.before[i]);
        // Puis chacun agit à son tour : deux animaux peuvent vouloir la même proie ou la même herbe.
        for (Animal* animal : movers) animal->Act(turn.habitat, tick);
    }

    void Simulation::MoveAndInteract() {
        GridHabitat habitat{world, animals, stats, HasThirst() ? &water : nullptr};
        for (auto& animal : animals) {
            animal->StartPath();
            animal->BeginGeneration(rng);
        }
        // Les threads ne sont créés que s'il y a assez d'animaux pour plusieurs paquets.
        if (settings.workersEnabled && !workers && animals.size() > MinAnimalsPerPacket) {
            workers = std::make_unique<WorkerPool>(WorkerPool::RecommendedWorkers());
        }
        threadsUsed = 0;
        Turn turn{habitat, {}, {}, {}};
        for (int tick = 0; tick < TicksPerGeneration; ++tick) {
            // Les proies jouent d'abord, puis les chasseurs.
            PlayTurn(turn, true, tick);
            PlayTurn(turn, false, tick);
            // Les captures sont déjà faites : une collision ne sauve pas une proie atteinte.
            // Les corps ne sont écartés qu'un petit pas sur trois : leur zone de contact compense les autres.
            if (SeparatesAfter(tick)) threadsUsed = std::max(threadsUsed, habitat.Separate(tick, workers.get()));
            habitat.FormCouples();
        }
    }

    void Simulation::GiveBirth(const Animal& mother, const Animal& father,
                               std::vector<std::unique_ptr<Animal>>& newborns) {
        const SpeciesTraits& traits = mother.GetTraits();
        std::uniform_int_distribution<int> litter{traits.litterMin, traits.litterMax};
        std::bernoulli_distribution female{0.5};
        const int size = litter(rng);
        for (int i = 0; i < size; ++i) {
            const Sex sex = female(rng) ? Sex::Female : Sex::Male;
            newborns.push_back(mother.CreateOffspring(nextId++, sex));
            if (HasGenetics()) {
                newborns.back()->SetGenes(InheritGenes(mother.GetGenes(), father.GetGenes(), geneRng));
            }
            // Sans la soif, personne ne boit : le petit naît désaltéré, sinon il resterait stérile.
            if (!HasThirst()) newborns.back()->Drink();
            stats.RecordBirth(mother.GetKind());
        }
    }

    void Simulation::LiveAndReproduce() {
        // Les proies capturées sont déjà comptées parmi les morts.
        std::vector<Animal*> living;
        for (auto& animal : animals) {
            if (animal->IsAlive()) living.push_back(animal.get());
        }
        // Tous vieillissent avant la première naissance : sinon la place d'un parent dans la liste changerait son repos.
        for (Animal* animal : living) {
            animal->SpendGeneration();
            if (HasThirst()) animal->LoseWater();
        }
        std::vector<std::unique_ptr<Animal>> newborns;
        for (Animal* animal : living) {
            // La femelle d'un couple met la portée au monde, si son partenaire a survécu.
            Animal* const partner = animal->GetPartner();
            if (animal->GetSex() == Sex::Female && partner && partner->IsAlive() && animal->IsAlive()) {
                std::bernoulli_distribution birth{animal->GetOptions().birthPercent / 100.0};
                if (birth(rng)) {
                    GiveBirth(*animal, *partner, newborns);
                    animal->PayReproductionCost();
                    partner->PayReproductionCost();
                }
            }
        }
        // Les morts sont comptées à la fin, une fois toutes les portées payées.
        for (const Animal* animal : living) {
            if (!animal->IsAlive()) {
                // Une seule cause est comptée : la faim, puis la soif, puis la vieillesse.
                stats.RecordDeath(animal->GetKind(), animal->GetEnergy() <= 0 ? DeathCause::Starvation
                    : animal->GetHydration() <= 0 ? DeathCause::Thirst : DeathCause::OldAge);
            }
        }

        std::erase_if(animals, [](const auto& animal) { return !animal->IsAlive(); });
        for (auto& newborn : newborns) animals.push_back(std::move(newborn));
    }

    void Simulation::Step() {
        if (IsFinished()) return;
        stats.BeginGeneration();
        GrowVegetation(world, settings.vegetationGrowth);
        MoveAndInteract();
        LiveAndReproduce();
        ++generation;
        stats.RecordSample(Measure());
    }
}
