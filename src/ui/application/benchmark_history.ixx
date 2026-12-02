/**
 * @file
 * @brief L'historique des tests des workers : leurs bilans, gardés d'un lancement à l'autre.
 */
export module ecosim.benchmark_history;

import std;
export import ecosim.benchmark;

export namespace ecosim {
    /// @brief Nombre maximal de bilans gardés : au-delà, le plus ancien est oublié.
    /// @ingroup interface
    inline constexpr std::size_t MaxHistoryRecords{30};

    /// @brief Le bilan d'un test fini, tel qu'il est gardé : ce qu'il faut pour le revoir, sans les réglages complets de la partie.
    /// @ingroup interface
    struct BenchmarkRecord {
        /// @brief Moment où le test s'est terminé, en secondes depuis le 1er janvier 1970 (UTC).
        std::int64_t when{0};
        /// @brief Largeur de la carte, en cases.
        int mapWidth{0};
        /// @brief Hauteur de la carte, en cases.
        int mapHeight{0};
        /// @brief Nombre de générations demandé pour chaque partie.
        int generations{0};
        /// @brief Vrai si les deux parties se sont déroulées à l'identique.
        bool identical{false};
        /// @brief Mesures de la partie avec les workers, une par génération.
        std::vector<StepSample> with;
        /// @brief Mesures de la partie sans workers.
        std::vector<StepSample> without;
        /// @brief Nombre d'animaux après chaque génération.
        std::vector<std::size_t> animals;
    };

    /// @brief Garde le bilan d'un test fini.
    /// @param benchmark Test, dont la phase est BenchmarkPhase::Finished.
    /// @param when Moment de la fin du test, en secondes depuis 1970 (UTC).
    /// @ingroup interface
    [[nodiscard]] BenchmarkRecord MakeRecord(const Benchmark& benchmark, std::int64_t when);

    /// @brief Refait, d'après un bilan gardé, un test fini que les écrans de bilan savent montrer.
    ///
    /// Les réglages de la carte ne sont pas gardés : seules sa taille et les mesures sont celles du test d'origine.
    /// @param record Bilan gardé.
    /// @ingroup interface
    [[nodiscard]] Benchmark ToBenchmark(const BenchmarkRecord& record);

    /// @brief Une date et une heure à l'heure locale : « 2026-12-02 14:35 ».
    /// @param when Moment, en secondes depuis 1970 (UTC).
    /// @ingroup interface
    [[nodiscard]] std::string FormatWhen(std::int64_t when);

    /// @brief Une ligne de la liste des tests, déjà mise en texte.
    /// @ingroup interface
    struct HistoryRow {
        /// @brief Date et heure de la fin du test.
        std::string when;
        /// @brief Taille de la carte, par exemple « 100 × 100 ».
        std::string map;
        /// @brief Nombre de générations de chaque partie réellement jouées.
        std::string generations;
        /// @brief Temps de calcul total avec les workers.
        std::string with;
        /// @brief Temps de calcul total sans les workers.
        std::string without;
        /// @brief La conclusion en quelques mots (ShortVerdict).
        std::string verdict;
        /// @brief « identiques » si les deux parties se sont déroulées à l'identique, « DIFFÉRENTES » sinon.
        std::string outcome;
    };

    /// @brief Pourquoi l'historique n'a pas pu être écrit dans son fichier.
    /// @ingroup interface
    enum class HistoryError {
        CannotCreateFolder, ///< Le dossier du fichier n'a pas pu être créé.
        CannotWrite, ///< Le fichier provisoire n'a pas pu être écrit en entier.
        CannotReplace ///< Le fichier provisoire n'a pas pu prendre la place de l'ancien.
    };

    /// @brief La cause d'un échec, en une phrase pour l'utilisateur.
    /// @param error Cause de l'échec.
    /// @ingroup interface
    [[nodiscard]] std::string DescribeError(HistoryError error);

    /// @brief Met un bilan gardé en texte, pour une ligne de la liste.
    /// @param record Bilan gardé.
    /// @ingroup interface
    [[nodiscard]] HistoryRow DescribeRecord(const BenchmarkRecord& record);

    /// @brief Les bilans des tests déjà faits, du plus ancien au plus récent, et le fichier qui les garde.
    ///
    /// Le fichier est lu à la création de l'objet, et réécrit par Save. Un fichier absent ou abîmé donne une liste vide, ou la partie lisible : il n'empêche jamais de démarrer.
    /// @ingroup interface
    class BenchmarkHistory {
    public:
        /// @brief Crée l'historique et lit le fichier s'il existe.
        /// @param file Chemin du fichier, en texte ; vide pour un historique gardé seulement en mémoire.
        explicit BenchmarkHistory(std::string file = {});

        /// @brief Les bilans, du plus ancien au plus récent.
        [[nodiscard]] const std::vector<BenchmarkRecord>& Records() const noexcept;
        /// @brief Ajoute un bilan ; au-delà de MaxHistoryRecords, le plus ancien est oublié.
        /// @param record Bilan à garder.
        void Add(BenchmarkRecord record);
        /// @brief Écrit le fichier, en créant son dossier au besoin. L'ancien fichier reste intact tant que le nouveau n'est pas complet.
        /// @return Rien si le fichier est écrit ou s'il n'y a pas de fichier ; sinon la cause de l'échec.
        [[nodiscard]] std::expected<void, HistoryError> Save() const;

    private:
        /// @brief Lit le fichier ; garde les bilans complets lus avant une éventuelle erreur.
        void Load();

        /// @brief Chemin du fichier ; vide pour un historique en mémoire seulement.
        std::string file;
        /// @brief Les bilans, du plus ancien au plus récent.
        std::vector<BenchmarkRecord> records;
    };

    /// @brief Le fichier de l'historique : EcoSim/benchmarks.txt dans le dossier des données de l'utilisateur (APPDATA), ou benchmarks.txt dans le dossier courant s'il est inconnu.
    /// @ingroup interface
    [[nodiscard]] std::string DefaultHistoryFile();
}
