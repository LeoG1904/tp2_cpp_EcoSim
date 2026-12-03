#include <catch2/catch_all.hpp>

import std;
import ecosim.application;
import ecosim.controller;
import ecosim.layout;
import ecosim.species;
import ecosim.species_style;
import ecosim.effects;
import ecosim.cell_info;
import ecosim.flat_scene;
import ecosim.runner;

using namespace ecosim;

namespace {
    constexpr int Width{1280};
    constexpr int Height{720};
    constexpr int CellSize{40};

    RawInput ClickOn(const UiRect area) {
        RawInput input;
        input.click = PointerPosition{area.x + 1, area.y + 1};
        return input;
    }

    /// Le centre d'une case en 2D, avec la vue de départ.
    RawInput ClickCell(const UiController& controller, const Position cell) {
        RawInput input;
        input.click = PointerPosition{static_cast<int>(controller.Flat().ScreenX(cell.x + 0.5)),
                                      static_cast<int>(controller.Flat().ScreenY(cell.y + 0.5))};
        return input;
    }

    /// Déroule le menu des pouvoirs puis clique sur l'un d'eux.
    void Choose(UiController& controller, const World& world, const int index) {
        SimulationSettings settings;
        controller.Handle(ClickOn(PowerMenuButton(Width)), false, false, settings, &world);
        controller.Handle(ClickOn(PowerMenuItem(Width, index)), false, false, settings, &world);
    }

    class NoView final : public View {
    public:
        void DrawHome(const SimulationSettings&, std::string_view) override {}
        void DrawSimulation(const SimulationSnapshot&, const PlaybackState&) override {}
    };

    class ScriptedInput final : public InputSource {
    public:
        FrameInput next;
        void ShowBenchmarkResults() override {}
        FrameInput Read(bool, bool, SimulationSettings&, const World*) override { return std::exchange(next, {}); }
    };
}

TEST_CASE("Le menu choisit un pouvoir, puis chaque clic sur la carte le lance, même sur l'eau", "[powers][controller]") {
    UiController controller{Width, Height, CellSize};
    SimulationSettings settings;
    World world{Width / CellSize, Height / CellSize};
    world.At({3, 4}) = Cell{Terrain::Eau};
    const auto handle = [&](const RawInput& input) {
        return controller.Handle(input, false, false, settings, &world);
    };
    for (std::size_t i = 0; i < GodPowers.size(); ++i) {
        Choose(controller, world, static_cast<int>(i));
        REQUIRE(controller.CastingPower() == GodPowers[i]);
        REQUIRE_FALSE(controller.IsPowerMenuOpen());
        for (const Position target : {Position{10, 8}, Position{3, 4}}) {
            REQUIRE(handle(ClickCell(controller, target)) == UiAction::CastPower);
            REQUIRE(controller.Cast()->power == GodPowers[i]);
            REQUIRE(controller.Cast()->cell == target);
            REQUIRE_FALSE(controller.SelectedCell().has_value());
        }
        // La demande ne dure qu'une image.
        REQUIRE(handle(RawInput{}) == UiAction::None);
        REQUIRE_FALSE(controller.Cast().has_value());
    }
}

TEST_CASE("Un seul outil à la fois ; le même choix ou Échap le repose", "[powers][controller]") {
    UiController controller{Width, Height, CellSize};
    SimulationSettings settings;
    const World world{Width / CellSize, Height / CellSize};
    const auto handle = [&](const RawInput& input) {
        return controller.Handle(input, false, false, settings, &world);
    };
    const UiRect wolf = AddAnimalButton(Width, static_cast<int>(AnimalKind::Wolf));
    handle(ClickOn(wolf));
    Choose(controller, world, 0);
    REQUIRE(controller.CastingPower() == GodPower::Lightning);
    REQUIRE_FALSE(controller.PlacingKind().has_value());
    handle(ClickOn(wolf));
    REQUIRE(controller.PlacingKind() == AnimalKind::Wolf);
    REQUIRE_FALSE(controller.CastingPower().has_value());

    Choose(controller, world, 1);
    Choose(controller, world, 1);
    REQUIRE_FALSE(controller.CastingPower().has_value());
    Choose(controller, world, 2);
    RawInput escape;
    escape.escape = true;
    REQUIRE(handle(escape) == UiAction::None);
    REQUIRE_FALSE(controller.CastingPower().has_value());
    REQUIRE_FALSE(controller.IsExitDialogOpen());
}

TEST_CASE("Le menu se déroule et se referme sans agir sur la carte", "[powers][controller]") {
    UiController controller{Width, Height, CellSize};
    SimulationSettings settings;
    const World world{Width / CellSize, Height / CellSize};
    const auto handle = [&](const RawInput& input) {
        return controller.Handle(input, false, false, settings, &world);
    };
    const UiRect header = PowerMenuButton(Width);
    // Fermé, le menu laisse la carte à sa place : un clic y choisit une case.
    handle(ClickOn(PowerMenuItem(Width, 2)));
    REQUIRE_FALSE(controller.CastingPower().has_value());
    REQUIRE(controller.SelectedCell().has_value());

    // Dérouler ferme le panneau de la case ; un second clic referme.
    handle(ClickOn(header));
    REQUIRE(controller.IsPowerMenuOpen());
    REQUIRE_FALSE(controller.SelectedCell().has_value());
    handle(ClickOn(header));
    REQUIRE_FALSE(controller.IsPowerMenuOpen());

    // À côté du menu, le clic le referme seulement.
    handle(ClickOn(header));
    REQUIRE(handle(ClickCell(controller, {5, 5})) == UiAction::None);
    REQUIRE_FALSE(controller.IsPowerMenuOpen());
    REQUIRE_FALSE(controller.SelectedCell().has_value());

    // Échap referme le menu avant de reposer l'outil ou de proposer de quitter.
    Choose(controller, world, 0);
    handle(ClickOn(header));
    RawInput escape;
    escape.escape = true;
    handle(escape);
    REQUIRE_FALSE(controller.IsPowerMenuOpen());
    REQUIRE(controller.CastingPower() == GodPower::Lightning);
    REQUIRE_FALSE(controller.IsExitDialogOpen());

    // Les autres boutons agissent tout de suite et referment le menu.
    handle(ClickOn(header));
    handle(ClickOn(ViewButton(Width)));
    REQUIRE(controller.IsShowing3D());
    REQUIRE_FALSE(controller.IsPowerMenuOpen());
    handle(ClickOn(header));
    handle(ClickOn(AddAnimalButton(Width, static_cast<int>(AnimalKind::Fox))));
    REQUIRE(controller.PlacingKind() == AnimalKind::Fox);
    REQUIRE_FALSE(controller.IsPowerMenuOpen());
    handle(ClickOn(header));
    handle(ClickOn(GraphButton(Width)));
    REQUIRE(controller.IsShowingStats());
    REQUIRE_FALSE(controller.IsPowerMenuOpen());
}

TEST_CASE("Le menu des pouvoirs est à gauche des boutons d'ajout et tient à l'écran", "[powers][layout]") {
    for (const auto& [width, height] : {std::pair{1280, 720}, std::pair{1920, 1080}}) {
        const UiRect header = PowerMenuButton(width);
        REQUIRE(header.x + header.width < AddAnimalButton(width, 0).x);
        REQUIRE(header.y + header.height <= CellPanel(width, height, false).y);
        int bottom = header.y + header.height;
        for (int i = 0; i < static_cast<int>(GodPowers.size()); ++i) {
            const UiRect item = PowerMenuItem(width, i);
            REQUIRE(item.y >= bottom);
            bottom = item.y + item.height;
        }
        REQUIRE(bottom <= height);
    }
}

TEST_CASE("Le thread de calcul lance les pouvoirs sans faire avancer le temps", "[powers][runner]") {
    Simulation simulation{World{8, 2}, std::mt19937{1}};
    simulation.AddAnimal(AnimalKind::Wolf, {1, 0});
    SimulationRunner runner{std::move(simulation)};
    runner.Invoke(GodPower::Lightning, {1, 0});
    // Une case hors de la carte est ignorée.
    runner.Invoke(GodPower::Rain, {20, 0});
    runner.Wait();
    const RunnerState state = runner.State();
    REQUIRE_FALSE(state.failed);
    REQUIRE(state.snapshot->animals.empty());
    REQUIRE(state.snapshot->generation == 0);
    REQUIRE(state.snapshot->world.At(Position{1, 0}).IsScorched());
}

TEST_CASE("L'application transmet le pouvoir demandé", "[powers][application]") {
    ScriptedInput input;
    NoView view;
    Application application{input, view, 20, 12, 5u};
    const auto frame = [&](const UiAction action) {
        input.next.action = action;
        application.RunFrame(0.0);
        application.WaitForSimulation();
    };
    frame(UiAction::StartOrRestart);
    // En pause : sans cela, l'herbe arrosée serait broutée pendant l'attente.
    frame(UiAction::TogglePause);
    const Position target = application.CurrentSimulation()->animals.front().position;
    input.next.cast = PowerCast{GodPower::Rain, target};
    frame(UiAction::CastPower);
    // La pluie n'agit qu'à l'arrivée des premières gouttes.
    for (double waited = 0.0; waited < DurationOf(GodPower::Rain); waited += MaxEffectStep) {
        application.RunFrame(MaxEffectStep);
        application.WaitForSimulation();
    }
    REQUIRE(application.CurrentSimulation()->world.At(target).Vegetation() == Cell::MaxVegetation);
    REQUIRE(application.CurrentSimulation()->generation == 0);
}

TEST_CASE("Le feu et les cendres se voient : couleur et panneau d'une case", "[powers][style]") {
    constexpr Color grass{80, 180, 70};
    const Color plain = FireTint(grass, false, false);
    REQUIRE((plain.red == grass.red && plain.green == grass.green && plain.blue == grass.blue));
    REQUIRE(FireTint(grass, true, false).red > grass.red + 80);
    REQUIRE(FireTint(grass, false, true).green < grass.green - 60);
    for (const GodPower power : GodPowers) {
        REQUIRE_FALSE(PowerName(power).empty());
        REQUIRE_FALSE(PowerHelp(power).empty());
    }

    World world{3, 1};
    world.At({0, 0}).SetVegetation(80);
    world.At({0, 0}).Ignite();
    world.At({1, 0}).Scorch();
    Simulation simulation{world, std::mt19937{1}};
    const SimulationSnapshot snapshot = simulation.Snapshot();
    REQUIRE(DescribeCell(snapshot, {0, 0})[1] == "Terrain : Prairie (en feu)");
    REQUIRE(DescribeCell(snapshot, {1, 0})[1] == "Terrain : Prairie (brûlé)");
}

TEST_CASE("Un animal malade se voit : couleur et panneau de sa case", "[powers][style]") {
    constexpr Color coat{150, 100, 60};
    const Color sick = SickTint(coat);
    REQUIRE(sick.green > coat.green + 50);
    REQUIRE(sick.blue < coat.blue);

    Simulation simulation{World{3, 1}, std::mt19937{1}};
    simulation.AddAnimal(AnimalKind::Wolf, {0, 0});
    const SimulationSnapshot healthy = simulation.Snapshot();
    simulation.Invoke(GodPower::Plague, {0, 0});
    const SimulationSnapshot ill = simulation.Snapshot();
    REQUIRE(DescribeCell(ill, {0, 0})[4].ends_with(", malade"));
    REQUIRE_FALSE(DescribeCell(healthy, {0, 0})[4].ends_with(", malade"));

    // Le corps de l'animal est verdi sur la carte.
    const FlatView view{3, 1, {Width, Height}};
    const auto shapes = [&view](const SimulationSnapshot& snapshot) {
        return BuildFlatShapes(snapshot.animals, 1.0, view, {Width, Height}, nullptr);
    };
    const auto greens = [](const std::vector<FlatShape>& drawn) {
        int sum = 0;
        for (const FlatShape& shape : drawn) sum += shape.color.green;
        return sum;
    };
    REQUIRE(greens(shapes(ill)) > greens(shapes(healthy)));
}

TEST_CASE("Les sommets deviennent rocheux puis enneiges, sans changer les paliers bas", "[style]") {
    constexpr Color grass{80, 180, 70};
    for (int level = 0; level < RockLevel; ++level) {
        const Color low = SummitTint(grass, level);
        REQUIRE((low.red == grass.red && low.green == grass.green && low.blue == grass.blue));
    }
    // La roche éteint le vert ; la neige est claire, et plus blanche tout en haut.
    REQUIRE(SummitTint(grass, RockLevel).green < grass.green);
    REQUIRE(SummitTint(grass, SnowLevel).blue > grass.blue + 50);
    REQUIRE(SummitTint(grass, Cell::MaxElevation).red > SummitTint(grass, SnowLevel).red + 30);
}
