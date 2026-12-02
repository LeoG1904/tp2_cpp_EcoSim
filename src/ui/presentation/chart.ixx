/**
 * @file
 * @brief Les données des graphiques de statistiques.
 */
export module ecosim.chart;

import std;
export import ecosim.stats;
import ecosim.species;

export namespace ecosim {
    /// @brief Les statistiques que l'on peut afficher.
    /// @ingroup interface
    enum class ChartMetric {
        Population, ///< Effectifs.
        Births, ///< Naissances.
        Starved, ///< Morts de faim.
        Parched, ///< Morts de soif.
        OldAge, ///< Morts de vieillesse.
        Eaten, ///< Proies mangées.
        Energy, ///< Énergie moyenne.
        Vegetation, ///< Herbe totale des prairies.
        SpeedGene, ///< Gène de vitesse moyen.
        VisionGene, ///< Gène de vue moyen.
        SizeGene ///< Gène de taille moyen.
    };
    /// @brief Nombre de statistiques de population, chacune avec sa case à cocher ; les gènes ont leur propre vue.
    /// @ingroup interface
    inline constexpr std::size_t MetricCount{8};

    /// @brief Les noms des cases à cocher, dans l'ordre de ChartMetric, sans les gènes.
    /// @ingroup interface
    [[nodiscard]] const std::vector<std::string>& MetricNames();

    /// @brief Ce que l'utilisateur a choisi d'afficher.
    /// @ingroup interface
    struct ChartSelection {
        /// @brief Graphiques affichés.
        std::array<bool, MetricCount> metrics{true, true, true, true, true, true, true, true};
        /// @brief Espèces masquées.
        PerSpecies<bool> hidden{};
        /// @brief Naissances et morts : total depuis le début, ou par génération.
        bool cumulative{true};

        /// @brief Vrai pour voir l'évolution des gènes à la place des populations.
        bool genes{false};

        /// @brief Les statistiques affichées : les trois gènes, ou les statistiques cochées.
        [[nodiscard]] std::vector<ChartMetric> VisibleMetrics() const;
    };

    /// @brief Une courbe.
    /// @ingroup interface
    struct ChartSeries {
        /// @brief Espèce ; vide pour une mesure du monde, comme l'herbe.
        std::optional<AnimalKind> species;
        /// @brief Une valeur par génération ; vide quand la mesure n'existe pas.
        std::vector<std::optional<double>> values;
    };

    /// @brief Vrai pour les naissances et les morts, les seules mesures cumulables.
    /// @ingroup interface
    [[nodiscard]] bool IsEventMetric(ChartMetric metric);
    /// @brief Le titre d'un graphique.
    /// @ingroup interface
    [[nodiscard]] std::string ChartTitle(ChartMetric metric, bool cumulative);
    /// @brief Prépare les courbes d'une statistique à partir de l'historique.
    /// @ingroup interface
    [[nodiscard]] std::vector<ChartSeries> BuildSeries(std::span<const PopulationSample> history,
                                         ChartMetric metric, const ChartSelection& selection);
    /// @brief Vrai pour les graphiques des gènes, dont l'axe est centré sur Genes::Normal.
    /// @ingroup interface
    [[nodiscard]] bool IsGeneMetric(ChartMetric metric);
    /// @brief L'écart de l'axe d'un gène de part et d'autre de Genes::Normal : 10, 20 ou 30, assez pour toutes les valeurs.
    /// @ingroup interface
    [[nodiscard]] int GeneAxisSpan(std::span<const ChartSeries> series);
    /// @brief Le haut de l'axe : un nombre rond, divisible en quatre graduations entières.
    /// @ingroup interface
    [[nodiscard]] long long AxisMaximum(std::span<const ChartSeries> series);
    /// @brief Met une valeur en texte ; « - » si elle n'existe pas.
    /// @ingroup interface
    [[nodiscard]] std::string FormatValue(ChartMetric metric, std::optional<double> value);
    /// @brief La génération la plus proche d'une position horizontale de la souris.
    /// @ingroup interface
    [[nodiscard]] std::size_t IndexAt(int x, int plotX, int plotWidth, std::size_t count);
}
