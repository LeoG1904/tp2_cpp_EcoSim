#include <catch2/catch_all.hpp>

import std;
import ecosim.animation;

using namespace ecosim;

namespace {
    /// Un trajet en ligne droite d'un point à un autre.
    Path Line(const Point from, const Point to) {
        Path path;
        for (std::size_t i = 0; i < path.size(); ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(path.size() - 1);
            path[i] = {from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t};
        }
        return path;
    }
}

TEST_CASE("Un nouveau-né prend le trajet d'origine de son parent, même si ce parent est aussi un nouveau-né",
          "[animation]") {
    const Path grandTrip = Line({0.5, 0.5}, {1.5, 0.5});
    const Path motherTrip = Line({2.5, 0.5}, {2.5, 1.5});
    const Path still = Line({1.5, 0.5}, {1.5, 0.5});
    std::vector<AnimalSnapshot> animals{
        {1, {1, 0}, AnimalKind::Deer, 9, 50, grandTrip, std::nullopt},
        // Une mère nouveau-née elle-même : son trajet d'origine est celui que ses petits doivent suivre.
        {2, {1, 0}, AnimalKind::Deer, 0, 30, motherTrip, 1},
        {3, {1, 0}, AnimalKind::Deer, 0, 30, still, 2},
        {4, {1, 0}, AnimalKind::Deer, 0, 30, still, 2},
        // Un parent inconnu : le trajet ne change pas.
        {5, {1, 0}, AnimalKind::Deer, 0, 30, still, 99},
        // Un adulte garde le sien, même s'il a un parent.
        {6, {1, 0}, AnimalKind::Deer, 3, 30, still, 1},
    };

    AttachNewbornsToParents(animals);

    REQUIRE(animals[0].path == grandTrip);
    REQUIRE(animals[1].path == grandTrip);
    REQUIRE(animals[2].path == motherTrip);
    REQUIRE(animals[3].path == motherTrip);
    REQUIRE(animals[4].path == still);
    REQUIRE(animals[5].path == still);
}

TEST_CASE("Sans nouveau-né, rien ne change", "[animation]") {
    const Path trip = Line({0.5, 0.5}, {1.5, 0.5});
    std::vector<AnimalSnapshot> animals{{1, {1, 0}, AnimalKind::Deer, 9, 50, trip, std::nullopt},
                                        {2, {1, 0}, AnimalKind::Deer, 4, 50, trip, 1}};
    AttachNewbornsToParents(animals);
    REQUIRE(animals[0].path == trip);
    REQUIRE(animals[1].path == trip);
    std::vector<AnimalSnapshot> none;
    AttachNewbornsToParents(none);
    REQUIRE(none.empty());
}
