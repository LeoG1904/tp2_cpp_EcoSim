/**
 * @file
 * @brief Le test qui compare le temps de calcul avec et sans workers : son déroulement et son bilan.
 */
export module ecosim.benchmark;

import std;
export import ecosim.runner;

export namespace ecosim {
    /// @brief Les durées proposées pour le test, en générations.
    /// @ingroup interface
    inline constexpr std::array<int, 5> BenchmarkLengths{50, 100, 200, 500, 1000};
    /// @brief Vitesse à laquelle les deux parties du test sont jouées.
    /// @ingroup interface
    inline constexpr int BenchmarkSpeed{10};
    /// @brief Temps laissé à une génération à la vitesse BenchmarkSpeed, en millisecondes : au-delà, la vitesse n'est pas tenue.
    /// @ingroup interface
    inline constexpr double BenchmarkBudgetMs{1000.0 / BenchmarkSpeed};

    /// @brief L'avancement du test.
    /// @ingroup interface
    enum class BenchmarkPhase {
        WithWorkers, ///< Première partie, avec les workers.
        WithoutWorkers, ///< Seconde partie, sans eux.
        Finished ///< Les deux parties sont jouées.
    };

    /// @brief Le résumé des temps de calcul d'une partie.
    /// @ingroup interface
    struct LatencyReport {
        /// @brief Nombre de générations mesurées ; les autres valeurs sont nulles quand il n'y en a aucune.
        int steps{0};
        /// @brief Temps de calcul cumulé, en millisecondes.
        double totalMs{0.0};
        /// @brief Temps moyen d'une génération, en millisecondes.
        double averageMs{0.0};
        /// @brief La moitié des générations ont pris au plus ce temps, en millisecondes.
        double medianMs{0.0};
        /// @brief 95 générations sur 100 ont pris au plus ce temps, en millisecondes.
        double percentile95Ms{0.0};
        /// @brief Génération la plus rapide, en millisecondes.
        double minimumMs{0.0};
        /// @brief Génération la plus lente, en millisecondes.
        double maximumMs{0.0};
        /// @brief Nombre de générations plus longues que BenchmarkBudgetMs.
        int overBudget{0};
        /// @brief Plus grand nombre de threads sollicités à la fois, thread de calcul compris.
        std::size_t threads{0};
    };

    /// @brief Résume les mesures d'une partie.
    /// @param samples Une mesure par génération.
    /// @ingroup interface
    [[nodiscard]] LatencyReport Summarize(std::span<const StepSample> samples);

    /// @brief Vrai si deux photos décrivent exactement la même partie : historique des populations et état des animaux.
    /// @ingroup interface
    [[nodiscard]] bool SameOutcome(const SimulationSnapshot& first, const SimulationSnapshot& second);

    /// @brief Le test en cours : la même partie jouée avec les workers, puis sans.
    ///
    /// Il ne calcule rien lui-même : il reçoit les mesures du thread de calcul.
    /// @ingroup interface
    struct Benchmark {
        /// @brief Réglages choisis ; l'usage des workers dépend de la partie en cours.
        SimulationSettings settings;
        /// @brief Graine commune aux deux parties.
        std::uint32_t seed{0};
        /// @brief Nombre de générations demandé pour chaque partie.
        int generations{BenchmarkLengths[1]};
        /// @brief Avancement du test.
        BenchmarkPhase phase{BenchmarkPhase::WithWorkers};
        /// @brief Mesures de la partie avec les workers, une par génération.
        std::vector<StepSample> with{};
        /// @brief Mesures de la partie sans workers.
        std::vector<StepSample> without{};
        /// @brief Nombre d'animaux après chaque génération de la première partie.
        std::vector<std::size_t> animals{};
        /// @brief Dernière photo de la première partie, gardée jusqu'à la comparaison.
        std::shared_ptr<const SimulationSnapshot> withEnd{};
        /// @brief Vrai si les deux parties se sont déroulées à l'identique ; n'a de sens qu'à la fin.
        bool identical{false};

        /// @brief Les réglages de la partie en cours : avec les workers pendant la première, sans pendant la seconde.
        [[nodiscard]] SimulationSettings PhaseSettings() const;
        /// @brief Vrai quand la partie en cours a joué toutes ses générations, ou qu'il n'y reste plus aucun animal.
        [[nodiscard]] bool IsRunOver(const SimulationSnapshot& snapshot) const;
        /// @brief Range les mesures de la partie en cours. Sans effet quand le test est fini.
        /// @param samples Toutes les mesures de la partie depuis son début.
        /// @param snapshot Dernière photo de la partie.
        void Record(std::vector<StepSample> samples, const SimulationSnapshot& snapshot);
        /// @brief Passe de la première partie à la seconde, ou termine le test en comparant les deux.
        /// @param last Photo finale de la partie qui s'achève.
        void EndRun(std::shared_ptr<const SimulationSnapshot> last);
    };

    /// @brief Une ligne du tableau de bilan.
    /// @ingroup interface
    struct ReportLine {
        /// @brief Nom de la mesure.
        std::string label;
        /// @brief Valeur avec les workers ; « - » tant qu'elle manque.
        std::string with;
        /// @brief Valeur sans workers ; « - » tant qu'elle manque.
        std::string without;
    };

    /// @brief Les lignes du tableau de bilan, dans l'ordre d'affichage.
    /// @ingroup interface
    [[nodiscard]] std::vector<ReportLine> ReportLines(const Benchmark& benchmark);
    /// @brief L'avancement du test en une phrase.
    /// @param benchmark Test.
    /// @param generation Génération atteinte par la partie en cours.
    /// @ingroup interface
    [[nodiscard]] std::string BenchmarkStatus(const Benchmark& benchmark, int generation);
    /// @brief La conclusion : lequel des deux calcule le plus vite, et de combien. Vide tant que le test n'est pas fini.
    /// @ingroup interface
    [[nodiscard]] std::string BenchmarkVerdict(const Benchmark& benchmark);
    /// @brief La conclusion en quelques mots, pour une liste : « x2.3 plus rapide », « x1.4 plus lent » ou « à peu près égal ». Vide tant que le test n'est pas fini.
    /// @ingroup interface
    [[nodiscard]] std::string ShortVerdict(const Benchmark& benchmark);
    /// @brief Une durée en texte ; au-delà d'une seconde, elle est donnée en secondes.
    /// @param milliseconds Durée, en millisecondes.
    /// @ingroup interface
    [[nodiscard]] std::string FormatDuration(double milliseconds);
    /// @brief Les temps de calcul d'une partie, une valeur par génération.
    /// @ingroup interface
    [[nodiscard]] std::vector<double> Latencies(std::span<const StepSample> samples);
    /// @brief Les temps de calcul cumulés d'une partie, en millisecondes.
    /// @ingroup interface
    [[nodiscard]] std::vector<double> CumulatedMs(std::span<const StepSample> samples);
}
