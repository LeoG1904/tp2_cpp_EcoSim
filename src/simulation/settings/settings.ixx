/**
 * @file
 * @brief Les réglages d'une simulation et les préréglages.
 */
export module ecosim.settings;

import std;
export import ecosim.species;

export namespace ecosim {
    /// @brief Les réglages d'une espèce.
    /// @ingroup moteur
    struct SpeciesSettings {
        /// @brief Nombre d'animaux au départ.
        int initialCount{0};
        /// @brief Chance de naissance et instinct.
        AnimalOptions options{};

        /// @brief Vrai si les deux valeurs sont identiques.
        bool operator==(const SpeciesSettings&) const = default;
    };

    /// @brief Les valeurs d'origine de chaque espèce, d'après le catalogue.
    /// @ingroup moteur
    [[nodiscard]] PerSpecies<SpeciesSettings> DefaultSpeciesSettings();

    /// @brief Plus petite largeur et plus petite hauteur d'une carte, en cases.
    /// @ingroup moteur
    inline constexpr int MinMapSize{10};
    /// @brief Plus grande valeur que la saisie accepte pour une taille ou un nombre d'animaux.
    ///
    /// Ce n'est pas une taille garantie : la mémoire et le temps de calcul s'épuisent bien avant.
    /// @ingroup moteur
    inline constexpr int InputLimit{999999};
    /// @brief Les durées de saison proposées à l'accueil, en générations ; 0 coupe les saisons.
    /// @ingroup moteur
    inline constexpr std::array<int, 4> SeasonLengths{0, 10, 25, 50};

    /// @brief Tous les réglages d'une simulation.
    /// @ingroup moteur
    struct SimulationSettings {
        /// @brief Largeur de la carte, en cases.
        int mapWidth{42};
        /// @brief Hauteur de la carte, en cases.
        int mapHeight{26};
        /// @brief Part d'eau, en %.
        int waterPercent{10};
        /// @brief Part d'obstacles, en %.
        int obstaclePercent{10};
        /// @brief Palier le plus haut de la carte ; 0 donne une carte plate.
        int reliefLevels{8};
        /// @brief Vrai pour que la carte soit une île entourée par la mer ; les parts d'eau et d'obstacles portent alors sur la terre.
        bool islandEnabled{true};
        /// @brief Herbe gagnée par prairie à chaque génération.
        int vegetationGrowth{1};
        /// @brief Nombre de générations d'une saison (ecosim::Season) ; 0 sans saisons. Une année fait quatre saisons.
        int seasonLength{0};
        /// @brief Vrai pour que la carte compte des forêts, des déserts et des marais (ecosim::Biome).
        bool biomesEnabled{false};
        /// @brief Vrai pour que les animaux aient soif ; sans eau accessible, ils finissent par mourir de soif.
        bool thirstEnabled{true};
        /// @brief Vrai pour que les animaux aient des gènes différents et les transmettent ; faux pour qu'ils soient tous à la valeur de leur espèce.
        bool geneticsEnabled{true};
        /// @brief Vrai pour répartir le calcul entre plusieurs threads, faux pour un seul. La partie est identique : seule la vitesse change.
        bool workersEnabled{true};
        /// @brief Réglages de chaque espèce.
        PerSpecies<SpeciesSettings> species{DefaultSpeciesSettings()};

        /// @brief Vrai si les deux valeurs sont identiques.
        bool operator==(const SimulationSettings&) const = default;
    };

    /// @brief Scénarios prêts à l'emploi : équilibre, famine et invasion.
    /// @ingroup moteur
    enum class Preset {
        Balance, ///< Vise la coexistence des quatre espèces, sur une carte d'environ 42 × 26.
        Famine, ///< L'herbe ne repousse plus.
        Invasion ///< Les loups arrivent en masse.
    };
    /// @brief Les préréglages, dans l'ordre des boutons.
    /// @ingroup moteur
    inline constexpr std::array<Preset, 3> Presets{Preset::Balance, Preset::Famine, Preset::Invasion};

    /// @brief Réglages de l'application pour une carte de cette taille.
    ///
    /// Les populations de départ suivent la taille ; fuite et meutes sont activées.
    /// @ingroup moteur
    [[nodiscard]] SimulationSettings DefaultSettings(int width, int height);
    /// @brief Réglages d'un scénario pour une carte de cette taille.
    /// @ingroup moteur
    [[nodiscard]] SimulationSettings PresetSettings(Preset preset, int width, int height);
    /// @brief Vrai si les deux réglages décrivent la même partie : tout est identique, sauf éventuellement l'usage des workers.
    /// @ingroup moteur
    [[nodiscard]] bool SameScenario(const SimulationSettings& a, SimulationSettings b);
    /// @brief Change la taille de la carte et adapte les populations de départ à sa surface.
    ///
    /// Un préréglage encore intact reste actif, recalculé pour la nouvelle taille. Sinon les nombres d'animaux sont recalculés et les autres réglages conservés. Sans changement de taille, rien n'est modifié.
    /// @ingroup moteur
    void ResizeMap(SimulationSettings& settings, int width, int height);
}
