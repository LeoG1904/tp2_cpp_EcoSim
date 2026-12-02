#include <catch2/catch_all.hpp>

import std;
import ecosim.application;
import ecosim.layout;

using namespace ecosim;

namespace {
    constexpr int Width{1920};
    constexpr int Height{1080};

    RawInput Click(const UiRect area) {
        RawInput input;
        input.click = PointerPosition{area.x + 1, area.y + 1};
        return input;
    }

    RawInput Wheel(const int notches) {
        RawInput input;
        input.wheel = notches;
        return input;
    }

    RawInput Escape() {
        RawInput input;
        input.escape = true;
        return input;
    }

    /// Un bilan fini quelconque, daté de `when`.
    BenchmarkRecord Record(const std::int64_t when) {
        Benchmark benchmark{DefaultSettings(30, 20), 1u, 2};
        benchmark.phase = BenchmarkPhase::Finished;
        benchmark.with = {{10.0, 3}, {10.0, 3}};
        benchmark.without = {{20.0, 1}, {20.0, 1}};
        benchmark.animals = {50, 51};
        benchmark.identical = true;
        return MakeRecord(benchmark, when);
    }

    BenchmarkHistory FilledHistory(const int count) {
        BenchmarkHistory history;
        for (int i = 0; i < count; ++i) history.Add(Record(1000 + i));
        return history;
    }

    /// Une source de commandes qui compte les demandes d'afficher le bilan.
    class FakeInput final : public InputSource {
    public:
        FrameInput next;
        int results{0};
        FrameInput Read(bool, bool, SimulationSettings&, const World*) override { return std::exchange(next, {}); }
        void ShowBenchmarkResults() override { ++results; }
    };

    class FakeView final : public View {
    public:
        void DrawHome(const SimulationSettings&, std::string_view) override {}
        void DrawSimulation(const SimulationSnapshot&, const PlaybackState&) override {}
    };

    /// Un dossier neuf dans le dossier temporaire, effacé à la fin du test.
    struct TempFolder {
        std::filesystem::path path;
        TempFolder() {
            std::mt19937_64 rng{std::random_device{}()};
            path = std::filesystem::temp_directory_path() / std::format("ecosim_history_app_{}", rng());
            std::filesystem::create_directories(path);
        }
        ~TempFolder() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    };

    /// Joue un test de 2 générations jusqu'à son bilan.
    void RunTest(Application& application, FakeInput& input) {
        FrameInput start;
        start.action = UiAction::StartBenchmark;
        start.benchmarkGenerations = 2;
        input.next = start;
        application.RunFrame(0.0);
        application.WaitForSimulation();
        for (int i = 0; i < 2000; ++i) {
            const Benchmark* benchmark = application.CurrentBenchmark();
            if (!benchmark || benchmark->phase == BenchmarkPhase::Finished) return;
            application.RunFrame(0.1);
            application.WaitForSimulation();
        }
    }
}

TEST_CASE("Le bouton de l'historique ouvre la liste, Échap la ferme", "[history][controller]") {
    const BenchmarkHistory history = FilledHistory(3);
    UiController controller{Width, Height, 40, &history};
    SimulationSettings settings = DefaultSettings(48, 27);
    REQUIRE_FALSE(controller.IsShowingHistory());

    REQUIRE(controller.Handle(Click(HistoryButton()), true, false, settings) == UiAction::None);
    REQUIRE(controller.IsShowingHistory());
    REQUIRE_FALSE(controller.OpenedRecord());

    // Sur la liste, un clic à la place des boutons de l'accueil ne fait rien.
    REQUIRE(controller.Handle(Click(StartButton(Width, Height)), true, false, settings) == UiAction::None);
    REQUIRE(controller.IsShowingHistory());
    // Échap ferme la liste au lieu de quitter ; puis, sur l'accueil, il quitte.
    REQUIRE(controller.Handle(Escape(), true, false, settings) == UiAction::None);
    REQUIRE_FALSE(controller.IsShowingHistory());
    REQUIRE(controller.Handle(Escape(), true, false, settings) == UiAction::Quit);

    // Le bouton « Retour » ferme aussi la liste.
    controller.Handle(Click(HistoryButton()), true, false, settings);
    controller.Handle(Click(BackButton()), true, false, settings);
    REQUIRE_FALSE(controller.IsShowingHistory());
}

TEST_CASE("Sans historique, le bouton ne fait rien", "[history][controller]") {
    UiController controller{Width, Height, 40};
    SimulationSettings settings = DefaultSettings(48, 27);
    controller.Handle(Click(HistoryButton()), true, false, settings);
    REQUIRE_FALSE(controller.IsShowingHistory());
    REQUIRE(controller.History() == nullptr);
}

TEST_CASE("Un clic sur une ligne ouvre le bilan, le plus récent en premier", "[history][controller]") {
    const BenchmarkHistory history = FilledHistory(5);
    UiController controller{Width, Height, 40, &history};
    SimulationSettings settings = DefaultSettings(48, 27);
    controller.Handle(Click(HistoryButton()), true, false, settings);

    // La première ligne est le dernier bilan de la liste ; la troisième, le troisième en partant de la fin.
    controller.Handle(Click(HistoryRowRect(Width, 0)), true, false, settings);
    REQUIRE(controller.OpenedRecord() == 4);
    // Dans le bilan, Échap revient à la liste, puis la liste se ferme.
    controller.Handle(Escape(), true, false, settings);
    REQUIRE(controller.IsShowingHistory());
    REQUIRE_FALSE(controller.OpenedRecord());
    controller.Handle(Click(HistoryRowRect(Width, 2)), true, false, settings);
    REQUIRE(controller.OpenedRecord() == 2);
    controller.Handle(Click(BackButton()), true, false, settings);
    REQUIRE(controller.IsShowingHistory());
    REQUIRE_FALSE(controller.OpenedRecord());
    // Une ligne sans test (la liste n'en a que cinq) ne s'ouvre pas.
    controller.Handle(Click(HistoryRowRect(Width, 7)), true, false, settings);
    REQUIRE_FALSE(controller.OpenedRecord());
    // Ouvert, le bilan ne réagit pas à la molette.
    controller.Handle(Click(HistoryRowRect(Width, 0)), true, false, settings);
    controller.Handle(Wheel(-3), true, false, settings);
    REQUIRE(controller.HistoryScroll() == 0);
}

TEST_CASE("La molette fait défiler la liste dans ses limites", "[history][controller]") {
    const int count = static_cast<int>(MaxHistoryRecords);
    const BenchmarkHistory history = FilledHistory(count);
    UiController controller{Width, Height, 40, &history};
    SimulationSettings settings = DefaultSettings(48, 27);
    controller.Handle(Click(HistoryButton()), true, false, settings);
    const int rows = HistoryVisibleRows(Height);
    REQUIRE(rows < count);
    const auto furthest = static_cast<std::size_t>(count - rows);

    // Vers l'avant, on est déjà sur le plus récent.
    controller.Handle(Wheel(2), true, false, settings);
    REQUIRE(controller.HistoryScroll() == 0);
    // Vers l'arrière, on descend vers les plus anciens.
    controller.Handle(Wheel(-3), true, false, settings);
    REQUIRE(controller.HistoryScroll() == 3);
    controller.Handle(Wheel(-1000), true, false, settings);
    REQUIRE(controller.HistoryScroll() == furthest);
    controller.Handle(Wheel(1), true, false, settings);
    REQUIRE(controller.HistoryScroll() == furthest - 1);

    // La première ligne affichée est alors le test numéro `furthest - 1` en partant du plus récent.
    controller.Handle(Click(HistoryRowRect(Width, 0)), true, false, settings);
    REQUIRE(controller.OpenedRecord() == static_cast<std::size_t>(count) - 1 - (furthest - 1));

    // Rouvrir la liste la remet en haut.
    controller.Handle(Escape(), true, false, settings);
    controller.Handle(Escape(), true, false, settings);
    controller.Handle(Click(HistoryButton()), true, false, settings);
    REQUIRE(controller.HistoryScroll() == 0);
}

TEST_CASE("Le bilan d'un test fini est gardé, puis retrouvé au lancement suivant", "[history][application]") {
    const TempFolder folder;
    const std::string file = (folder.path / "benchmarks.txt").string();
    std::size_t kept = 0;
    {
        BenchmarkHistory history{file};
        FakeInput input;
        FakeView view;
        Application application{input, view, 30, 20, 5u, &history};
        RunTest(application, input);
        REQUIRE(input.results == 1);
        REQUIRE(history.Records().size() == 1);
        const BenchmarkRecord& record = history.Records()[0];
        REQUIRE(record.mapWidth == 30);
        REQUIRE(record.mapHeight == 20);
        REQUIRE(record.generations == 2);
        REQUIRE(record.with.size() == 2);
        REQUIRE(record.without.size() == 2);
        REQUIRE(record.identical);
        // La date est celle d'aujourd'hui : après 2020, et pas dans le futur.
        const auto now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        REQUIRE(record.when > 1577836800);
        REQUIRE(record.when <= now);
        // Le bilan est gardé une seule fois, même si l'image suivante est dessinée.
        input.next = {};
        application.RunFrame(0.1);
        REQUIRE(history.Records().size() == 1);
        // Après avoir quitté l'écran du test, le bilan reste dans l'historique.
        input.next.action = UiAction::ReturnHome;
        application.RunFrame(0.0);
        REQUIRE(application.CurrentBenchmark() == nullptr);
        REQUIRE(history.Records().size() == 1);
        kept = history.Records().size();
        REQUIRE(application.Notice().empty());
    }
    const BenchmarkHistory reloaded{file};
    REQUIRE(reloaded.Records().size() == kept);
    REQUIRE(reloaded.Records()[0].generations == 2);
}

TEST_CASE("Un test abandonné avant la fin n'est pas gardé", "[history][application]") {
    BenchmarkHistory history;
    FakeInput input;
    FakeView view;
    Application application{input, view, 30, 20, 5u, &history};
    FrameInput start;
    start.action = UiAction::StartBenchmark;
    start.benchmarkGenerations = 1000;
    input.next = start;
    application.RunFrame(0.0);
    application.WaitForSimulation();
    input.next.action = UiAction::ReturnHome;
    application.RunFrame(0.0);
    REQUIRE(history.Records().empty());
}

TEST_CASE("Un fichier qui ne peut pas être écrit est signalé sur l'accueil", "[history][application]") {
    const TempFolder folder;
    const std::string blocker = (folder.path / "bloque").string();
    {
        std::ofstream out{blocker};
        out << "x";
    }
    BenchmarkHistory history{(std::filesystem::path{blocker} / "benchmarks.txt").string()};
    FakeInput input;
    FakeView view;
    Application application{input, view, 30, 20, 5u, &history};
    RunTest(application, input);
    // Le bilan reste en mémoire pour cette séance, et l'échec est dit.
    REQUIRE(history.Records().size() == 1);
    REQUIRE_FALSE(application.Notice().empty());
    // Le message dit ce qui s'est passé et pourquoi.
    REQUIRE(std::string{application.Notice()}.find(DescribeError(HistoryError::CannotCreateFolder)) != std::string::npos);
}
