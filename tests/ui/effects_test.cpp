#include <catch2/catch_all.hpp>

import std;
import ecosim.application;
import ecosim.effects;
import ecosim.scene3d;

using namespace ecosim;

namespace {
    constexpr EffectSpot Spot{{640, 500}, 40.0, 1.0};

    std::vector<EffectSprite> At(const GodPower power, const double age, const std::uint32_t number = 1) {
        std::vector<EffectSprite> sprites;
        AddPowerSprites(sprites, {power, {3, 4}, number, age}, Spot);
        return sprites;
    }

    auto CountOf(const std::vector<EffectSprite>& sprites, const SpriteKind kind) {
        return std::ranges::count(sprites, kind, &EffectSprite::kind);
    }

    class ScriptedInput final : public InputSource {
    public:
        FrameInput next;
        void ShowBenchmarkResults() override {}
        FrameInput Read(bool, bool, SimulationSettings&, const World*) override { return std::exchange(next, {}); }
    };

    class EffectView final : public View {
    public:
        std::vector<PowerEffect> effects;
        double time{0.0};
        void DrawHome(const SimulationSettings&, std::string_view) override { effects.clear(); }
        void DrawSimulation(const SimulationSnapshot&, const PlaybackState& playback) override {
            effects.assign(playback.effects.begin(), playback.effects.end());
            time = playback.time;
        }
    };
}

TEST_CASE("Chaque pouvoir agit pendant son animation, qui a quelque chose à montrer du début à la fin", "[effects]") {
    for (const GodPower power : GodPowers) {
        REQUIRE(ImpactTimeOf(power) > 0.0);
        REQUIRE(ImpactTimeOf(power) < DurationOf(power));
        for (const double age : {0.5 * ImpactTimeOf(power), ImpactTimeOf(power), 0.9 * DurationOf(power)}) {
            const auto sprites = At(power, age);
            REQUIRE_FALSE(sprites.empty());
            REQUIRE(std::ranges::all_of(sprites, [](const EffectSprite& sprite) {
                return sprite.opacity >= 0.0 && sprite.opacity <= 1.0 && sprite.width >= 0.0 && sprite.height >= 0.0;
            }));
        }
    }
}

TEST_CASE("L'éclair descend du ciel jusqu'à la case, éclate une fois puis disparaît", "[effects]") {
    const auto trunk = [](const std::vector<EffectSprite>& sprites) {
        return std::ranges::find(sprites, SpriteKind::Path, &EffectSprite::kind)->points;
    };
    const double impact = ImpactTimeOf(GodPower::Lightning);

    const auto falling = At(GodPower::Lightning, impact / 2);
    REQUIRE(trunk(falling).front().y < 0);
    REQUIRE(trunk(falling).back().y < Spot.ground.y);
    REQUIRE(CountOf(falling, SpriteKind::Wash) == 0);

    const auto struck = At(GodPower::Lightning, impact);
    REQUIRE(trunk(struck).back().x == Spot.ground.x);
    REQUIRE(trunk(struck).back().y == Spot.ground.y);
    REQUIRE(CountOf(struck, SpriteKind::Wash) == 1);
    REQUIRE(CountOf(struck, SpriteKind::Ring) == 1);

    const auto fading = At(GodPower::Lightning, 0.6);
    REQUIRE(CountOf(fading, SpriteKind::Path) == 0);
    REQUIRE(CountOf(fading, SpriteKind::Wash) == 0);
}

TEST_CASE("Les détails ne dépendent que du lancer : deux lancers diffèrent", "[effects]") {
    for (const GodPower power : GodPowers) {
        const auto positions = [power](const std::uint32_t number) {
            double sum = 0.0;
            for (const EffectSprite& sprite : At(power, 0.6, number)) {
                sum += sprite.x * 3 + sprite.y + sprite.toX;
                for (const ScreenPoint point : sprite.points) sum += point.x;
            }
            return sum;
        };
        REQUIRE(positions(1) == positions(1));
        REQUIRE(positions(1) != positions(2));
    }
}

TEST_CASE("Une animation s'efface après sa durée, même après une image très lente", "[effects]") {
    std::vector<PowerEffect> effects{{GodPower::Lightning, {1, 1}, 1}};
    AgeEffects(effects, 5.0);
    REQUIRE(effects.size() == 1);
    REQUIRE(effects.front().age == Catch::Approx(MaxEffectStep));
    for (int frame = 0; frame < 60; ++frame) AgeEffects(effects, 1.0 / 60.0);
    REQUIRE(effects.empty());
}

TEST_CASE("L'emplacement d'une case suit la vue 2D et le relief en 3D", "[effects]") {
    const FlatView view{20, 12, {1280, 720}};
    const EffectSpot flat = SpotOnMap(view, {5, 6});
    REQUIRE(view.PickCell(flat.ground) == Position{5, 6});
    REQUIRE(flat.cell == Catch::Approx(view.CellSize()));

    World world{20, 12};
    const OrbitCamera camera{20, 12};
    const auto low = SpotInScene(camera, world, {5, 6}, {1280, 720});
    world.At({5, 6}).SetElevation(3);
    const auto high = SpotInScene(camera, world, {5, 6}, {1280, 720});
    REQUIRE(low.has_value());
    REQUIRE(high->ground.y < low->ground.y);
    REQUIRE(low->cell > 1.0);
    REQUIRE(low->flattening < 1.0);
    REQUIRE_FALSE(SpotInScene(camera, world, {40, 6}, {1280, 720}).has_value());
}

TEST_CASE("Les cases en feu ont des flammes qui bougent, en 2D comme en 3D", "[effects]") {
    World world{20, 12};
    const FlatView view{20, 12, {1280, 720}};
    const OrbitCamera camera{20, 12};
    REQUIRE(BuildEffects(world, {}, 1.0, view, nullptr, {1280, 720}).empty());

    world.At({5, 6}).Ignite();
    for (const OrbitCamera* chosen : {static_cast<const OrbitCamera*>(nullptr), &camera}) {
        const auto now = BuildEffects(world, {}, 1.0, view, chosen, {1280, 720});
        const auto later = BuildEffects(world, {}, 1.1, view, chosen, {1280, 720});
        REQUIRE(CountOf(now, SpriteKind::Flame) == 9);
        const auto height = [](const std::vector<EffectSprite>& sprites) {
            return std::ranges::find(sprites, SpriteKind::Flame, &EffectSprite::kind)->height;
        };
        REQUIRE(height(now) != height(later));
    }
}

TEST_CASE("Jusqu'à la limite, chaque case en feu a ses flammes", "[effects]") {
    const int fires = static_cast<int>(MaxAnimatedFires);
    World world{25, 40};
    for (int i = 0; i < fires; ++i) world.At({i % 25, i / 25}).Ignite();
    const FlatView view{25, 40, {1280, 720}};
    const auto flames = [&] {
        return CountOf(BuildEffects(world, {}, 1.0, view, nullptr, {1280, 720}), SpriteKind::Flame);
    };
    REQUIRE(flames() == 9 * fires);
    // Une case de plus : elles sont réparties, une sur deux.
    world.At({fires % 25, fires / 25}).Ignite();
    REQUIRE(flames() == 9 * (fires / 2 + 1));
}

TEST_CASE("Un grand incendie reste limité en nombre de formes", "[effects]") {
    World world{100, 60};
    for (int y = 0; y < 60; ++y) {
        for (int x = 0; x < 100; ++x) world.At({x, y}).Ignite();
    }
    const FlatView view{100, 60, {1280, 720}};
    const auto sprites = BuildEffects(world, {}, 1.0, view, nullptr, {1280, 720});
    REQUIRE(CountOf(sprites, SpriteKind::Flame) <= static_cast<long>(9 * MaxAnimatedFires));
    REQUIRE(CountOf(sprites, SpriteKind::Disc) == 0);
}

TEST_CASE("La confirmation de sortie fige les pouvoirs et les flammes", "[effects][application]") {
    ScriptedInput input;
    EffectView view;
    Application application{input, view, 20, 12, 5u};
    const auto frame = [&](const bool dialog, const UiAction action = UiAction::None,
                           const std::optional<PowerCast> cast = std::nullopt) {
        input.next.action = action;
        input.next.cast = cast;
        input.next.exitDialogOpen = dialog;
        application.RunFrame(0.05);
        application.WaitForSimulation();
    };
    frame(false, UiAction::StartOrRestart);
    frame(false, UiAction::TogglePause);
    const Position target = application.CurrentSimulation()->animals.front().position;
    frame(false, UiAction::CastPower, PowerCast{GodPower::Lightning, target});
    const double time = view.time;
    for (int i = 0; i < 40; ++i) frame(true);
    REQUIRE_FALSE(application.CurrentSimulation()->world.At(target).IsScorched());
    REQUIRE(view.effects.size() == 1);
    REQUIRE(view.effects.front().age == 0.0);
    REQUIRE(view.time == time);
    // « Annuler » : l'éclair reprend là où il en était.
    for (int i = 0; i < 3; ++i) frame(false);
    REQUIRE(application.CurrentSimulation()->world.At(target).IsScorched());
}

TEST_CASE("Le pouvoir agit au moment de l'impact, même en pause ; recommencer l'annule", "[effects][application]") {
    ScriptedInput input;
    EffectView view;
    Application application{input, view, 20, 12, 5u};
    const auto frame = [&](const UiAction action, const std::optional<PowerCast> cast = std::nullopt) {
        input.next.action = action;
        input.next.cast = cast;
        application.RunFrame(0.05);
        application.WaitForSimulation();
    };
    frame(UiAction::StartOrRestart);
    frame(UiAction::TogglePause);
    const Position target = application.CurrentSimulation()->animals.front().position;
    const auto scorched = [&] { return application.CurrentSimulation()->world.At(target).IsScorched(); };

    frame(UiAction::CastPower, PowerCast{GodPower::Lightning, target});
    REQUIRE(view.effects.size() == 1);
    REQUIRE(view.effects.front().age == 0.0);
    REQUIRE_FALSE(scorched());
    for (int i = 0; i < 3; ++i) frame(UiAction::None);
    REQUIRE(scorched());
    REQUIRE(view.effects.front().applied);
    REQUIRE(view.time > 0.0);
    REQUIRE(application.CurrentSimulation()->generation == 0);

    // Recommencer avant l'impact : le pouvoir n'a jamais lieu.
    frame(UiAction::CastPower, PowerCast{GodPower::Fire, target});
    frame(UiAction::StartOrRestart);
    REQUIRE(view.effects.empty());
    for (int i = 0; i < 20; ++i) frame(UiAction::None);
    const World& world = application.CurrentSimulation()->world;
    int burnt = 0;
    for (int y = 0; y < world.Height(); ++y) {
        for (int x = 0; x < world.Width(); ++x) {
            burnt += world.At(Position{x, y}).IsBurning() || world.At(Position{x, y}).IsScorched();
        }
    }
    REQUIRE(burnt == 0);
}
