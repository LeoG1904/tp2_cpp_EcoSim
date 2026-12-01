#include <catch2/catch_all.hpp>

import std;
import ecosim.simulation;
import ecosim.species_style;

using namespace ecosim;

TEST_CASE("L'herbe de la vue 2D est arrondie au palier le plus proche", "[grass_shade]") {
    REQUIRE(ShownVegetation(0) == 0);
    REQUIRE(ShownVegetation(4) == 0);
    REQUIRE(ShownVegetation(5) == 10);
    REQUIRE(ShownVegetation(14) == 10);
    REQUIRE(ShownVegetation(Cell::MaxVegetation) == Cell::MaxVegetation);

    std::set<int> shades;
    int changes = 0;
    for (int vegetation = 0; vegetation <= Cell::MaxVegetation; ++vegetation) {
        const int shown = ShownVegetation(vegetation);
        CAPTURE(vegetation);
        REQUIRE(std::abs(shown - vegetation) <= Cell::MaxVegetation / GrassShades / 2);
        shades.insert(shown);
        if (vegetation > 0 && shown != ShownVegetation(vegetation - 1)) {
            // La couleur ne recule jamais quand l'herbe pousse.
            REQUIRE(shown > ShownVegetation(vegetation - 1));
            ++changes;
        }
    }
    REQUIRE(shades.size() == GrassShades + 1);
    // Une herbe qui pousse d'un point a la fois ne change de couleur qu'une fois par palier.
    REQUIRE(changes == GrassShades);
}
