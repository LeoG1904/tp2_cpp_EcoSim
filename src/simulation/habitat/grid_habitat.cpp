/**
 * @file
 * @brief Rangement des animaux par case, recherche des voisins, captures et partage.
 */
module ecosim.grid_habitat;

import std;
import ecosim.wolf;

namespace ecosim {
    GridHabitat::GridHabitat(World& world, const std::span<const std::unique_ptr<Animal>> animals,
                             SimulationStats& stats, const WaterRoutes* water)
        : world{world}, stats{stats}, water{water},
          buckets(static_cast<std::size_t>(world.Width()) * world.Height()) {
        for (const auto& animal : animals) {
            if (animal->IsAlive()) buckets[Index(animal->CellUnder())].push_back(animal.get());
        }
    }

    std::optional<Point> GridHabitat::TowardWater(const Point from) const {
        if (!water) return std::nullopt;
        return water->NextStep(CellAt(from));
    }

    void GridHabitat::Moved(Animal& animal, const Position from) {
        if (animal.CellUnder() == from) return;
        std::erase(buckets[Index(from)], &animal);
        buckets[Index(animal.CellUnder())].push_back(&animal);
    }

    Point GridHabitat::PushOn(const Animal& animal) const {
        const Point here = animal.Location();
        const double radius = animal.BodyRadius();
        Point push{0.0, 0.0};
        ForEachNear(here, radius + MaxBodyRadius + 2.0 * ContactMargin, [&](const Animal& other, const double distance) {
            if (&other == &animal) return;
            const double otherRadius = other.BodyRadius();
            // La zone de contact écarte les corps un peu plus que nécessaire, sauf un chasseur et sa proie.
            const bool hunting = animal.Eats(other.Kind()) || other.Eats(animal.Kind());
            const double overlap = radius + otherRadius + (hunting ? 0.0 : 2.0 * ContactMargin) - distance;
            if (overlap <= 0.0) return;
            // Chacun recule d'autant plus que l'autre est gros, selon les surfaces des deux corps.
            const double share = otherRadius * otherRadius
                                 / (radius * radius + otherRadius * otherRadius);
            double awayX = here.x - other.Location().x;
            double awayY = here.y - other.Location().y;
            if (distance < 1e-9) {
                // Exactement superposés, comme un nouveau-né : les identifiants choisissent un axe,
                // sans tirage au sort, et les deux partent en sens opposés.
                const std::uint64_t first = std::min(animal.Id(), other.Id());
                const double angle = static_cast<double>(first) * 2.399963;
                const double side = animal.Id() == first ? 1.0 : -1.0;
                awayX = side * std::cos(angle);
                awayY = side * std::sin(angle);
            } else {
                awayX /= distance;
                awayY /= distance;
            }
            push.x += awayX * overlap * share;
            push.y += awayY * overlap * share;
        });
        const double length = std::hypot(push.x, push.y);
        if (length > MaxPushPerSeparation) {
            push.x *= MaxPushPerSeparation / length;
            push.y *= MaxPushPerSeparation / length;
        }
        return push;
    }

    std::size_t GridHabitat::Separate(const int tick, WorkerPool* workers) {
        // La liste suit les cases : les poussées seront appliquées dans cet ordre, quel que soit le worker qui finit en premier.
        std::vector<Animal*> alive;
        for (const std::vector<Animal*>& bucket : buckets) {
            for (Animal* animal : bucket) {
                if (animal->IsAlive()) alive.push_back(animal);
            }
        }
        // Personne ne bouge pendant ce calcul : chaque paquet lit tout le monde et n'écrit que ses poussées.
        std::vector<Point> pushes(alive.size());
        const std::size_t solicited = RunInPackets(workers, alive.size(),
            [this, &alive, &pushes](const std::size_t first, const std::size_t last) {
                for (std::size_t i = first; i < last; ++i) pushes[i] = PushOn(*alive[i]);
            });
        for (std::size_t i = 0; i < alive.size(); ++i) {
            if (pushes[i].x == 0.0 && pushes[i].y == 0.0) continue;
            const Position before = alive[i]->CellUnder();
            alive[i]->Push(world, pushes[i], tick);
            Moved(*alive[i], before);
        }
        return solicited;
    }

    World& GridHabitat::Map() { return world; }
    const World& GridHabitat::Map() const noexcept { return world; }

    std::size_t GridHabitat::Index(const Position position) const {
        return static_cast<std::size_t>(position.y) * world.Width()
             + static_cast<std::size_t>(position.x);
    }

    // Seules les cases touchées par le rayon sont parcourues.
    template <typename Visit>
    void GridHabitat::ForEachNear(const Point from, const double radius, const Visit& visit) const {
        const Position low = CellAt({from.x - radius, from.y - radius});
        const Position high = CellAt({from.x + radius, from.y + radius});
        for (int y = std::max(0, low.y); y <= std::min(world.Height() - 1, high.y); ++y) {
            for (int x = std::max(0, low.x); x <= std::min(world.Width() - 1, high.x); ++x) {
                for (Animal* animal : buckets[Index({x, y})]) {
                    if (!animal->IsAlive()) continue;
                    const double distance = Distance(from, animal->Location());
                    if (distance <= radius) visit(*animal, distance);
                }
            }
        }
    }

    Animal* GridHabitat::ClosestPrey(const Animal& hunter, const Point from,
                                     const double radius, const bool bySight) const {
        Animal* closest = nullptr;
        double best = std::numeric_limits<double>::infinity();
        ForEachNear(from, radius, [&](Animal& other, const double distance) {
            // En forêt, une proie ne se voit que de près ; la capture, elle, se joue au contact.
            if (bySight && distance > radius * EffectsOf(world.At(other.CellUnder()).Zone()).visibilityPercent / 100.0) {
                return;
            }
            if (hunter.Eats(other.Kind()) && distance < best) {
                closest = &other;
                best = distance;
            }
        });
        return closest;
    }

    std::optional<Point> GridHabitat::NearestPrey(const Animal& hunter, const Point from,
                                                  const double radius) const {
        const Animal* prey = ClosestPrey(hunter, from, radius, true);
        if (!prey) return std::nullopt;
        return prey->Location();
    }

    std::vector<Point> GridHabitat::ThreatsNear(const Animal& prey, const Point from,
                                                const double radius) const {
        std::vector<Point> result;
        ForEachNear(from, radius, [&](Animal& other, double) {
            if (other.Eats(prey.Kind())) result.push_back(other.Location());
        });
        return result;
    }

    std::vector<Point> GridHabitat::MatesNear(const Animal& animal, const Point from,
                                              const double radius) const {
        std::vector<Point> result;
        ForEachNear(from, radius, [&](Animal& other, double) {
            if (&other != &animal && other.Kind() == animal.Kind()) {
                result.push_back(other.Location());
            }
        });
        return result;
    }

    Animal* GridHabitat::ClosestMate(const Animal& seeker, const Point from,
                                     const double radius) const {
        Animal* closest = nullptr;
        double best = std::numeric_limits<double>::infinity();
        ForEachNear(from, radius, [&](Animal& other, const double distance) {
            if (distance < best && !other.Partner() && seeker.CanBreedWith(other)) {
                closest = &other;
                best = distance;
            }
        });
        return closest;
    }

    std::optional<Point> GridHabitat::NearestMate(const Animal& seeker, const Point from,
                                                  const double radius) const {
        const Animal* mate = ClosestMate(seeker, from, radius);
        if (!mate) return std::nullopt;
        return mate->Location();
    }

    void GridHabitat::FormCouples() {
        for (const std::vector<Animal*>& bucket : buckets) {
            for (Animal* female : bucket) {
                if (female->Gender() != Sex::Female || female->Partner() || !female->CanReproduce()) {
                    continue;
                }
                if (Animal* male = ClosestMate(*female, female->Location(), Animal::MatingDistance)) {
                    female->PairWith(*male);
                }
            }
        }
    }

    std::optional<int> GridHabitat::CatchPrey(const Animal& hunter, const Point from,
                                              const double reach) {
        Animal* prey = ClosestPrey(hunter, from, reach, false);
        if (!prey) return std::nullopt;
        prey->Die();
        stats.RecordDeath(prey->Kind(), DeathCause::Predation);
        // Une grande proie offre un plus gros repas.
        return prey->Characteristics().mealPercent * prey->Genome().size / Genes::Normal;
    }

    int GridHabitat::ShareMeal(const Animal& hunter, const int energy) {
        std::vector<Animal*> mates;
        ForEachNear(hunter.Location(), Wolf::SharingDistance, [&](Animal& other, double) {
            if (&other != &hunter && other.Kind() == hunter.Kind()) mates.push_back(&other);
        });
        const int share = energy / (static_cast<int>(mates.size()) + 1);
        for (Animal* mate : mates) mate->ReceiveMeal(share);
        return energy - share * static_cast<int>(mates.size());
    }
}
