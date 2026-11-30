#include <catch2/catch_all.hpp>

import std;
import ecosim.application;
import ecosim.layout;

using namespace ecosim;

namespace {
    constexpr int Width{1920};
    constexpr int Height{1080};

    RawInput Click(const UiRect button) {
        RawInput input;
        input.click = PointerPosition{button.x + 1, button.y + 1};
        return input;
    }

    std::vector<StepSample> Samples(const std::vector<double>& durations, const std::size_t threads = 1) {
        std::vector<StepSample> result;
        for (const double ms : durations) result.push_back({ms, threads});
        return result;
    }

    // Une source de commandes qui retient la demande d'afficher le bilan.
    class FakeInput final : public InputSource {
    public:
        FrameInput next;
        int results{0};
        FrameInput Read(bool, bool, SimulationSettings&, const World*) override {
            return std::exchange(next, {});
        }
        void ShowBenchmarkResults() override { ++results; }
    };

    class FakeView final : public View {
    public:
        PlaybackState last{};
        void DrawHome(const SimulationSettings&, const std::string&) override {}
        void DrawSimulation(const SimulationSnapshot&, const PlaybackState& playback) override { last = playback; }
    };

    struct Scenario {
        FakeInput input;
        FakeView view;
        Application application{input, view, 30, 20, 5u};

        void Frame(const FrameInput& frame = {}, const double seconds = 0.0) {
            input.next = frame;
            application.RunFrame(seconds);
            application.WaitForSimulation();
        }
        // Fait tourner le test jusqu'a son bilan.
        void Finish() {
            for (int i = 0; i < 2000; ++i) {
                const Benchmark* benchmark = application.CurrentBenchmark();
                if (!benchmark || benchmark->phase == BenchmarkPhase::Finished) return;
                Frame({}, 0.1);
            }
        }
    };

    FrameInput StartTest(const int generations) {
        FrameInput frame;
        frame.action = UiAction::StartBenchmark;
        frame.benchmarkGenerations = generations;
        return frame;
    }
}

TEST_CASE("Le resume d'une partie : total, moyenne, mediane, 95 %, extremes", "[benchmark]") {
    REQUIRE(Summarize({}).steps == 0);
    std::vector<double> durations;
    for (int i = 100; i >= 1; --i) durations.push_back(i);
    std::vector<StepSample> samples = Samples(durations, 3);
    samples[7].threads = 9;
    const LatencyReport report = Summarize(samples);
    REQUIRE(report.steps == 100);
    REQUIRE(report.totalMs == Catch::Approx(5050.0));
    REQUIRE(report.averageMs == Catch::Approx(50.5));
    REQUIRE(report.medianMs == Catch::Approx(50.5));
    REQUIRE(report.percentile95Ms == 95.0);
    REQUIRE(report.minimumMs == 1.0);
    REQUIRE(report.maximumMs == 100.0);
    // 100 ms tient encore a la vitesse x10.
    REQUIRE(report.overBudget == 0);
    REQUIRE(report.threads == 9);

    const LatencyReport slow = Summarize(Samples({3.0, 250.0, 101.0}));
    REQUIRE(slow.medianMs == 101.0);
    REQUIRE(slow.percentile95Ms == 250.0);
    REQUIRE(slow.overBudget == 2);
    REQUIRE(CumulatedMs(Samples({3.0, 4.0})) == std::vector{3.0, 7.0});
}

TEST_CASE("Le test joue la partie avec les workers, puis sans, puis conclut", "[benchmark]") {
    Benchmark benchmark{DefaultSettings(30, 20), 1u, 2};
    benchmark.settings.workersEnabled = 0;
    // L'etat du bouton Workers de l'accueil n'a pas d'effet sur le test.
    REQUIRE(benchmark.PhaseSettings().workersEnabled == 1);
    REQUIRE(ReportLines(benchmark).front().with == "-");
    REQUIRE(BenchmarkVerdict(benchmark).empty());

    Simulation simulation = CreateRandomSimulation(30, 20, benchmark.PhaseSettings(), benchmark.seed);
    simulation.Step();
    REQUIRE_FALSE(benchmark.IsRunOver(simulation.Snapshot()));
    simulation.Step();
    const auto end = std::make_shared<const SimulationSnapshot>(simulation.Snapshot());
    REQUIRE(benchmark.IsRunOver(*end));
    benchmark.Record(Samples({10.0, 10.0}), *end);
    REQUIRE(benchmark.animals.size() == 2);
    benchmark.EndRun(end);
    REQUIRE(benchmark.phase == BenchmarkPhase::WithoutWorkers);
    REQUIRE(benchmark.PhaseSettings().workersEnabled == 0);

    benchmark.Record(Samples({30.0, 30.0}), *end);
    benchmark.EndRun(end);
    REQUIRE(benchmark.phase == BenchmarkPhase::Finished);
    REQUIRE(benchmark.identical);
    REQUIRE(benchmark.with.size() == 2);
    REQUIRE(benchmark.without.size() == 2);
    const std::vector<ReportLine> lines = ReportLines(benchmark);
    REQUIRE(lines[1].with == "20.0 ms");
    REQUIRE(lines[1].without == "60.0 ms");
    REQUIRE(BenchmarkVerdict(benchmark) == "Avec les workers, le calcul est 3.0 fois plus rapide : 20.0 ms au lieu de 60.0 ms.");

    // Fini, il ne change plus.
    benchmark.Record(Samples({1.0}), *end);
    REQUIRE(benchmark.without.size() == 2);

    std::swap(benchmark.with, benchmark.without);
    REQUIRE(BenchmarkVerdict(benchmark).find("plus lent") != std::string::npos);
    benchmark.with = benchmark.without;
    REQUIRE(BenchmarkVerdict(benchmark).find("à peu près le même") != std::string::npos);
}

TEST_CASE("Deux parties differentes sont signalees", "[benchmark]") {
    const SimulationSettings settings = DefaultSettings(30, 20);
    Simulation first = CreateRandomSimulation(30, 20, settings, 1);
    Simulation same = CreateRandomSimulation(30, 20, settings, 1);
    Simulation other = CreateRandomSimulation(30, 20, settings, 2);
    first.Step();
    same.Step();
    other.Step();
    REQUIRE(SameOutcome(first.Snapshot(), same.Snapshot()));
    REQUIRE_FALSE(SameOutcome(first.Snapshot(), other.Snapshot()));
    same.Step();
    REQUIRE_FALSE(SameOutcome(first.Snapshot(), same.Snapshot()));
}

TEST_CASE("Le thread de calcul garde la mesure de chaque generation", "[benchmark]") {
    SimulationRunner runner{CreateRandomSimulation(30, 20, DefaultSettings(30, 20), 1)};
    REQUIRE(runner.Samples().empty());
    while (runner.State().snapshot->generation < 12) {
        runner.Request(12 - runner.State().snapshot->generation);
        runner.Wait();
    }
    const std::vector<StepSample> samples = runner.Samples();
    REQUIRE(samples.size() == 12);
    const double total = std::accumulate(samples.begin(), samples.end(), 0.0,
        [](const double sum, const StepSample& sample) { return sum + sample.ms; });
    REQUIRE(total == Catch::Approx(runner.State().timing.totalMs));
    REQUIRE(samples.back().ms == runner.State().timing.lastMs);
    REQUIRE(samples.back().threads >= 1);
}

TEST_CASE("L'application enchaine les deux parties a la vitesse x10, puis montre le bilan", "[benchmark]") {
    Scenario scenario;
    scenario.Frame(StartTest(15));
    const Benchmark* benchmark = scenario.application.CurrentBenchmark();
    REQUIRE(benchmark);
    REQUIRE(benchmark->generations == 15);
    REQUIRE(scenario.application.Clock().GetSpeed() == BenchmarkSpeed);
    REQUIRE(scenario.view.last.benchmark == benchmark);

    // Pause, vitesse, pas a pas et ajouts sont ignores.
    FrameInput pause;
    pause.action = UiAction::TogglePause;
    scenario.Frame(pause);
    FrameInput slower;
    slower.speed = 1;
    scenario.Frame(slower);
    REQUIRE_FALSE(scenario.application.Clock().IsPaused());
    REQUIRE(scenario.application.Clock().GetSpeed() == BenchmarkSpeed);

    scenario.Finish();
    benchmark = scenario.application.CurrentBenchmark();
    REQUIRE(benchmark->phase == BenchmarkPhase::Finished);
    REQUIRE(benchmark->with.size() == 15);
    REQUIRE(benchmark->without.size() == 15);
    REQUIRE(benchmark->animals.size() == 15);
    REQUIRE(benchmark->identical);
    REQUIRE(scenario.input.results == 1);

    // Le bilan reste affiche : plus rien n'est calcule.
    scenario.Frame({}, 5.0);
    REQUIRE(scenario.application.CurrentSimulation()->generation == 15);
    REQUIRE(scenario.input.results == 1);

    // Relancer tire une autre carte ; le menu oublie le test.
    const std::uint32_t seed = benchmark->seed;
    scenario.Frame(StartTest(5));
    REQUIRE(scenario.application.CurrentBenchmark()->seed != seed);
    REQUIRE(scenario.application.CurrentBenchmark()->phase == BenchmarkPhase::WithWorkers);
    FrameInput menu;
    menu.action = UiAction::ReturnHome;
    scenario.Frame(menu);
    REQUIRE_FALSE(scenario.application.CurrentBenchmark());
    REQUIRE_FALSE(scenario.application.CurrentSimulation());

    // Une partie ordinaire n'est pas un test et repart a la vitesse de depart.
    FrameInput start;
    start.action = UiAction::StartOrRestart;
    scenario.Frame(start);
    REQUIRE_FALSE(scenario.application.CurrentBenchmark());
    REQUIRE_FALSE(scenario.view.last.benchmark);
    REQUIRE(scenario.application.Clock().GetSpeed() == SimulationClock::Speeds.front());
}

TEST_CASE("Les boutons du test : accueil, courbes, menu, et commandes verrouillees", "[benchmark]") {
    UiController controller{Width, Height, 40};
    SimulationSettings settings;
    REQUIRE(controller.BenchmarkGenerations() == 100);
    std::vector<int> lengths;
    for (std::size_t i = 0; i < BenchmarkLengths.size(); ++i) {
        REQUIRE(controller.Handle(Click(BenchmarkLengthButton()), true, false, settings) == UiAction::None);
        lengths.push_back(controller.BenchmarkGenerations());
    }
    REQUIRE(lengths == std::vector{200, 500, 1000, 50, 100});

    REQUIRE(controller.Handle(Click(BenchmarkButton()), true, false, settings) == UiAction::StartBenchmark);
    REQUIRE(controller.IsBenchmarking());
    RawInput space;
    space.space = true;
    REQUIRE(controller.Handle(space, false, false, settings) == UiAction::None);
    RawInput tab;
    tab.tab = true;
    REQUIRE(controller.Handle(tab, false, false, settings) == UiAction::None);
    REQUIRE(controller.Handle(Click(PauseButton(Width, false)), false, false, settings) == UiAction::None);
    controller.Handle(Click(AddAnimalButton(Width, 0)), false, false, settings);
    REQUIRE_FALSE(controller.PlacingKind());

    controller.Handle(Click(GraphButton(Width)), false, false, settings);
    REQUIRE(controller.IsShowingStats());
    controller.Handle(Click(BackButton()), false, false, settings);
    REQUIRE_FALSE(controller.IsShowingStats());
    controller.ShowStats();
    REQUIRE(controller.Handle(Click(RestartButton(Width)), false, false, settings) == UiAction::StartBenchmark);
    REQUIRE_FALSE(controller.IsShowingStats());
    controller.ShowStats();
    REQUIRE(controller.Handle(Click(BenchmarkMenuButton(Width)), false, false, settings) == UiAction::ReturnHome);
    REQUIRE_FALSE(controller.IsBenchmarking());

    // Une partie ordinaire retrouve ses commandes.
    REQUIRE(controller.Handle(Click(StartButton(Width, Height)), true, false, settings) == UiAction::StartOrRestart);
    REQUIRE_FALSE(controller.IsBenchmarking());
    REQUIRE(controller.Handle(space, false, false, settings) == UiAction::TogglePause);
}

TEST_CASE("Les graphiques du test tiennent sur un petit comme sur un grand ecran", "[benchmark]") {
    for (const auto [width, height] : {std::pair{1280, 720}, std::pair{1920, 1080}}) {
        const UiRect top = BenchmarkChart(width, height, 0);
        const UiRect left = BenchmarkChart(width, height, 1);
        const UiRect right = BenchmarkChart(width, height, 2);
        CAPTURE(width, height);
        REQUIRE(top.y + top.height <= left.y);
        REQUIRE(left.x + left.width <= right.x);
        REQUIRE(right.x + right.width <= width);
        REQUIRE(right.y + right.height <= height);
        // Il reste de quoi tracer dans les graphiques du bas.
        REQUIRE(left.height - 60 >= 80);
        // Les boutons de l'accueil ne couvrent pas les colonnes de reglages.
        REQUIRE(BenchmarkLengthButton().y + BenchmarkLengthButton().height <= SettingsTop(height) - 48);
    }
}
