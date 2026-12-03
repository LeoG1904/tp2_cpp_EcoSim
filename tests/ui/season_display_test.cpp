#include <catch2/catch_all.hpp>

import std;
import ecosim.scene3d;
import ecosim.species_style;
import ecosim.settings_form;
import ecosim.controller;
import ecosim.layout;

using namespace ecosim;

TEST_CASE("Chaque saison a son nom et sa couleur ; sans saisons, rien ne change", "[season][style]") {
    constexpr Color grass{80, 180, 70};
    const Color none = SeasonTint(grass, std::nullopt);
    REQUIRE((none.red == grass.red && none.green == grass.green && none.blue == grass.blue));
    const Color autumn = SeasonTint(grass, Season::Autumn);
    const Color winter = SeasonTint(grass, Season::Winter);
    // L'automne roussit, l'hiver blanchit.
    REQUIRE(autumn.red > grass.red);
    REQUIRE(autumn.green < grass.green);
    REQUIRE(winter.red > autumn.red);
    REQUIRE(winter.blue > autumn.blue);
    REQUIRE(SeasonName(Season::Spring) == "Printemps");
    REQUIRE(SeasonName(Season::Summer) == "Été");
    REQUIRE(SeasonName(Season::Autumn) == "Automne");
    REQUIRE(SeasonName(Season::Winter) == "Hiver");
    REQUIRE(SeasonButtonLabel(0) == "Saisons : coupées");
    REQUIRE(SeasonButtonLabel(25) == "Saisons : 25 générations");
}

TEST_CASE("Le bouton des saisons passe d'une durée à la suivante, puis les coupe", "[season][controller]") {
    UiController controller{1920, 1080, 40};
    SimulationSettings settings = DefaultSettings(48, 27);
    RawInput click;
    click.click = PointerPosition{SeasonButton(1920).x + 1, SeasonButton(1920).y + 1};
    settings.seasonLength = 0;
    for (const int expected : {10, 25, 50, 0, 10}) {
        controller.Handle(click, true, false, settings);
        REQUIRE(settings.seasonLength == expected);
    }
    // Une durée qui n'est pas proposée revient au début de la liste.
    settings.seasonLength = 7;
    controller.Handle(click, true, false, settings);
    REQUIRE(settings.seasonLength == 0);
}

TEST_CASE("L'accueil dit ce que fait chaque saison", "[season][style]") {
    REQUIRE(SeasonGrowthLabel(Season::Spring) == "Repousse de l'herbe : 200 %");
    REQUIRE(SeasonGrowthLabel(Season::Winter) == "Repousse de l'herbe : aucune");
    REQUIRE(SeasonBirthLabel(Season::Autumn) == "Chance de naissance : 90 %");
    REQUIRE(SeasonSummary(0).starts_with("Coupées"));
    REQUIRE(SeasonSummary(25).starts_with("25 générations par saison"));
    for (const Season first : Seasons) {
        for (const Season second : Seasons) {
            const Color a = SeasonBandColor(first);
            const Color b = SeasonBandColor(second);
            REQUIRE((a.red == b.red && a.green == b.green && a.blue == b.blue) == (first == second));
        }
    }
}

TEST_CASE("L'encadré des saisons tient entre les réglages des espèces et les préréglages", "[season][layout]") {
    // La place de l'encadré suppose que les espèces n'ont pas plus de lignes que prévu.
    std::array<int, SettingColumns> rows{};
    for (const SettingField& field : SettingFields()) ++rows.at(field.column);
    for (int column = 1; column < SettingColumns; ++column) {
        REQUIRE(rows.at(static_cast<std::size_t>(column)) <= SpeciesSettingRows);
    }
    for (const auto& [width, height] : {std::pair{1366, 768}, std::pair{1920, 1080}}) {
        const UiRect panel = SeasonPanel(width, height);
        const UiRect lastValue = ValueBox(width, height, 1, SpeciesSettingRows - 1);
        REQUIRE(panel.y > lastValue.y + lastValue.height);
        REQUIRE(panel.y + panel.height < PresetButton(width, height, 0).y);
        REQUIRE(panel.x > ValueBox(width, height, 0, 0).x + ValueBox(width, height, 0, 0).width);
        REQUIRE(panel.x + panel.width <= width);
        // Assez haut pour le titre, la phrase et les trois lignes d'une carte.
        REQUIRE(panel.height >= 160);
    }
}

TEST_CASE("La saison change les couleurs de la scène 3D, pas ses formes", "[season][scene3d]") {
    World world{6, 4};
    for (int x = 0; x < 6; ++x) world.At({x, 1}).SetVegetation(60);
    const auto summer = BuildScene(world, {}, 1.0, OrbitCamera{6, 4}, {1280, 720}, std::nullopt, nullptr, Season::Summer);
    const auto winter = BuildScene(world, {}, 1.0, OrbitCamera{6, 4}, {1280, 720}, std::nullopt, nullptr, Season::Winter);
    REQUIRE(summer.size() == winter.size());
    int changed = 0;
    for (std::size_t i = 0; i < summer.size(); ++i) {
        REQUIRE(summer[i].pointCount == winter[i].pointCount);
        for (std::size_t k = 0; k < summer[i].pointCount; ++k) {
            REQUIRE(summer[i].points[k].x == winter[i].points[k].x);
            REQUIRE(summer[i].points[k].y == winter[i].points[k].y);
        }
        changed += summer[i].color.blue != winter[i].color.blue;
    }
    // Toutes les prairies et leurs touffes sont enneigées.
    REQUIRE(changed >= 24);
}
