#include <catch2/catch_all.hpp>

import std;
import ecosim.flat_scene;
import ecosim.animation;

using namespace ecosim;

namespace {
    constexpr Viewport Screen{640, 480};

    /// Un animal de l'espece, du sexe et de l'age donnes, au milieu d'une petite carte.
    std::vector<AnimalSnapshot> Placed(const AnimalKind kind, const Sex sex, const int age) {
        Simulation simulation{World{8, 6}, std::mt19937{1}};
        simulation.AddAnimal(kind, {3, 2});
        std::vector<AnimalSnapshot> animals = simulation.Snapshot().animals;
        animals[0].sex = sex;
        animals[0].age = age;
        return animals;
    }

    std::ptrdiff_t Count(const std::vector<FlatShape>& shapes, const ShapeKind kind) {
        return std::ranges::count(shapes, kind, &FlatShape::kind);
    }
}

TEST_CASE("Un cerf adulte a un corps, une tete et quatre traits de bois", "[flat_scene]") {
    const FlatView view{8, 6, Screen};
    const auto shapes = BuildFlatShapes(Placed(AnimalKind::Deer, Sex::Male, 10), 0.5, view, Screen);
    REQUIRE(Count(shapes, ShapeKind::Disc) == 2);
    REQUIRE(Count(shapes, ShapeKind::Stroke) == 4);
    // La biche n'a ni bois ni detail.
    const auto doe = BuildFlatShapes(Placed(AnimalKind::Deer, Sex::Female, 10), 0.5, view, Screen);
    REQUIRE(Count(doe, ShapeKind::Disc) == 2);
    REQUIRE(Count(doe, ShapeKind::Stroke) == 0);
}

TEST_CASE("Un faon a trois taches sur le dos", "[flat_scene]") {
    const FlatView view{8, 6, Screen};
    const auto shapes = BuildFlatShapes(Placed(AnimalKind::Deer, Sex::Female, 1), 0.5, view, Screen);
    REQUIRE(Count(shapes, ShapeKind::Disc) == 5);
    REQUIRE(Count(shapes, ShapeKind::Stroke) == 0);
}

TEST_CASE("Le corps est centre sur l'animal, avec le rayon de son espece", "[flat_scene]") {
    const FlatView view{8, 6, Screen};
    const auto animals = Placed(AnimalKind::Rabbit, Sex::Female, 10);
    const auto shapes = BuildFlatShapes(animals, 0.5, view, Screen);
    const Point point = PathPoint(animals[0].path, 0.5);
    // Le corps est le premier disque d'une lapine adulte : ses oreilles sont des traits, dessinees apres.
    REQUIRE(shapes.front().kind == ShapeKind::Disc);
    REQUIRE(shapes.front().x == std::lround(view.ScreenX(point.x)));
    REQUIRE(shapes.front().y == std::lround(view.ScreenY(point.y)));
    const double radius = view.CellSize() * SpeciesOf(AnimalKind::Rabbit).bodyRadius * SizeScale(animals[0].genes);
    REQUIRE(shapes.front().size == std::max(1L, std::lround(radius)));
    REQUIRE(Count(shapes, ShapeKind::Stroke) == 2);
}

TEST_CASE("Vu de tres loin, un animal est un carre de deux pixels", "[flat_scene]") {
    const FlatView far{500, 500, {320, 240}};
    Simulation simulation{World{500, 500}, std::mt19937{1}};
    simulation.AddAnimal(AnimalKind::Deer, {250, 250});
    const auto shapes = BuildFlatShapes(simulation.Snapshot().animals, 0.5, far, {320, 240});
    REQUIRE(shapes.size() == 1);
    REQUIRE(shapes[0].kind == ShapeKind::Dot);
    REQUIRE(shapes[0].size == 2);
}

TEST_CASE("Un animal hors de l'ecran n'est pas dessine", "[flat_scene]") {
    const FlatView view{8, 6, Screen};
    auto animals = Placed(AnimalKind::Fox, Sex::Female, 10);
    animals[0].path.fill({-50.0, 2.0});
    REQUIRE(BuildFlatShapes(animals, 0.5, view, Screen).empty());
}

TEST_CASE("Les chasseurs sont dessines apres les proies, quel que soit l'ordre des animaux", "[flat_scene]") {
    const FlatView view{8, 6, Screen};
    Simulation simulation{World{8, 6}, std::mt19937{1}};
    simulation.AddAnimal(AnimalKind::Wolf, {3, 2});
    simulation.AddAnimal(AnimalKind::Deer, {5, 3});
    std::vector<AnimalSnapshot> animals = simulation.Snapshot().animals;
    for (AnimalSnapshot& animal : animals) {
        animal.sex = Sex::Female;
        animal.age = 10;
    }
    const auto shapes = BuildFlatShapes(animals, 0.5, view, Screen);
    // Le loup est le premier animal de la liste, mais le cerf est dessine en premier.
    REQUIRE(animals[0].kind == AnimalKind::Wolf);
    const Color deerBody = LookOf(AnimalKind::Deer, Sex::Female, 10).body;
    REQUIRE(shapes.front().color.red == deerBody.red);
    REQUIRE(shapes.front().color.green == deerBody.green);
    // La louve finit par le museau clair de son sexe.
    const Color muzzle = LookOf(AnimalKind::Wolf, Sex::Female, 10).accent;
    REQUIRE(shapes.back().color.red == muzzle.red);
    REQUIRE(shapes.back().color.blue == muzzle.blue);
}
