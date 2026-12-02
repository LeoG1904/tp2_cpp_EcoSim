#include <catch2/catch_all.hpp>

import std;
import ecosim.benchmark_history;

using namespace ecosim;

namespace {
    std::vector<StepSample> Samples(const std::vector<double>& durations, const std::size_t threads = 1) {
        std::vector<StepSample> result;
        for (const double ms : durations) result.push_back({ms, threads});
        return result;
    }

    /// Un test fini : 3 générations avec workers (10 ms chacune), 3 sans (30 ms chacune).
    Benchmark Finished(const std::vector<double>& with = {10.0, 10.0, 10.0},
                       const std::vector<double>& without = {30.0, 30.0, 30.0}) {
        Benchmark benchmark{DefaultSettings(30, 20), 7u, 3};
        benchmark.phase = BenchmarkPhase::Finished;
        benchmark.with = Samples(with, 5);
        benchmark.without = Samples(without, 1);
        benchmark.animals = {120, 118, 125};
        benchmark.identical = true;
        return benchmark;
    }

    bool SameRecord(const BenchmarkRecord& a, const BenchmarkRecord& b) {
        const auto same = [](const std::vector<StepSample>& x, const std::vector<StepSample>& y) {
            return std::ranges::equal(x, y, [](const StepSample& p, const StepSample& q) {
                return p.ms == q.ms && p.threads == q.threads;
            });
        };
        return a.when == b.when && a.mapWidth == b.mapWidth && a.mapHeight == b.mapHeight && a.generations == b.generations
               && a.identical == b.identical && same(a.with, b.with) && same(a.without, b.without) && a.animals == b.animals;
    }

    /// Un dossier neuf dans le dossier temporaire, effacé à la fin du test.
    struct TempFolder {
        std::filesystem::path path;
        TempFolder() {
            std::mt19937_64 rng{std::random_device{}()};
            path = std::filesystem::temp_directory_path() / std::format("ecosim_history_test_{}", rng());
            std::filesystem::create_directories(path);
        }
        ~TempFolder() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
        std::string File(const std::string& name) const { return (path / name).string(); }
    };

    BenchmarkRecord Record(const std::int64_t when) {
        BenchmarkRecord record = MakeRecord(Finished(), when);
        // Des durées qui ne tombent pas juste en binaire : elles doivent revenir exactement du fichier.
        record.with[1].ms = 0.1 + 0.2;
        record.without[2].ms = 1.0 / 3.0;
        return record;
    }
}

TEST_CASE("Un bilan gardé redonne le même bilan à l'écran", "[history]") {
    const Benchmark original = Finished({10.0, 12.5, 9.0}, {30.0, 33.0, 31.5});
    const BenchmarkRecord record = MakeRecord(original, 1700000000);
    REQUIRE(record.mapWidth == 30);
    REQUIRE(record.mapHeight == 20);
    REQUIRE(record.generations == 3);
    const Benchmark shown = ToBenchmark(record);
    REQUIRE(shown.phase == BenchmarkPhase::Finished);
    REQUIRE(BenchmarkVerdict(shown) == BenchmarkVerdict(original));
    REQUIRE(BenchmarkStatus(shown, 0) == BenchmarkStatus(original, 0));
    const std::vector<ReportLine> expected = ReportLines(original);
    const std::vector<ReportLine> lines = ReportLines(shown);
    REQUIRE(lines.size() == expected.size());
    for (std::size_t i = 0; i < lines.size(); ++i) {
        REQUIRE(lines[i].label == expected[i].label);
        REQUIRE(lines[i].with == expected[i].with);
        REQUIRE(lines[i].without == expected[i].without);
    }
    REQUIRE(shown.animals == original.animals);
    REQUIRE(shown.settings.mapWidth == 30);
}

TEST_CASE("La conclusion courte dit lequel est le plus rapide", "[history]") {
    REQUIRE(ShortVerdict(Finished()) == "x3.0 plus rapide");
    REQUIRE(ShortVerdict(Finished({30.0, 30.0}, {10.0, 10.0})) == "x3.0 plus lent");
    REQUIRE(ShortVerdict(Finished({10.0, 10.0}, {10.2, 10.2})) == "à peu près égal");
    REQUIRE(ShortVerdict(Finished({}, {10.0})) == "aucune mesure");
    // Tant que le test n'est pas fini, il n'y a pas de conclusion.
    Benchmark running = Finished();
    running.phase = BenchmarkPhase::WithoutWorkers;
    REQUIRE(ShortVerdict(running).empty());
}

TEST_CASE("Une ligne de la liste résume le test", "[history]") {
    const HistoryRow row = DescribeRecord(MakeRecord(Finished(), 1700000000));
    REQUIRE(row.map == "30 × 20");
    REQUIRE(row.generations == "3");
    REQUIRE(row.with == "30.0 ms");
    REQUIRE(row.without == "90.0 ms");
    REQUIRE(row.verdict == "x3.0 plus rapide");
    REQUIRE(row.outcome == "identiques");
    BenchmarkRecord different = MakeRecord(Finished(), 1700000000);
    different.identical = false;
    REQUIRE(DescribeRecord(different).outcome == "DIFFÉRENTES");
    // « 2023-11-14 22:13 » en UTC ; l'heure locale ne change que l'heure, parfois le jour.
    const std::string when = FormatWhen(1700000000);
    REQUIRE(when.size() == 16);
    REQUIRE(when[4] == '-');
    REQUIRE(when[7] == '-');
    REQUIRE(when[10] == ' ');
    REQUIRE(when[13] == ':');
    REQUIRE(when.substr(0, 4) == "2023");
}

TEST_CASE("L'historique ne garde que les derniers tests", "[history]") {
    BenchmarkHistory history;
    for (std::int64_t i = 0; i < static_cast<std::int64_t>(MaxHistoryRecords) + 5; ++i) history.Add(Record(1000 + i));
    REQUIRE(history.Records().size() == MaxHistoryRecords);
    REQUIRE(history.Records().front().when == 1005);
    REQUIRE(history.Records().back().when == 1000 + static_cast<std::int64_t>(MaxHistoryRecords) + 4);
    // Sans fichier, l'historique n'est gardé qu'en mémoire : écrire ne fait rien et réussit.
    REQUIRE(history.Save());
}

TEST_CASE("Les bilans écrits dans le fichier reviennent à l'identique", "[history]") {
    const TempFolder folder;
    const std::string file = folder.File("benchmarks.txt");
    {
        BenchmarkHistory history{file};
        REQUIRE(history.Records().empty());
        history.Add(Record(1700000000));
        BenchmarkRecord second = Record(1700003600);
        second.identical = false;
        second.generations = 50;
        history.Add(second);
        REQUIRE(history.Save());
    }
    const BenchmarkHistory reloaded{file};
    REQUIRE(reloaded.Records().size() == 2);
    REQUIRE(SameRecord(reloaded.Records()[0], Record(1700000000)));
    REQUIRE_FALSE(reloaded.Records()[1].identical);
    REQUIRE(reloaded.Records()[1].generations == 50);
    REQUIRE(reloaded.Records()[1].with[1].ms == 0.1 + 0.2);
    // Le fichier provisoire n'est pas laissé.
    REQUIRE_FALSE(std::filesystem::exists(file + ".tmp"));
}

TEST_CASE("Le dossier du fichier est créé au besoin", "[history]") {
    const TempFolder folder;
    const std::string file = (folder.path / "a" / "b" / "benchmarks.txt").string();
    BenchmarkHistory history{file};
    history.Add(Record(5));
    REQUIRE(history.Save());
    REQUIRE(BenchmarkHistory{file}.Records().size() == 1);
}

TEST_CASE("Un fichier absent ou abîmé n'empêche pas de démarrer", "[history]") {
    const TempFolder folder;
    REQUIRE(BenchmarkHistory{folder.File("absent.txt")}.Records().empty());

    // Un fichier qui n'est pas le nôtre est ignoré.
    {
        std::ofstream out{folder.File("autre.txt")};
        out << "Autre chose\ntest 1 2 3\n";
    }
    REQUIRE(BenchmarkHistory{folder.File("autre.txt")}.Records().empty());

    // Un fichier coupé garde les bilans complets lus avant la coupure.
    const std::string file = folder.File("benchmarks.txt");
    {
        BenchmarkHistory history{file};
        history.Add(Record(10));
        history.Add(Record(20));
        REQUIRE(history.Save());
    }
    std::string content;
    {
        std::ifstream in{file};
        content.assign(std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{});
    }
    {
        std::ofstream out{file, std::ios::trunc};
        out << content.substr(0, content.size() - 20);
    }
    const BenchmarkHistory damaged{file};
    REQUIRE(damaged.Records().size() == 1);
    REQUIRE(damaged.Records()[0].when == 10);

    // Une longueur énorme et fausse ne réserve pas de mémoire : le bilan est refusé.
    {
        std::ofstream out{file, std::ios::trunc};
        out << "EcoSim-benchmarks 1\ntest 1 30 20 3 1\nwith 99999999999 1\n";
    }
    REQUIRE(BenchmarkHistory{file}.Records().empty());
}

TEST_CASE("Écrire dans un endroit impossible échoue sans planter", "[history]") {
    const TempFolder folder;
    // Le « dossier » du fichier est en réalité un fichier : il ne peut pas être créé.
    const std::string blocker = folder.File("bloque");
    {
        std::ofstream out{blocker};
        out << "x";
    }
    BenchmarkHistory history{(std::filesystem::path{blocker} / "benchmarks.txt").string()};
    history.Add(Record(1));
    const std::expected<void, HistoryError> saved = history.Save();
    REQUIRE_FALSE(saved.has_value());
    REQUIRE(saved.error() == HistoryError::CannotCreateFolder);
    REQUIRE_FALSE(DescribeError(saved.error()).empty());
}

TEST_CASE("Chaque cause d'échec a sa phrase", "[history]") {
    for (const HistoryError error : {HistoryError::CannotCreateFolder, HistoryError::CannotWrite, HistoryError::CannotReplace}) {
        REQUIRE_FALSE(DescribeError(error).empty());
    }
    REQUIRE(DescribeError(HistoryError::CannotWrite) != DescribeError(HistoryError::CannotReplace));
}
