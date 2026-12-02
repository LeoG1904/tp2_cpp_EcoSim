/**
 * @file
 * @brief Calcul du bilan et enchaînement des deux parties du test.
 */
module ecosim.benchmark;

import std;

namespace {
    /// @brief Le nombre total d'animaux d'une mesure de population.
    std::size_t Total(const ecosim::PopulationSample& sample) {
        std::size_t total = 0;
        for (const ecosim::SpeciesSample& species : sample.species.values) total += species.population;
        return total;
    }

    /// @brief La comparaison de deux parties : laquelle calcule le plus vite, et de combien.
    struct Comparison {
        /// @brief Faux si une des parties n'a aucune génération mesurée.
        bool measured;
        /// @brief Vrai si la partie avec workers est la plus rapide.
        bool faster;
        /// @brief Rapport entre la plus lente et la plus rapide, au moins 1.
        double ratio;
        /// @brief Vrai si l'écart est sous 5 % : il ne se distingue pas des variations d'une mesure à l'autre.
        bool similar;
    };

    /// @brief Compare les deux parties d'un test par leur temps de calcul total.
    Comparison Compare(const ecosim::LatencyReport& with, const ecosim::LatencyReport& without) {
        if (with.totalMs <= 0.0 || without.totalMs <= 0.0) return {false, false, 1.0, false};
        const bool faster = with.totalMs <= without.totalMs;
        const double ratio = faster ? without.totalMs / with.totalMs : with.totalMs / without.totalMs;
        return {true, faster, ratio, ratio < 1.05};
    }
}

namespace ecosim {
    std::string FormatDuration(const double milliseconds) {
        if (milliseconds >= 1000.0) return std::format("{:.2f} s", milliseconds / 1000.0);
        return std::format("{:.1f} ms", milliseconds);
    }

    LatencyReport Summarize(const std::span<const StepSample> samples) {
        LatencyReport report;
        if (samples.empty()) return report;
        std::vector<double> sorted = Latencies(samples);
        std::ranges::sort(sorted);
        const std::size_t count = sorted.size();
        report.steps = static_cast<int>(count);
        report.totalMs = std::accumulate(sorted.begin(), sorted.end(), 0.0);
        report.averageMs = report.totalMs / static_cast<double>(count);
        report.medianMs = count % 2 == 1 ? sorted[count / 2] : (sorted[count / 2 - 1] + sorted[count / 2]) / 2.0;
        // Rang le plus proche : la plus petite mesure qui couvre au moins 95 % des générations.
        report.percentile95Ms = sorted[(count * 95 + 99) / 100 - 1];
        report.minimumMs = sorted.front();
        report.maximumMs = sorted.back();
        report.overBudget = static_cast<int>(std::ranges::count_if(sorted, [](const double ms) {
            return ms > BenchmarkBudgetMs;
        }));
        for (const StepSample& sample : samples) report.threads = std::max(report.threads, sample.threads);
        return report;
    }

    bool SameOutcome(const SimulationSnapshot& first, const SimulationSnapshot& second) {
        if (first.generation != second.generation || first.history.size() != second.history.size()
            || first.animals.size() != second.animals.size()) {
            return false;
        }
        for (std::size_t i = 0; i < first.history.size(); ++i) {
            if (first.history[i].vegetation != second.history[i].vegetation) return false;
            for (std::size_t k = 0; k < SpeciesCount; ++k) {
                if (first.history[i].species.values[k].population
                    != second.history[i].species.values[k].population) {
                    return false;
                }
            }
        }
        for (std::size_t i = 0; i < first.animals.size(); ++i) {
            const AnimalSnapshot& a = first.animals[i];
            const AnimalSnapshot& b = second.animals[i];
            if (a.id != b.id || a.energy != b.energy || a.hydration != b.hydration || a.path != b.path) return false;
        }
        return true;
    }

    SimulationSettings Benchmark::PhaseSettings() const {
        SimulationSettings result = settings;
        result.workersEnabled = phase == BenchmarkPhase::WithWorkers ? 1 : 0;
        return result;
    }

    bool Benchmark::IsRunOver(const SimulationSnapshot& snapshot) const {
        return snapshot.generation >= generations || snapshot.IsFinished();
    }

    void Benchmark::Record(std::vector<StepSample> samples, const SimulationSnapshot& snapshot) {
        if (phase == BenchmarkPhase::Finished) return;
        if (phase == BenchmarkPhase::WithoutWorkers) {
            without = std::move(samples);
            return;
        }
        with = std::move(samples);
        // La génération 0 n'a pas de temps de calcul : les courbes commencent à la première.
        animals.clear();
        for (std::size_t i = 1; i < snapshot.history.size(); ++i) animals.push_back(Total(snapshot.history[i]));
    }

    void Benchmark::EndRun(std::shared_ptr<const SimulationSnapshot> last) {
        if (phase == BenchmarkPhase::WithWorkers) {
            withEnd = std::move(last);
            phase = BenchmarkPhase::WithoutWorkers;
        } else if (phase == BenchmarkPhase::WithoutWorkers) {
            identical = withEnd && last && SameOutcome(*withEnd, *last);
            // La photo n'a plus d'utilité : sur une grande carte, elle occupe de la place.
            withEnd.reset();
            phase = BenchmarkPhase::Finished;
        }
    }

    std::vector<ReportLine> ReportLines(const Benchmark& benchmark) {
        const LatencyReport with = Summarize(benchmark.with);
        const LatencyReport without = Summarize(benchmark.without);
        std::vector<ReportLine> lines;
        const auto add = [&](const std::string_view label, const auto& text) {
            lines.push_back({std::string{label}, with.steps > 0 ? text(with) : std::string{"-"},
                             without.steps > 0 ? text(without) : std::string{"-"}});
        };
        add("Générations mesurées", [](const LatencyReport& r) { return std::to_string(r.steps); });
        add("Temps de calcul total", [](const LatencyReport& r) { return FormatDuration(r.totalMs); });
        add("Latence moyenne", [](const LatencyReport& r) { return FormatDuration(r.averageMs); });
        add("Latence médiane", [](const LatencyReport& r) { return FormatDuration(r.medianMs); });
        add("95 % des générations sous", [](const LatencyReport& r) { return FormatDuration(r.percentile95Ms); });
        add("La plus rapide", [](const LatencyReport& r) { return FormatDuration(r.minimumMs); });
        add("La plus lente", [](const LatencyReport& r) { return FormatDuration(r.maximumMs); });
        add(std::format("Au-delà de {:.0f} ms (x{} non tenu)", BenchmarkBudgetMs, BenchmarkSpeed),
            [](const LatencyReport& r) { return std::to_string(r.overBudget); });
        add("Threads sollicités au plus", [](const LatencyReport& r) { return std::to_string(r.threads); });
        return lines;
    }

    std::string BenchmarkStatus(const Benchmark& benchmark, const int generation) {
        if (benchmark.phase == BenchmarkPhase::Finished) {
            const bool shortened = static_cast<int>(benchmark.with.size()) < benchmark.generations;
            return std::format("Test terminé : {} générations par partie{}   •   parties {}",
                               benchmark.with.size(), shortened ? " (plus aucun animal ensuite)" : "",
                               benchmark.identical ? "identiques" : "DIFFÉRENTES");
        }
        const bool first = benchmark.phase == BenchmarkPhase::WithWorkers;
        return std::format("Test en cours, partie {} sur 2 : {} les workers   •   génération {} sur {}   (vitesse x{})",
                           first ? 1 : 2, first ? "avec" : "sans", generation, benchmark.generations, BenchmarkSpeed);
    }

    std::string BenchmarkVerdict(const Benchmark& benchmark) {
        if (benchmark.phase != BenchmarkPhase::Finished) return {};
        const LatencyReport with = Summarize(benchmark.with);
        const LatencyReport without = Summarize(benchmark.without);
        const Comparison comparison = Compare(with, without);
        if (!comparison.measured) return "Aucune génération mesurée.";
        if (comparison.similar) return "Avec ou sans workers, le temps de calcul est à peu près le même.";
        return std::format("Avec les workers, le calcul est {:.1f} fois plus {} : {} au lieu de {}.", comparison.ratio,
                           comparison.faster ? "rapide" : "lent", FormatDuration(with.totalMs),
                           FormatDuration(without.totalMs));
    }

    std::string ShortVerdict(const Benchmark& benchmark) {
        if (benchmark.phase != BenchmarkPhase::Finished) return {};
        const Comparison comparison = Compare(Summarize(benchmark.with), Summarize(benchmark.without));
        if (!comparison.measured) return "aucune mesure";
        if (comparison.similar) return "à peu près égal";
        return std::format("x{:.1f} plus {}", comparison.ratio, comparison.faster ? "rapide" : "lent");
    }

    std::vector<double> Latencies(const std::span<const StepSample> samples) {
        std::vector<double> result;
        result.reserve(samples.size());
        for (const StepSample& sample : samples) result.push_back(sample.ms);
        return result;
    }

    std::vector<double> CumulatedMs(const std::span<const StepSample> samples) {
        std::vector<double> result;
        result.reserve(samples.size());
        double total = 0.0;
        for (const StepSample& sample : samples) {
            total += sample.ms;
            result.push_back(total);
        }
        return result;
    }
}
