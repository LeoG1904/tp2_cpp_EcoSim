/**
 * @file
 * @brief Lecture et écriture de l'historique des tests des workers.
 */
module ecosim.benchmark_history;

import std;

namespace {
    /// @brief Première ligne du fichier : son nom et la version de son format.
    const std::string Header{"EcoSim-benchmarks 1"};

    /// @brief Plus grand nombre de valeurs qu'une liste du fichier peut annoncer : une valeur abîmée ne réserve pas une mémoire énorme.
    constexpr std::size_t MaxListLength{1'000'000};

    /// @brief Écrit une liste de mesures : son nom, sa longueur, puis chaque durée et son nombre de threads.
    void WriteSamples(std::ostream& out, const std::string_view name, const std::span<const ecosim::StepSample> samples) {
        out << name << ' ' << samples.size();
        for (const ecosim::StepSample& sample : samples) out << ' ' << std::format("{}", sample.ms) << ' ' << sample.threads;
        out << '\n';
    }

    /// @brief Lit une liste de mesures écrite par WriteSamples.
    /// @return Faux si la liste est incomplète ou n'a pas le nom attendu.
    bool ReadSamples(std::istream& in, const std::string_view name, std::vector<ecosim::StepSample>& samples) {
        std::string label;
        std::size_t count = 0;
        if (!(in >> label >> count) || label != name || count > MaxListLength) return false;
        samples.clear();
        samples.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            ecosim::StepSample sample;
            if (!(in >> sample.ms >> sample.threads)) return false;
            samples.push_back(sample);
        }
        return true;
    }

    /// @brief Écrit un bilan : une ligne de tête, trois listes, puis « end ».
    void WriteRecord(std::ostream& out, const ecosim::BenchmarkRecord& record) {
        out << "test " << record.when << ' ' << record.mapWidth << ' ' << record.mapHeight << ' ' << record.generations
            << ' ' << (record.identical ? 1 : 0) << '\n';
        WriteSamples(out, "with", record.with);
        WriteSamples(out, "without", record.without);
        out << "animals " << record.animals.size();
        for (const std::size_t count : record.animals) out << ' ' << count;
        out << "\nend\n";
    }

    /// @brief Lit un bilan écrit par WriteRecord.
    /// @return Faux si le bilan est incomplet ou abîmé.
    bool ReadRecord(std::istream& in, ecosim::BenchmarkRecord& record) {
        std::string label;
        int identical = 0;
        if (!(in >> label) || label != "test") return false;
        if (!(in >> record.when >> record.mapWidth >> record.mapHeight >> record.generations >> identical)) return false;
        record.identical = identical != 0;
        if (!ReadSamples(in, "with", record.with) || !ReadSamples(in, "without", record.without)) return false;
        std::size_t count = 0;
        if (!(in >> label >> count) || label != "animals" || count > MaxListLength) return false;
        record.animals.assign(count, 0);
        for (std::size_t& animals : record.animals) {
            if (!(in >> animals)) return false;
        }
        return (in >> label) && label == "end";
    }
}

namespace ecosim {
    BenchmarkRecord MakeRecord(const Benchmark& benchmark, const std::int64_t when) {
        return {when, benchmark.settings.mapWidth, benchmark.settings.mapHeight, benchmark.generations,
                benchmark.identical, benchmark.with, benchmark.without, benchmark.animals};
    }

    Benchmark ToBenchmark(const BenchmarkRecord& record) {
        Benchmark benchmark{DefaultSettings(record.mapWidth, record.mapHeight), 0, record.generations};
        benchmark.phase = BenchmarkPhase::Finished;
        benchmark.with = record.with;
        benchmark.without = record.without;
        benchmark.animals = record.animals;
        benchmark.identical = record.identical;
        return benchmark;
    }

    std::string FormatWhen(const std::int64_t when) {
        const std::time_t time = static_cast<std::time_t>(when);
        const std::tm* local = std::localtime(&time);
        if (!local) return "date inconnue";
        return std::format("{:04}-{:02}-{:02} {:02}:{:02}", local->tm_year + 1900, local->tm_mon + 1, local->tm_mday,
                           local->tm_hour, local->tm_min);
    }

    HistoryRow DescribeRecord(const BenchmarkRecord& record) {
        const Benchmark benchmark = ToBenchmark(record);
        return {FormatWhen(record.when),
                std::format("{} × {}", record.mapWidth, record.mapHeight),
                std::to_string(record.with.size()),
                FormatDuration(Summarize(record.with).totalMs),
                FormatDuration(Summarize(record.without).totalMs),
                ShortVerdict(benchmark),
                record.identical ? "identiques" : "DIFFÉRENTES"};
    }

    BenchmarkHistory::BenchmarkHistory(std::string file) : file{std::move(file)} { Load(); }

    const std::vector<BenchmarkRecord>& BenchmarkHistory::Records() const noexcept { return records; }

    void BenchmarkHistory::Add(BenchmarkRecord record) {
        records.push_back(std::move(record));
        if (records.size() > MaxHistoryRecords) {
            records.erase(records.begin(), records.begin() + static_cast<std::ptrdiff_t>(records.size() - MaxHistoryRecords));
        }
    }

    void BenchmarkHistory::Load() {
        if (file.empty()) return;
        std::ifstream in{std::filesystem::path{file}};
        std::string first;
        if (!in || !std::getline(in, first) || first != Header) return;
        BenchmarkRecord record;
        while (ReadRecord(in, record)) {
            records.push_back(std::move(record));
            record = {};
        }
        if (records.size() > MaxHistoryRecords) {
            records.erase(records.begin(), records.begin() + static_cast<std::ptrdiff_t>(records.size() - MaxHistoryRecords));
        }
    }

    std::string DescribeError(const HistoryError error) {
        switch (error) {
            case HistoryError::CannotCreateFolder: return "le dossier du fichier ne peut pas être créé";
            case HistoryError::CannotWrite: return "le fichier ne peut pas être écrit";
            case HistoryError::CannotReplace: return "l'ancien fichier ne peut pas être remplacé";
        }
        return "erreur inconnue";
    }

    std::expected<void, HistoryError> BenchmarkHistory::Save() const {
        if (file.empty()) return {};
        const std::filesystem::path path{file};
        std::error_code failure;
        if (path.has_parent_path()) {
            std::filesystem::create_directories(path.parent_path(), failure);
            if (failure) return std::unexpected{HistoryError::CannotCreateFolder};
        }
        // Le nouveau fichier est écrit à côté, puis prend la place de l'ancien : une coupure ne laisse pas un fichier à moitié écrit.
        std::filesystem::path temporary = path;
        temporary += ".tmp";
        {
            std::ofstream out{temporary, std::ios::trunc};
            out << Header << '\n';
            for (const BenchmarkRecord& record : records) WriteRecord(out, record);
            out.flush();
            if (!out) return std::unexpected{HistoryError::CannotWrite};
        }
        std::filesystem::rename(temporary, path, failure);
        if (failure) return std::unexpected{HistoryError::CannotReplace};
        return {};
    }

    std::string DefaultHistoryFile() {
        const char* appData = std::getenv("APPDATA");
        if (appData && *appData) return std::string{appData} + "/EcoSim/benchmarks.txt";
        return "benchmarks.txt";
    }
}
