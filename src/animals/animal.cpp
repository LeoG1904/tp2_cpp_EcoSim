/**
 * @file
 * @brief Implémentation du comportement commun : âge, énergie et déplacement.
 */
module ecosim.animal;

import std;

namespace {
    /// @brief Distance libre exigée devant l'animal, en cases, pour qu'il ne soit pas dessiné dans un mur.
    constexpr double BodyMargin{0.12};

    /// @brief Interdit à un pas en diagonale de passer entre deux cases fermées qui se touchent par un coin.
    /// @return Vrai si le pas est permis.
    bool CanCross(const ecosim::World& world, const ecosim::Point from, const ecosim::Point to) {
        const ecosim::Position a = ecosim::CellAt(from);
        const ecosim::Position b = ecosim::CellAt(to);
        if (a.x == b.x || a.y == b.y) return true;
        const auto open = [&world](const ecosim::Position cell) {
            return world.IsInside(cell) && world.At(cell).IsAccessible();
        };
        return open({a.x, b.y}) || open({b.x, a.y});
    }
}

namespace ecosim {
    std::uint32_t DecisionSeed(const std::uint32_t simulationSeed, const std::uint64_t animal,
                               const int generation, const int tick) {
        // Brassage « splitmix64 » : des entrées voisines donnent des graines sans rapport.
        const auto mix = [](std::uint64_t value) {
            value += 0x9E3779B97F4A7C15ull;
            value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ull;
            value = (value ^ (value >> 27)) * 0x94D049BB133111EBull;
            return value ^ (value >> 31);
        };
        // Chaque entrée est brassée avant d'ajouter la suivante : sinon « partie 1, animal 2 » vaudrait « partie 2, animal 1 ».
        std::uint64_t value = mix(simulationSeed);
        for (const std::uint64_t part : {animal, static_cast<std::uint64_t>(generation),
                                         static_cast<std::uint64_t>(tick)}) {
            value = mix(value + part);
        }
        return static_cast<std::uint32_t>(value);
    }

    Genes RandomFounderGenes(std::mt19937& rng) {
        std::uniform_int_distribution<int> value{Genes::Normal - Genes::FounderSpread,
                                                 Genes::Normal + Genes::FounderSpread};
        Genes genes;
        genes.speed = value(rng);
        genes.vision = value(rng);
        genes.size = value(rng);
        return genes;
    }

    Genes InheritGenes(const Genes& mother, const Genes& father, std::mt19937& rng) {
        std::bernoulli_distribution fromMother{0.5};
        std::uniform_int_distribution<int> mutation{-Genes::MutationStep, Genes::MutationStep};
        const auto pick = [&](const int hers, const int his) {
            // Un gène entier vient d'un parent : la moyenne des deux effacerait vite les différences.
            const int inherited = fromMother(rng) ? hers : his;
            return std::clamp(inherited + mutation(rng), Genes::Minimum, Genes::Maximum);
        };
        Genes child;
        child.speed = pick(mother.speed, father.speed);
        child.vision = pick(mother.vision, father.vision);
        child.size = pick(mother.size, father.size);
        return child;
    }

    const Genes& Animal::Genome() const noexcept { return genes; }

    void Animal::SetGenome(const Genes& value) {
        const auto bounded = [](const int gene) { return std::clamp(gene, Genes::Minimum, Genes::Maximum); };
        genes = {bounded(value.speed), bounded(value.vision), bounded(value.size)};
        energy = std::min(energy, EnergyCapacity());
    }

    int Animal::EnergyCapacity() const noexcept { return MaxEnergy * genes.size / Genes::Normal; }
    double Animal::BodyRadius() const noexcept { return traits.bodyRadius * genes.size / Genes::Normal; }
    int Animal::ReproductionEnergy() const noexcept { return traits.reproductionEnergy * genes.size / Genes::Normal; }
    int Animal::UpkeepPercent() const {
        return Genes::Normal + (genes.speed - Genes::Normal) + (genes.vision - Genes::Normal) / 2
               + (genes.size - Genes::Normal);
    }
    double Animal::Seen(const double distance) const noexcept { return distance * genes.vision / Genes::Normal; }

    Animal::Animal(const std::uint64_t id, const Position cell, const int energy,
                   const SpeciesTraits& traits, const AnimalOptions& options)
        : id{id}, sex{id % 2 == 1 ? Sex::Female : Sex::Male}, location{CenterOf(cell)},
          // Des directions de départ différentes sans consommer de hasard.
          heading{std::remainder(static_cast<double>(id) * 2.399963, 2.0 * std::numbers::pi)},
          energy{energy}, traits{traits}, options{options} {
        if (energy <= 0 || energy > MaxEnergy) {
            throw std::invalid_argument{"L'énergie initiale doit être entre 1 et 100"};
        }
        path.fill(location);
    }

    std::uint64_t Animal::Id() const noexcept { return id; }
    std::optional<std::uint64_t> Animal::ParentId() const noexcept { return parentId; }
    Sex Animal::Gender() const noexcept { return sex; }
    void Animal::SetGender(const Sex value) { sex = value; }
    Animal* Animal::Partner() const noexcept { return partner; }
    Point Animal::Location() const noexcept { return location; }
    Position Animal::CellUnder() const { return CellAt(location); }
    double Animal::Heading() const noexcept { return heading; }
    const Path& Animal::Trajectory() const noexcept { return path; }
    int Animal::Age() const noexcept { return age; }
    int Animal::Energy() const noexcept { return energy; }
    int Animal::Hydration() const noexcept { return hydration; }
    bool Animal::IsThirsty() const noexcept { return hydration <= ThirstThreshold; }
    void Animal::Drink() { hydration = MaxHydration; }
    void Animal::LoseWater(const int percent) { hydration = std::max(0, hydration - traits.waterLoss * percent / 100); }
    const SpeciesTraits& Animal::Characteristics() const noexcept { return traits; }
    const AnimalOptions& Animal::Options() const noexcept { return options; }
    bool Animal::IsAlive() const noexcept { return energy > 0 && hydration > 0 && age < traits.maxAge; }

    void Animal::Place(const Point point, const double direction) {
        location = point;
        heading = direction;
        path.fill(location);
    }

    void Animal::StartPath() {
        path.fill(location);
        // Une nouvelle génération commence sans couple.
        partner = nullptr;
    }

    void Animal::Advance(const World& world, const Steering steering, const int tick) {
        const double turn = std::remainder(steering.heading - heading, 2.0 * std::numbers::pi);
        heading += std::clamp(turn, -MaxTurnPerTick, MaxTurnPerTick);
        // La forêt et le marais ralentissent celui qui s'y trouve.
        const double ground = EffectsOf(world.At(CellAt(location)).Zone()).pacePercent / 100.0;
        const double length = traits.speed / 100.0 * genes.speed / Genes::Normal / TicksPerGeneration
                            * std::clamp(steering.pace, 0.0, 1.0) * ground;
        if (length > 0.0) {
            // Devant un obstacle, on essaie des directions de plus en plus écartées.
            constexpr std::array<double, 10> detours{0.0, 0.6, -0.6, 1.2, -1.2, 1.9, -1.9, 2.6, -2.6,
                                                     std::numbers::pi};
            for (const double detour : detours) {
                const double angle = heading + detour;
                // Près d'un palier plus haut dans cette direction, l'animal grimpe et ralentit.
                const Point slope{location.x + std::cos(angle) * ClimbReach,
                                  location.y + std::sin(angle) * ClimbReach};
                const bool climbing = world.IsWalkable(slope)
                    && world.At(CellAt(slope)).Elevation()
                           > world.At(CellAt(location)).Elevation();
                const double step = climbing ? length * ClimbPace : length;
                const Point next{location.x + std::cos(angle) * step,
                                 location.y + std::sin(angle) * step};
                const Point ahead{next.x + std::cos(angle) * BodyMargin,
                                  next.y + std::sin(angle) * BodyMargin};
                if (!world.IsWalkable(next) || !world.IsWalkable(ahead)
                    || !CanCross(world, location, next)) {
                    continue;
                }
                location = next;
                heading = angle;
                break;
            }
        }
        FollowPath(tick);
    }

    void Animal::Push(const World& world, const Point offset, const int tick) {
        // Le déplacement entier d'abord, puis chacun des deux axes seul.
        const std::array<Point, 3> attempts{offset, Point{offset.x, 0.0}, Point{0.0, offset.y}};
        for (const Point attempt : attempts) {
            const double length = std::hypot(attempt.x, attempt.y);
            if (length < 1e-12) continue;
            const Point next{location.x + attempt.x, location.y + attempt.y};
            const Point ahead{next.x + attempt.x / length * BodyMargin,
                              next.y + attempt.y / length * BodyMargin};
            if (!world.IsWalkable(next) || !world.IsWalkable(ahead) || !CanCross(world, location, next)) {
                continue;
            }
            location = next;
            break;
        }
        FollowPath(tick);
    }

    void Animal::FollowPath(const int tick) {
        // Le reste du trajet suit la position atteinte.
        for (std::size_t i = static_cast<std::size_t>(tick) + 1; i < path.size(); ++i) path[i] = location;
    }

    void Animal::SpendGeneration() {
        ++age;
        energyDebt += traits.energyLoss * UpkeepPercent();
        energy = std::max(0, energy - energyDebt / 100);
        energyDebt %= 100;
        if (restLeft > 0) --restLeft;
    }
    void Animal::Die() { energy = 0; }

    void Animal::Feast() {
        energy = EnergyCapacity();
        restLeft = 0;
    }

    bool Animal::IsSick() const noexcept { return sickness > 0; }

    bool Animal::CanCatch() const noexcept { return IsAlive() && sickness == 0 && !immune; }

    void Animal::Infect(const int generations) {
        if (CanCatch()) sickness = std::max(0, generations);
    }

    bool Animal::AgeSickness() {
        if (sickness == 0 || --sickness > 0) return false;
        immune = true;
        return true;
    }

    bool Animal::CanReproduce() const {
        return IsAlive() && !IsThirsty() && age >= AdultAge && restLeft == 0
               && energy >= ReproductionEnergy();
    }

    bool Animal::CanBreedWith(const Animal& other) const {
        return Kind() == other.Kind() && sex != other.sex && CanReproduce() && other.CanReproduce();
    }

    void Animal::PairWith(Animal& other) {
        partner = &other;
        other.partner = this;
    }

    void Animal::PayReproductionCost() {
        energy = std::max(0, energy - ReproductionCost);
        restLeft = traits.breedingRest;
    }
    void Animal::ReceiveMeal(const int amount) { energy = std::min(EnergyCapacity(), energy + amount); }

    bool Animal::IsPrey() const { return false; }
    bool Animal::Eats(AnimalKind) const { return false; }
    void Animal::BeginGeneration(std::mt19937&) {}

    double Animal::HeadingTo(const Point from, const Point to) {
        return std::atan2(to.y - from.y, to.x - from.x);
    }

    std::optional<Steering> Animal::SeekWater(const Habitat& habitat) const {
        if (!IsThirsty()) return std::nullopt;
        const std::optional<Point> next = habitat.TowardWater(location);
        if (!next) return std::nullopt;
        return Steering{HeadingTo(location, *next), 0.8};
    }

    std::optional<Steering> Animal::SeekMate(const Habitat& habitat) const {
        if (partner || !CanReproduce()) return std::nullopt;
        const std::optional<Point> mate = habitat.NearestMate(*this, location, Seen(MateSight));
        if (!mate) return std::nullopt;
        return Steering{HeadingTo(location, *mate), 0.8};
    }

    double Animal::Jitter(DecisionRng& rng, const double spread) {
        std::uniform_real_distribution<double> angle{-spread, spread};
        return angle(rng);
    }

    std::unique_ptr<Animal> Animal::CreateOffspring(const std::uint64_t childId,
                                                    const Sex childSex) const {
        auto child = MakeOffspring(childId);
        child->parentId = id;
        child->hydration = NewbornHydration;
        child->sex = childSex;
        // Le nouveau-né apparaît auprès de sa mère ; ceux d'une portée partent de côtés différents.
        const double spread = 2.4 + static_cast<double>(childId % 8) * 0.8;
        child->Place(location, std::remainder(heading + spread, 2.0 * std::numbers::pi));
        return child;
    }
}
