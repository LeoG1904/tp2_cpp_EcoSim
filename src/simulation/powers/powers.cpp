/**
 * @file
 * @brief Effets des pouvoirs divins sur la carte et les animaux, propagation du feu et de la peste.
 */
module ecosim.powers;

import std;

namespace {
    /// @brief Écart gardé entre un animal déposé par un pouvoir et le bord de sa case, en cases.
    constexpr double LandingMargin{0.2};

    /// @brief Le côté d'une case où se trouve sa voisine : 0 en haut, 1 en bas, 2 à gauche, 3 à droite.
    int SideOf(const ecosim::Position from, const ecosim::Position next) {
        if (next.y != from.y) return next.y < from.y ? 0 : 1;
        return next.x < from.x ? 2 : 3;
    }

    /// @brief Un tirage de 0 à 99 qui ne dépend que de la graine.
    int Percent(const std::uint32_t seed) {
        ecosim::DecisionRng rng{seed};
        std::uniform_int_distribution<int> draw{0, 99};
        return draw(rng);
    }

    /// @brief La tornade : dépose chaque animal atteint sur une prairie lointaine, tirée au sort.
    void Scatter(const ecosim::World& world, const std::span<const std::unique_ptr<ecosim::Animal>> animals,
                 const ecosim::Position target, const std::uint32_t seed) {
        const double far = 2.0 * ecosim::RadiusOf(ecosim::GodPower::Tornado);
        std::vector<ecosim::Position> landings;
        std::vector<ecosim::Position> close;
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) {
                const ecosim::Position cell{x, y};
                if (!world.At(cell).IsAccessible()) continue;
                const bool away = ecosim::Distance(ecosim::CenterOf(cell), ecosim::CenterOf(target)) > far;
                (away ? landings : close).push_back(cell);
            }
        }
        // Sur une toute petite carte, il n'y a pas de « loin ».
        if (landings.empty()) landings = std::move(close);
        if (landings.empty()) return;
        for (const auto& animal : animals) {
            if (!ecosim::Reaches(ecosim::GodPower::Tornado, target, animal->Location())) continue;
            ecosim::DecisionRng rng{ecosim::DecisionSeed(seed, animal->Id(), 0, 0)};
            std::uniform_int_distribution<std::size_t> pick{0, landings.size() - 1};
            std::uniform_real_distribution<double> inside{LandingMargin, 1.0 - LandingMargin};
            std::uniform_real_distribution<double> direction{-std::numbers::pi, std::numbers::pi};
            const ecosim::Position cell = landings[pick(rng)];
            const double x = cell.x + inside(rng);
            const double y = cell.y + inside(rng);
            animal->Place({x, y}, direction(rng));
        }
    }

    /// @brief La source : ramène sur la prairie la plus proche les animaux qui ne sont plus sur une prairie ; sans aucune prairie, ils meurent.
    void ReachShore(const ecosim::World& world, const std::span<const std::unique_ptr<ecosim::Animal>> animals) {
        for (const auto& animal : animals) {
            if (world.At(animal->CellUnder()).IsAccessible()) continue;
            const ecosim::Point from = animal->Location();
            std::optional<ecosim::Point> shore;
            for (int y = 0; y < world.Height(); ++y) {
                for (int x = 0; x < world.Width(); ++x) {
                    if (!world.At({x, y}).IsAccessible()) continue;
                    // L'endroit de cette case le plus proche de l'animal, sans coller à son bord.
                    const ecosim::Point reached{std::clamp(from.x, x + LandingMargin, x + 1 - LandingMargin),
                                                std::clamp(from.y, y + LandingMargin, y + 1 - LandingMargin)};
                    if (!shore || ecosim::Distance(from, reached) < ecosim::Distance(from, *shore)) shore = reached;
                }
            }
            if (shore) animal->Place(*shore, animal->Heading());
            else animal->Die();
        }
    }
}

namespace ecosim {
    bool Reaches(const GodPower power, const Position target, const Point point) {
        return Distance(CenterOf(target), point) <= RadiusOf(power);
    }

    void StrikeCells(World& world, const GodPower power, const Position target) {
        if (power == GodPower::Manna || power == GodPower::Plague) return;
        const int reach = static_cast<int>(std::ceil(RadiusOf(power)));
        for (int y = target.y - reach; y <= target.y + reach; ++y) {
            for (int x = target.x - reach; x <= target.x + reach; ++x) {
                const Position position{x, y};
                if (!world.IsInside(position) || !Reaches(power, target, CenterOf(position))) continue;
                Cell& cell = world.At(position);
                if (!cell.IsAccessible()) continue;
                if (power == GodPower::Lightning) cell.Scorch();
                if (power == GodPower::Fire) cell.Ignite();
                if (power == GodPower::Rain) {
                    cell.Extinguish();
                    cell.SetVegetation(Cell::MaxVegetation);
                }
                if (power == GodPower::Tornado) cell.SetVegetation(0);
                if (power == GodPower::Spring) {
                    // Une case d'eau neuve, à la même hauteur : ni herbe, ni biome, ni feu.
                    Cell pool{Terrain::Eau};
                    pool.SetElevation(cell.Elevation());
                    cell = pool;
                }
            }
        }
    }

    bool SpreadFire(World& world, const std::uint32_t seed, const int generation) {
        // Les cases qui s'allument sont notées à part : elles ne propagent le feu qu'à la génération suivante.
        std::vector<Position> catching;
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) {
                if (!world.At(Position{x, y}).IsBurning()) continue;
                for (const Position next : world.Neighbors({x, y})) {
                    const Cell& cell = world.At(next);
                    const auto index = static_cast<std::uint64_t>(next.y) * world.Width() + next.x;
                    // Un tirage par couple de cases voisines : deux foyers ont chacun leur chance.
                    // Le côté, et non le rang dans la liste des voisines, qui se décale au bord de la carte.
                    DecisionRng rng{DecisionSeed(seed ^ 0xF12EF12Eu, index, generation, SideOf({x, y}, next))};
                    if (!cell.IsAccessible() || cell.IsBurning() || cell.IsScorched()) continue;
                    if (cell.Vegetation() < FireFuel) continue;
                    std::uniform_int_distribution<int> draw{0, 99};
                    if (draw(rng) < EffectsOf(cell.Zone()).ignitionPercent) catching.push_back(next);
                }
            }
        }
        bool remaining = !catching.empty();
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) {
                Cell& cell = world.At(Position{x, y});
                cell.Cool();
                remaining = remaining || cell.IsBurning() || cell.IsScorched();
            }
        }
        for (const Position position : catching) world.At(position).Ignite();
        return remaining;
    }

    void StrikeAnimals(const World& world, const std::span<const std::unique_ptr<Animal>> animals,
                       const GodPower power, const Position target, const std::uint32_t seed) {
        if (power == GodPower::Tornado) Scatter(world, animals, target, seed);
        if (power == GodPower::Spring) ReachShore(world, animals);
        for (const auto& animal : animals) {
            if (!Reaches(power, target, animal->Location())) continue;
            switch (power) {
                case GodPower::Lightning: animal->Die(); break;
                case GodPower::Rain: animal->Drink(); break;
                case GodPower::Manna: animal->Feast(); break;
                case GodPower::Plague: animal->Infect(SicknessDuration); break;
                case GodPower::Fire:
                case GodPower::Tornado:
                case GodPower::Spring: break;
            }
        }
    }

    bool SpreadPlague(const World& world, const std::span<const std::unique_ptr<Animal>> animals,
                      const std::uint32_t seed, const int generation) {
        const auto index = [&world](const Position cell) {
            return static_cast<std::size_t>(cell.y) * world.Width() + cell.x;
        };
        // Les malades d'avant ce passage, et les animaux qui peuvent l'attraper, rangés par case.
        std::vector<Animal*> carriers;
        std::vector<std::vector<Animal*>> healthy(static_cast<std::size_t>(world.Width()) * world.Height());
        for (const auto& animal : animals) {
            if (!animal->IsAlive()) continue;
            if (animal->IsSick()) carriers.push_back(animal.get());
            else if (animal->CanCatch()) healthy[index(animal->CellUnder())].push_back(animal.get());
        }
        const int reach = static_cast<int>(std::ceil(ContagionRadius));
        std::vector<Animal*> catching;
        for (const Animal* carrier : carriers) {
            const Position at = carrier->CellUnder();
            const std::uint32_t carried = DecisionSeed(seed ^ 0x9E579E57u, carrier->Id(), generation, 0);
            for (int y = at.y - reach; y <= at.y + reach; ++y) {
                for (int x = at.x - reach; x <= at.x + reach; ++x) {
                    if (!world.IsInside({x, y})) continue;
                    for (Animal* other : healthy[index({x, y})]) {
                        if (Distance(carrier->Location(), other->Location()) > ContagionRadius) continue;
                        // Un tirage par couple : chaque malade proche donne sa propre chance.
                        if (Percent(DecisionSeed(carried, other->Id(), generation, 1)) < ContagionPercent) {
                            catching.push_back(other);
                        }
                    }
                }
            }
        }
        bool remaining = !catching.empty();
        for (Animal* carrier : carriers) {
            if (!carrier->AgeSickness()) {
                remaining = true;
            } else if (Percent(DecisionSeed(seed ^ 0xD1E5D1E5u, carrier->Id(), generation, 0))
                       < PlagueMortalityPercent) {
                carrier->Die();
            }
        }
        // Un animal contaminé par deux voisins ne tombe malade qu'une fois.
        for (Animal* animal : catching) animal->Infect(SicknessDuration);
        return remaining;
    }
}
