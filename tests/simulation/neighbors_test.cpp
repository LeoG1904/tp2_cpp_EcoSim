#include <catch2/catch_all.hpp>

import std;
import ecosim.simulation;
import ecosim.grid_habitat;
import ecosim.rabbit;
import ecosim.wolf;

using namespace ecosim;

namespace {
    // Une liste de points dans un ordre fixe, pour comparer deux resultats.
    std::vector<std::pair<double, double>> Sorted(const std::vector<Point>& points) {
        std::vector<std::pair<double, double>> result;
        for (const Point point : points) result.emplace_back(point.x, point.y);
        std::ranges::sort(result);
        return result;
    }
}

TEST_CASE("La recherche des voisins donne les memes animaux qu'une recherche complete", "[neighbors]") {
    World world{14, 11};
    std::mt19937 rng{5};
    std::uniform_real_distribution<double> x{0.0, 13.999};
    std::uniform_real_distribution<double> y{0.0, 10.999};
    std::vector<std::unique_ptr<Animal>> animals;
    std::vector<Animal*> wolves;
    for (int i = 0; i < 300; ++i) {
        animals.push_back(std::make_unique<Wolf>(i + 1, Position{0, 0}, 50));
        // Un sur cinq sur un coin ou un bord de case, les autres n'importe ou.
        Point point{x(rng), y(rng)};
        if (i % 5 == 0) point = {std::floor(point.x), i % 10 == 0 ? std::floor(point.y) : point.y};
        animals.back()->Place(point, 0.0);
        wolves.push_back(animals.back().get());
    }
    animals.push_back(std::make_unique<Rabbit>(1000, Position{0, 0}, 50));
    const Animal& rabbit = *animals.back();
    SimulationStats stats;
    const GridHabitat habitat{world, animals, stats};

    std::uniform_real_distribution<double> reach{0.0, 7.0};
    std::uniform_int_distribution<std::size_t> pick{0, wolves.size() - 1};
    for (int query = 0; query < 4000; ++query) {
        const Point from{x(rng), y(rng)};
        // Une fois sur deux, un loup est exactement a la limite du rayon.
        const double radius = query % 2 == 0 ? Distance(from, wolves[pick(rng)]->GetLocation()) : reach(rng);
        std::vector<Point> threats;
        std::vector<Point> mates;
        for (const Animal* wolf : wolves) {
            if (Distance(from, wolf->GetLocation()) > radius) continue;
            threats.push_back(wolf->GetLocation());
            // Un loup ne se compte pas parmi ses congeneres.
            if (wolf != wolves.front()) mates.push_back(wolf->GetLocation());
        }
        CAPTURE(query, from.x, from.y, radius);
        REQUIRE(Sorted(habitat.ThreatsNear(rabbit, from, radius)) == Sorted(threats));
        REQUIRE(Sorted(habitat.MatesNear(*wolves.front(), from, radius)) == Sorted(mates));
        const bool rabbitSeen = Distance(from, rabbit.GetLocation()) <= radius;
        REQUIRE(habitat.NearestPrey(*wolves.front(), from, radius).has_value() == rabbitSeen);
    }
}
