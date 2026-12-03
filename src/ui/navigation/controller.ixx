/**
 * @file
 * @brief La navigation : des entrées aux actions.
 */
export module ecosim.controller;

import std;
export import ecosim.settings_form;
export import ecosim.chart;
export import ecosim.camera;
export import ecosim.flat_view;
export import ecosim.benchmark;
export import ecosim.benchmark_history;
export import ecosim.powers;

export namespace ecosim {
    /// @brief Ce que l'utilisateur demande à l'application.
    /// @ingroup interface
    enum class UiAction {
        None, ///< Aucune action.
        StartOrRestart, ///< Démarrer, ou recommencer avec une nouvelle carte.
        TogglePause, ///< Mettre en pause ou reprendre.
        NextGeneration, ///< Avancer d'une génération pendant la pause.
        CycleSpeed, ///< Passer à la vitesse suivante.
        AddAnimal, ///< Ajouter un animal sur la carte (UiController::Placement).
        CastPower, ///< Lancer un pouvoir divin sur la carte (UiController::Cast).
        StartBenchmark, ///< Lancer, ou relancer, le test qui compare avec et sans workers.
        ResetSettings, ///< Rétablir les réglages d'origine.
        CancelExit, ///< Fermer la confirmation de sortie.
        ReturnHome, ///< Revenir à l'accueil.
        Quit ///< Fermer l'application.
    };

    /// @brief Un animal que l'utilisateur place sur la carte.
    /// @ingroup interface
    struct AnimalPlacement {
        /// @brief Espèce choisie.
        AnimalKind kind;
        /// @brief Case cliquée.
        Position cell;
    };

    /// @brief Un pouvoir divin que l'utilisateur lance sur la carte.
    /// @ingroup interface
    struct PowerCast {
        /// @brief Pouvoir choisi.
        GodPower power;
        /// @brief Case cliquée.
        Position cell;
    };

    /// @brief L'outil tenu sur la carte : une espèce à ajouter ou un pouvoir à lancer.
    /// @ingroup interface
    using MapTool = std::variant<AnimalKind, GodPower>;

    /// @brief Une touche utile à la saisie d'un réglage.
    /// @ingroup interface
    struct KeyStroke {
        /// @brief Nature de la touche : chiffre, effacement, validation ou case suivante.
        enum class Kind {
            Digit, ///< Un chiffre.
            Erase, ///< Effacer.
            Confirm, ///< Valider la saisie.
            Next ///< Valider et passer à la case suivante.
        };
        /// @brief Nature de cette touche.
        Kind kind;
        /// @brief Chiffre tapé, pour la nature Digit.
        int digit{0};
    };

    /// @brief Position de la souris, en pixels.
    /// @ingroup interface
    struct PointerPosition {
        /// @brief Abscisse, en pixels.
        int x;
        /// @brief Ordonnée, en pixels.
        int y;
    };

    /// @brief Les entrées d'une image ; chaque appui n'y figure qu'une fois.
    /// @ingroup interface
    struct RawInput {
        /// @brief Touches de saisie.
        std::vector<KeyStroke> typed;
        /// @brief Échap.
        bool escape{false};
        /// @brief Espace.
        bool space{false};
        /// @brief Tabulation.
        bool tab{false};
        /// @brief Flèche droite.
        bool right{false};
        /// @brief Flèche haut.
        bool up{false};
        /// @brief Clic gauche.
        std::optional<PointerPosition> click;
        /// @brief Position de la souris, pour le survol.
        std::optional<PointerPosition> pointer;
        /// @brief Bouton droit maintenu.
        bool rotating{false};
        /// @brief Crans de molette, positifs vers l'avant.
        int wheel{0};
    };

    /// @brief Gère tous les écrans : accueil, carte, graphiques et confirmation.
    ///
    /// Ce code ne dessine rien et ne dépend pas de Windows.
    /// @ingroup interface
    class UiController {
    public:
        /// @brief Crée le contrôleur.
        /// @param width Largeur de l'écran, en pixels.
        /// @param height Hauteur de l'écran.
        /// @param cellSize Côté d'une case de la carte de départ, qui remplit l'écran.
        /// @param history Historique des tests, pour retrouver les lignes cliquées ; il doit vivre aussi longtemps que le contrôleur. Nul : pas d'historique.
        UiController(int width, int height, int cellSize, const BenchmarkHistory* history = nullptr);

        /// @brief Traite les entrées d'une image.
        /// @param input Entrées.
        /// @param isHomeScreen Vrai sur l'accueil.
        /// @param paused Vrai si la simulation est en pause.
        /// @param settings Réglages, modifiés par la saisie sur l'accueil.
        /// @return L'action demandée.
        /// @param world Carte affichée, pour viser une case en relief ; nul sur l'accueil.
        UiAction Handle(const RawInput& input, bool isHomeScreen, bool paused,
                        SimulationSettings& settings, const World* world = nullptr);

        /// @brief Vrai si la confirmation de sortie est affichée.
        [[nodiscard]] bool IsExitDialogOpen() const noexcept;
        /// @brief Vrai sur l'écran des graphiques.
        [[nodiscard]] bool IsShowingStats() const noexcept;
        /// @brief Vrai pendant le test des workers et sur son bilan : les graphiques sont alors ceux du test.
        [[nodiscard]] bool IsBenchmarking() const noexcept;
        /// @brief La durée choisie pour le test, en générations.
        [[nodiscard]] int BenchmarkGenerations() const noexcept;
        /// @brief Affiche l'écran des graphiques, par exemple le bilan à la fin du test.
        void ShowStats();
        /// @brief Vrai sur l'écran de l'historique des tests, liste ou bilan.
        [[nodiscard]] bool IsShowingHistory() const noexcept;
        /// @brief Rang, dans BenchmarkHistory::Records, du bilan montré en détail ; vide quand c'est la liste.
        [[nodiscard]] std::optional<std::size_t> OpenedRecord() const noexcept;
        /// @brief Nombre de tests récents que la liste a fait défiler : 0 en haut, sur le plus récent.
        [[nodiscard]] std::size_t HistoryScroll() const noexcept;
        /// @brief L'historique des tests donné à la création, ou nul.
        [[nodiscard]] const BenchmarkHistory* History() const noexcept;
        /// @brief Vrai si la carte est affichée en 3D.
        [[nodiscard]] bool IsShowing3D() const noexcept;
        /// @brief La saisie en cours sur l'accueil.
        [[nodiscard]] const SettingEditor& Editor() const noexcept;
        /// @brief Les graphiques choisis.
        [[nodiscard]] const ChartSelection& Charts() const noexcept;
        /// @brief La caméra 3D.
        [[nodiscard]] const OrbitCamera& Camera() const noexcept;
        /// @brief La vue 2D : zoom et déplacement.
        [[nodiscard]] const FlatView& Flat() const noexcept;
        /// @brief La position de la souris.
        [[nodiscard]] std::optional<PointerPosition> Pointer() const noexcept;
        /// @brief La case choisie, le cas échéant.
        [[nodiscard]] std::optional<Position> SelectedCell() const noexcept;
        /// @brief L'espèce en cours d'ajout : tant qu'elle est choisie, un clic sur une prairie y place un animal.
        [[nodiscard]] std::optional<AnimalKind> PlacingKind() const noexcept;
        /// @brief L'animal demandé par le dernier clic, quand Handle a renvoyé UiAction::AddAnimal.
        [[nodiscard]] std::optional<AnimalPlacement> Placement() const noexcept;
        /// @brief Le pouvoir choisi : tant qu'il l'est, un clic sur la carte le lance.
        [[nodiscard]] std::optional<GodPower> CastingPower() const noexcept;
        /// @brief Le pouvoir demandé par le dernier clic, quand Handle a renvoyé UiAction::CastPower.
        [[nodiscard]] std::optional<PowerCast> Cast() const noexcept;
        /// @brief Vrai quand le menu déroulant des pouvoirs divins est ouvert.
        [[nodiscard]] bool IsPowerMenuOpen() const noexcept;
        /// @brief Côté du panneau d'information, pour ne pas cacher la case choisie.
        [[nodiscard]] bool IsCellPanelOnLeft() const;

    private:
        /// @brief Transmet les touches tapées à la saisie en cours.
        void Type(std::span<const KeyStroke> typed, SimulationSettings& settings);
        /// @brief Avec la souris, tourne et zoome la caméra en 3D, ou déplace et zoome la carte en 2D.
        void MoveCamera(const RawInput& input);
        /// @brief Prépare les vues avant une simulation ; elles sont conservées si la taille ne change pas.
        void PrepareViews(const SimulationSettings& settings);
        /// @brief Traite un clic sur l'accueil : case de saisie, préréglage ou bouton.
        UiAction ClickHome(PointerPosition mouse, SimulationSettings& settings);
        /// @brief Traite les entrées de l'historique des tests : Échap, molette et clics sur « Retour » ou une ligne.
        void HandleHistory(const RawInput& input);
        /// @brief Traite un clic dans la confirmation de sortie.
        UiAction ClickExitDialog(PointerPosition mouse);
        /// @brief Traite un clic pendant la simulation : commandes du temps, puis carte ou graphiques.
        UiAction ClickSimulation(PointerPosition mouse, bool paused, const World* world);
        /// @brief Traite un clic pendant le test des workers : relancer, courbes, menu ou carte.
        UiAction ClickBenchmark(PointerPosition mouse, const World* world);
        /// @brief Coche ou décoche les choix de l'écran des graphiques.
        void ClickStats(PointerPosition mouse);
        /// @brief Change de vue, recentre la caméra, choisit un outil (espèce ou pouvoir), puis l'utilise ou choisit une case.
        /// @param mouse Position du clic.
        /// @param world Carte affichée.
        /// @param menuWasOpen Vrai si le menu des pouvoirs était ouvert au moment du clic.
        /// @return UiAction::AddAnimal ou UiAction::CastPower si l'outil doit agir, UiAction::None sinon.
        UiAction ClickMap(PointerPosition mouse, const World* world, bool menuWasOpen);
        /// @brief Ouvre ou ferme le menu des pouvoirs, ou prend le pouvoir choisi dans ce menu.
        /// @param mouse Position du clic.
        /// @param menuWasOpen Vrai si le menu était ouvert au moment du clic.
        /// @return Vrai si le clic portait sur le bouton du menu ou sur un de ses choix.
        bool ClickPowerMenu(PointerPosition mouse, bool menuWasOpen);
        /// @brief Prend ou repose un animal si le clic porte sur un bouton d'ajout.
        /// @return Vrai si le clic portait sur un de ces boutons.
        bool ClickAddButton(PointerPosition mouse);
        /// @brief Prend un outil, ou le repose s'il était déjà tenu.
        void ToggleTool(MapTool chosen);
        /// @brief Utilise l'outil tenu sur une case : l'ajout ne vise qu'une prairie, un pouvoir toute la carte.
        /// @return L'action à effectuer, UiAction::None si la case ne convient pas.
        UiAction UseTool(Position cell, const World* world);

        /// @brief Largeur de l'écran, en pixels.
        int width;
        /// @brief Hauteur de l'écran, en pixels.
        int height;
        /// @brief Largeur de la carte affichée, en cases.
        int mapWidth;
        /// @brief Hauteur de la carte affichée, en cases.
        int mapHeight;
        /// @brief Saisie d'un réglage sur l'accueil.
        SettingEditor editor;
        /// @brief Vrai si la confirmation de sortie est affichée.
        bool exitDialogOpen{false};
        /// @brief Vrai sur l'écran des graphiques.
        bool showingStats{false};
        /// @brief Vrai pendant le test des workers et sur son bilan.
        bool benchmarking{false};
        /// @brief Historique des tests (référence non possédée) ; nul sans historique.
        const BenchmarkHistory* history;
        /// @brief Vrai sur l'écran de l'historique des tests.
        bool showingHistory{false};
        /// @brief Rang du bilan montré en détail ; vide quand c'est la liste.
        std::optional<std::size_t> openedRecord;
        /// @brief Nombre de tests récents que la liste a fait défiler.
        std::size_t historyScroll{0};
        /// @brief Rang de la durée du test dans BenchmarkLengths.
        std::size_t benchmarkLength{1};
        /// @brief Vrai si la carte est en 3D ; conservé d'une simulation à l'autre.
        bool showing3D{false};
        /// @brief Caméra 3D ; sa position est conservée d'une simulation à l'autre de même taille.
        OrbitCamera camera;
        /// @brief Vue 2D ; son zoom est conservé d'une simulation à l'autre de même taille.
        FlatView flat;
        /// @brief Graphiques choisis ; conservés d'une simulation à l'autre.
        ChartSelection charts;
        /// @brief Case dont le panneau est ouvert.
        std::optional<Position> selectedCell;
        /// @brief Outil tenu : espèce en cours d'ajout ou pouvoir choisi ; vide hors de ces modes.
        std::optional<MapTool> tool;
        /// @brief Vrai quand le menu des pouvoirs divins est déroulé.
        bool powerMenuOpen{false};
        /// @brief Animal demandé pendant cette image.
        std::optional<AnimalPlacement> placement;
        /// @brief Pouvoir demandé pendant cette image.
        std::optional<PowerCast> cast;
        /// @brief Dernière position connue de la souris.
        std::optional<PointerPosition> pointer;
        /// @brief Position précédente de la souris pendant un glissement au clic droit ; vide sinon.
        std::optional<PointerPosition> dragOrigin;
    };
}
