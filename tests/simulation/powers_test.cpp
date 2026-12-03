#include <catch2/catch_all.hpp>

import std;
import ecosim.simulation;

using namespace ecosim;

namespace {
    /// Une carte de prairies, toutes avec la même herbe.
    World Field(const int width, const int height, const int grass = 50, const Biome zone = Biome::Meadow) {
        World world{width, height};
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                world.At({x, y}).SetVegetation(grass);
                world.At({x, y}).SetZone(zone);
            }
        }
        return world;
    }

    /// Une simulation sans génétique : la réserve d'énergie vaut exactement 100.
    Simulation Make(World world) {
        SimulationSettings settings;
        settings.geneticsEnabled = false;
        return Simulation{std::move(world), std::mt19937{1}, settings};
    }

    /// Nombre de cases en feu.
    int Burning(const World& world) {
        int count = 0;
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) count += world.At(Position{x, y}).IsBurning();
        }
        return count;
    }
}

TEST_CASE("La foudre tue autour de la case et grille son herbe", "[powers]") {
    World world = Field(9, 3);
    world.At({3, 0}) = Cell{Terrain::Eau};
    Simulation simulation = Make(std::move(world));
    simulation.AddAnimal(AnimalKind::Wolf, {2, 1});
    simulation.AddAnimal(AnimalKind::Deer, {3, 2});
    simulation.AddAnimal(AnimalKind::Rabbit, {5, 1});
    simulation.Invoke(GodPower::Lightning, {2, 1});

    // Le loup visé et le cerf en diagonale meurent ; le lapin, à 3 cases, survit.
    REQUIRE(simulation.Animals().size() == 1);
    REQUIRE(simulation.Animals().front().kind == AnimalKind::Rabbit);
    for (int y = 0; y < 3; ++y) {
        for (int x = 1; x <= 3; ++x) {
            if (x == 3 && y == 0) continue;
            REQUIRE(simulation.Map().At(Position{x, y}).Vegetation() == 0);
            REQUIRE(simulation.Map().At(Position{x, y}).IsScorched());
            REQUIRE_FALSE(simulation.Map().At(Position{x, y}).IsBurning());
        }
    }
    REQUIRE_FALSE(simulation.Map().At(Position{3, 0}).IsScorched());
    REQUIRE(simulation.Map().At(Position{5, 1}).Vegetation() == 50);
    // Les effectifs suivent, mais aucune cause de décès n'est comptée.
    REQUIRE(simulation.Stats().History().back().species[AnimalKind::Wolf].population == 0);
    REQUIRE(simulation.Stats().Total(AnimalKind::Wolf).Deaths() == 0);
}

TEST_CASE("La pluie fait pousser l'herbe, abreuve et éteint le feu", "[powers]") {
    Simulation simulation = Make(Field(12, 1, 20));
    simulation.AddAnimal(AnimalKind::Wolf, {1, 0});
    simulation.Step();
    simulation.Invoke(GodPower::Fire, {3, 0});
    simulation.Invoke(GodPower::Rain, {2, 0});
    for (int x = 0; x <= 5; ++x) {
        REQUIRE(simulation.Map().At(Position{x, 0}).Vegetation() == Cell::MaxVegetation);
        REQUIRE_FALSE(simulation.Map().At(Position{x, 0}).IsBurning());
    }
    REQUIRE(simulation.Map().At(Position{8, 0}).Vegetation() < Cell::MaxVegetation);
    for (const AnimalSnapshot& animal : simulation.Animals()) {
        if (animal.position.x <= 4) REQUIRE(animal.hydration == Animal::MaxHydration);
    }
}

TEST_CASE("La manne rassasie les animaux proches seulement", "[powers]") {
    Simulation simulation = Make(Field(12, 1));
    simulation.AddAnimal(AnimalKind::Deer, {1, 0}, 10);
    simulation.AddAnimal(AnimalKind::Deer, {9, 0}, 10);
    simulation.Invoke(GodPower::Manna, {2, 0});
    REQUIRE(simulation.Animals().front().energy == Animal::MaxEnergy);
    REQUIRE(simulation.Animals().back().energy == 10);
    REQUIRE(simulation.Map().At(Position{2, 0}).Vegetation() == 50);
}

TEST_CASE("La manne met fin au repos après une portée", "[powers]") {
    Deer deer{1, {0, 0}, Animal::MaxEnergy};
    for (int i = 0; i < Animal::AdultAge; ++i) deer.SpendGeneration();
    deer.Feast();
    REQUIRE(deer.CanReproduce());
    deer.PayReproductionCost();
    REQUIRE_FALSE(deer.CanReproduce());
    deer.Feast();
    REQUIRE(deer.CanReproduce());
}

TEST_CASE("L'incendie allume la case et ses voisines et tue ceux qui s'y trouvent", "[powers]") {
    Simulation simulation = Make(Field(6, 1));
    simulation.AddAnimal(AnimalKind::Wolf, {1, 0});
    simulation.AddAnimal(AnimalKind::Wolf, {3, 0});
    simulation.Invoke(GodPower::Fire, {1, 0});
    for (int x = 0; x <= 2; ++x) {
        REQUIRE(simulation.Map().At(Position{x, 0}).IsBurning());
        REQUIRE(simulation.Map().At(Position{x, 0}).Vegetation() == 0);
    }
    REQUIRE_FALSE(simulation.Map().At(Position{3, 0}).IsBurning());
    REQUIRE(simulation.Animals().size() == 1);
}

TEST_CASE("Un animal qui finit la génération dans le feu meurt, sans cause de décès comptée", "[powers]") {
    Simulation simulation = Make(Field(1, 1));
    simulation.Invoke(GodPower::Fire, {0, 0});
    simulation.AddAnimal(AnimalKind::Wolf, {0, 0});
    simulation.Step();
    REQUIRE(simulation.Animals().empty());
    REQUIRE(simulation.Stats().Total(AnimalKind::Wolf).Deaths() == 0);
}

TEST_CASE("Le feu se propage à l'herbe, laisse des cendres puis s'éteint", "[powers]") {
    World world = Field(15, 15);
    world.At({7, 7}).Ignite();
    int largest = 1;
    int generations = 0;
    bool remaining = true;
    while (remaining && generations < 200) {
        remaining = SpreadFire(world, 42, ++generations);
        largest = std::max(largest, Burning(world));
    }
    REQUIRE(largest > 4);
    // Tout finit par s'éteindre et les cendres par disparaître : le feu ne tourne pas en rond.
    REQUIRE_FALSE(remaining);
    REQUIRE(Burning(world) == 0);
    REQUIRE(generations > Cell::BurnDuration + Cell::AshDuration);
}

TEST_CASE("Le feu ne passe ni l'eau, ni la roche, ni le marais, ni une herbe rase", "[powers]") {
    World world = Field(5, 5);
    // Quatre voisines de la case centrale, chacune avec sa raison de ne pas brûler.
    world.At({2, 1}) = Cell{Terrain::Eau};
    world.At({2, 3}) = Cell{Terrain::Obstacle};
    world.At({1, 2}).SetZone(Biome::Marsh);
    world.At({3, 2}).SetVegetation(FireFuel - 1);
    for (int seed = 0; seed < 50; ++seed) {
        World copy = world;
        copy.At({2, 2}).Ignite();
        for (int generation = 1; generation <= 3; ++generation) SpreadFire(copy, seed, generation);
        REQUIRE(Burning(copy) == 0);
        REQUIRE(copy.At({1, 2}).Vegetation() == 50);
    }
}

TEST_CASE("Rien ne pousse sur une case en feu, et un pouvoir hors de la carte est refusé", "[powers]") {
    World world = Field(2, 1, 0);
    world.At({0, 0}).Ignite();
    GrowVegetation(world, 5);
    REQUIRE(world.At({0, 0}).Vegetation() == 0);
    REQUIRE(world.At({1, 0}).Vegetation() == 5);

    Simulation simulation = Make(Field(2, 2));
    REQUIRE_THROWS_AS(simulation.Invoke(GodPower::Rain, {2, 0}), std::invalid_argument);
}

TEST_CASE("Chaque pouvoir a sa portée", "[powers]") {
    REQUIRE(Reaches(GodPower::Fire, {3, 3}, CenterOf({4, 4})));
    REQUIRE_FALSE(Reaches(GodPower::Fire, {3, 3}, CenterOf({5, 3})));
    REQUIRE(Reaches(GodPower::Lightning, {3, 3}, {4.9, 3.5}));
    REQUIRE_FALSE(Reaches(GodPower::Lightning, {3, 3}, {5.2, 3.5}));
    REQUIRE(Reaches(GodPower::Rain, {3, 3}, {6.4, 3.5}));
    REQUIRE_FALSE(Reaches(GodPower::Manna, {3, 3}, {6.6, 3.5}));
}

TEST_CASE("Au bord de la carte aussi, deux foyers ont chacun leur chance", "[powers]") {
    // La case du milieu a un feu à sa gauche et un à sa droite : 45 % chacun, soit 70 % à eux deux.
    constexpr int games{2000};
    int caught = 0;
    for (int seed = 0; seed < games; ++seed) {
        World world = Field(5, 1);
        world.At({0, 0}).Ignite();
        world.At({2, 0}).Ignite();
        SpreadFire(world, static_cast<std::uint32_t>(seed), 1);
        caught += world.At(Position{1, 0}).IsBurning();
    }
    REQUIRE(caught > games * 65 / 100);
    REQUIRE(caught < games * 75 / 100);
}
