/**
 * @file
 * @brief Les saisons : leur ordre, leur durée et ce qu'elles changent à la nature.
 */
export module ecosim.season;

import std;

export namespace ecosim {
    /// @brief Les quatre saisons, dans leur ordre dans l'année. Une partie commence au printemps.
    /// @ingroup moteur
    enum class Season {
        Spring, ///< Printemps : l'herbe pousse deux fois plus vite et les naissances sont plus fréquentes.
        Summer, ///< Été : l'herbe pousse un peu plus vite que la normale.
        Autumn, ///< Automne : l'herbe ralentit et les naissances se font plus rares.
        Winter ///< Hiver : l'herbe ne pousse plus et les naissances sont deux fois plus rares.
    };

    /// @brief Les saisons, dans l'ordre de l'année.
    /// @ingroup moteur
    inline constexpr std::array<Season, 4> Seasons{Season::Spring, Season::Summer, Season::Autumn, Season::Winter};

    /// @brief Ce qu'une saison change, en pourcentage de la normale.
    ///
    /// Sur une année, la moyenne de chaque effet vaut 100 % : les saisons déplacent la nourriture et les naissances dans le temps sans en ajouter.
    /// @ingroup moteur
    struct SeasonEffects {
        /// @brief Repousse de l'herbe, en %.
        int growthPercent;
        /// @brief Chance de naissance, en %.
        int birthPercent;
    };

    /// @brief Les effets d'une saison.
    /// @ingroup moteur
    [[nodiscard]] constexpr SeasonEffects EffectsOf(const Season season) noexcept {
        switch (season) {
            case Season::Spring: return {200, 150};
            case Season::Summer: return {130, 110};
            case Season::Autumn: return {70, 90};
            case Season::Winter: return {0, 50};
        }
        return {100, 100};
    }

    /// @brief La saison d'une génération.
    /// @param generation Numéro de la génération, à partir de 1 ; la génération 0, l'état de départ, est au printemps.
    /// @param seasonLength Nombre de générations d'une saison ; 0 ou moins quand les saisons sont coupées.
    /// @return La saison, ou rien quand les saisons sont coupées.
    /// @ingroup moteur
    [[nodiscard]] std::optional<Season> SeasonAt(int generation, int seasonLength) noexcept;

    /// @brief L'herbe gagnée par une prairie à une génération, selon sa saison et la part que son sol reçoit.
    ///
    /// La repousse est répartie sur les générations en nombres entiers : sur une saison, elle vaut la repousse normale multipliée par l'effet de la saison et par la part du sol. Sans saisons ni part réduite, c'est la repousse normale.
    /// @param growth Repousse normale par génération (SimulationSettings::vegetationGrowth).
    /// @param generation Numéro de la génération, à partir de 1.
    /// @param seasonLength Nombre de générations d'une saison ; 0 ou moins quand les saisons sont coupées.
    /// @param sharePercent Part de la repousse que ce sol reçoit, en % (BiomeEffects::growthPercent).
    /// @ingroup moteur
    [[nodiscard]] int SeasonalGrowth(int growth, int generation, int seasonLength, int sharePercent = 100) noexcept;

    /// @brief La probabilité d'une portée, de 0 à 1, selon la saison.
    /// @param birthPercent Chance de naissance réglée pour l'espèce, en %.
    /// @param season Saison, ou rien quand les saisons sont coupées.
    /// @ingroup moteur
    [[nodiscard]] double SeasonalBirthChance(int birthPercent, std::optional<Season> season) noexcept;
}
