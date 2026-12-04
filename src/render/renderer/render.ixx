/**
 * @file
 * @brief Le rendu Win32/GDI, Direct3D 11 et Direct2D : il dessine l'état sans le modifier.
 */
export module ecosim.render;

import std;
export import ecosim.application;
export import ecosim.window;
import ecosim.benchmark;
import ecosim.camera;
import ecosim.chart;
import ecosim.effect_painter;
import ecosim.gpu_scene;
import ecosim.flat_scene;
import ecosim.settings_form;
import ecosim.layout;
import ecosim.workers;

// Outils internes au rendu (non exportés).
namespace ecosim {
    /// @brief Texte blanc, sur la carte et les courbes.
    inline constexpr Color WhiteText{255, 255, 255};
    /// @brief Texte clair, sur l'accueil et les panneaux.
    inline constexpr Color LightText{239, 246, 242};
    /// @brief Texte secondaire de l'accueil.
    inline constexpr Color SoftText{177, 203, 198};
    /// @brief Fond d'un panneau.
    inline constexpr Color PanelColor{32, 45, 53};
    /// @brief Fond d'un bouton.
    inline constexpr Color ButtonColor{55, 64, 77};
    /// @brief Fond d'un élément choisi.
    inline constexpr Color ActiveColor{52, 96, 140};
    /// @brief Fond du bouton qui lance ou confirme.
    inline constexpr Color ConfirmColor{62, 148, 105};
    /// @brief Contour de saisie, repère de survol et cases cochées.
    inline constexpr Color HighlightColor{125, 183, 235};

    /// @brief Dimensions d'un texte, en pixels.
    /// @ingroup affichage
    struct TextSize {
        /// @brief Largeur.
        int cx;
        /// @brief Hauteur.
        int cy;
    };

    /// @brief Une image préparée en mémoire puis copiée d'un coup dans la fenêtre, pour éviter le scintillement.
    ///
    /// Elle réunit les dessins courants : fonds, textes et boutons. Ses ressources, polices comprises,
    /// sont libérées avec l'objet (RAII).
    /// @ingroup affichage
    class Canvas {
    public:
        /// @brief Prépare une image pour la fenêtre.
        Canvas(void* window, int width, int height);
        ~Canvas();

        Canvas(const Canvas&) = delete;
        Canvas& operator=(const Canvas&) = delete;

        /// @brief Surface de dessin GDI.
        void* Context() const noexcept;
        /// @brief Largeur de l'image.
        [[nodiscard]] int Width() const noexcept;
        /// @brief Hauteur de l'image.
        [[nodiscard]] int Height() const noexcept;
        /// @brief Affiche l'image dans la fenêtre.
        void Present() const;

        /// @brief Remplit un rectangle d'une couleur.
        void Fill(UiRect area, Color color);
        /// @brief Choisit la police de l'interface pour les textes suivants.
        /// @param size Hauteur des caractères, en pixels.
        /// @param bold Vrai pour des caractères gras.
        void SetFont(int size, bool bold = false);
        /// @brief Écrit un texte UTF-8, sans fond.
        void Write(int x, int y, std::string_view text, Color color);
        /// @brief Écrit un texte centré horizontalement sur une abscisse.
        void WriteCentered(int centerX, int y, std::string_view text, Color color);
        /// @brief Mesure un texte UTF-8 avec la police choisie.
        [[nodiscard]] TextSize Measure(std::string_view text) const;
        /// @brief Un bouton au texte centré.
        void Button(UiRect area, std::string_view label, Color background, Color ink = LightText);
        /// @brief Un bouton de commande, au texte blanc aligné à gauche.
        /// @param area Emplacement.
        /// @param label Texte.
        /// @param textTop Distance entre le haut du bouton et celui du texte.
        void SideButton(UiRect area, std::string_view label, int textTop);

    private:
        /// @brief Fenêtre de destination.
        void* window;
        /// @brief Largeur de l'image.
        int width;
        /// @brief Hauteur de l'image.
        int height;
        /// @brief Surface de la fenêtre.
        void* screen;
        /// @brief Surface en mémoire où l'on dessine.
        void* buffer;
        /// @brief Image associée à la surface en mémoire.
        void* bitmap;
        /// @brief Image à restaurer avant de libérer les ressources.
        void* previous;
        /// @brief Police présente avant le premier choix, à restaurer à la fin.
        void* initialFont{nullptr};
        /// @brief Polices créées pour cette image.
        std::vector<void*> fonts;
    };

    /// @brief Le fond de la carte 2D gardé d'une image à l'autre : le sol, le quadrillage, l'eau, les plages et les ombres du relief.
    ///
    /// Quand seules des couleurs changent, seules les cases concernées sont repeintes. Il est redessiné en entier si le zoom, la position, la taille ou un palier change, si une case devient de l'eau, et à chaque changement quand les cases font moins de 4 pixels. Sans changement, il est seulement recopié.
    /// @ingroup affichage
    class GroundCache {
    public:
        /// @brief Met le fond à jour si besoin, sans le poser sur l'image.
        /// @param canvas Image à couvrir : elle donne la taille du fond.
        /// @param world Carte à montrer.
        /// @param view Zoom et position de la carte.
        /// @param season Saison, qui colore les prairies ; rien sans saisons.
        void Update(Canvas& canvas, const World& world, const FlatView& view, std::optional<Season> season = std::nullopt);
        /// @brief Pose le fond sur l'image, après l'avoir mis à jour si besoin. Il couvre toute l'image.
        /// @param canvas Image à couvrir.
        /// @param world Carte à montrer.
        /// @param view Zoom et position de la carte.
        /// @param season Saison, qui colore les prairies ; rien sans saisons.
        void Draw(Canvas& canvas, const World& world, const FlatView& view, std::optional<Season> season = std::nullopt);
        /// @brief Numéro de la version du fond : il change dès qu'une case du fond est repeinte. Deux fonds n'ont jamais le même.
        [[nodiscard]] std::uint64_t Version() const noexcept;
        /// @brief L'image du fond, qui existe après la première mise à jour.
        [[nodiscard]] const Canvas& Image() const noexcept;

    private:
        /// @brief Le fond dessiné ; vide avant la première image.
        std::unique_ptr<Canvas> image;
        /// @brief Version du fond, 0 avant la première mise à jour.
        std::uint64_t version{0};
        /// @brief Côté d'une case et position à l'écran du coin de la carte, au moment du dessin.
        std::array<double, 3> placement{};
        /// @brief Largeur et hauteur de la carte, en cases, au moment du dessin.
        std::array<int, 2> mapSize{};
        /// @brief Couleur, palier et eau de chaque case montrée, et de ses voisines pour les ombres et les plages.
        std::vector<std::uint64_t> cells;
        /// @brief Les mêmes valeurs pour l'image en cours ; gardé pour ne pas réserver de mémoire à chaque image.
        std::vector<std::uint64_t> current;
    };

    /// @brief Dessine l'accueil et ses réglages.
    /// @param canvas Image à compléter.
    /// @param current Réglages à afficher.
    /// @param editor Saisie en cours.
    /// @param cellSize Pas du quadrillage décoratif, en pixels.
    /// @param notice Message à signaler ; vide sinon.
    /// @param benchmarkGenerations Durée choisie pour le test des workers.
    /// @param savedTests Nombre de bilans de tests gardés dans l'historique.
    /// @ingroup affichage
    void DrawHomeScreen(Canvas& canvas, const SimulationSettings& current, const SettingEditor& editor,
                        int cellSize, std::string_view notice, int benchmarkGenerations,
                        std::size_t savedTests);
    /// @brief Dessine le bilan d'un test déjà fait, retrouvé dans l'historique : le même écran que celui de la fin du test, avec un seul bouton « Retour ».
    /// @param canvas Image à compléter.
    /// @param benchmark Test fini (ecosim::ToBenchmark).
    /// @param title Titre de l'écran.
    /// @param pointer Position de la souris, pour le survol des courbes.
    /// @ingroup affichage
    void DrawSavedBenchmark(Canvas& canvas, const Benchmark& benchmark, std::string_view title,
                            std::optional<PointerPosition> pointer);
    /// @brief Dessine l'historique des tests : la liste des tests faits, ou le bilan de l'un d'eux.
    /// @param canvas Image à compléter.
    /// @param history Les bilans gardés.
    /// @param opened Rang du bilan à montrer en détail ; vide pour la liste.
    /// @param scroll Nombre de tests récents que la liste a fait défiler.
    /// @param pointer Position de la souris, pour le survol d'une ligne ou des courbes.
    /// @ingroup affichage
    void DrawHistoryScreen(Canvas& canvas, const BenchmarkHistory& history, std::optional<std::size_t> opened,
                           std::size_t scroll, std::optional<PointerPosition> pointer);
    /// @brief Dessine le bilan du test des workers, complété au fur et à mesure.
    /// @param canvas Image à compléter.
    /// @param benchmark Test en cours ou fini.
    /// @param simulation Photo de la partie en cours.
    /// @param pointer Position de la souris, pour le survol des courbes.
    /// @ingroup affichage
    void DrawBenchmarkScreen(Canvas& canvas, const Benchmark& benchmark, const SimulationSnapshot& simulation,
                             std::optional<PointerPosition> pointer);
    /// @brief Dessine l'écran des graphiques.
    /// @ingroup affichage
    void DrawStatsScreen(Canvas& canvas, const SimulationSnapshot& simulation, const PlaybackState& playback,
                         const ChartSelection& selection, std::optional<PointerPosition> pointer);
    /// @brief Dessine la carte vue de dessus.
    /// @param canvas Image à compléter.
    /// @param simulation Photo de la simulation.
    /// @param progress Part écoulée de la génération, de 0 à 1.
    /// @param selected Case choisie, le cas échéant.
    /// @param view Zoom et position de la carte.
    /// @param ground Fond gardé d'une image à l'autre.
    /// @param gpu Carte graphique qui dessine les animaux sur le fond ; nul pour dessiner avec GDI.
    /// @param workers Groupe de threads qui calcule les formes des animaux ; nul pour tout faire sur le thread appelant.
    /// @ingroup affichage
    void DrawFlatMap(Canvas& canvas, const SimulationSnapshot& simulation, double progress,
                     std::optional<Position> selected, const FlatView& view, GroundCache& ground,
                     GpuScene* gpu = nullptr, WorkerPool* workers = nullptr);
    /// @brief Dessine la carte en 3D.
    ///
    /// Les polygones sont remplis par la carte graphique quand elle est utilisable, sinon par GDI.
    /// @param canvas Image à compléter.
    /// @param simulation Photo de la simulation.
    /// @param progress Part écoulée de la génération, de 0 à 1.
    /// @param selected Case choisie, le cas échéant.
    /// @param camera Point de vue.
    /// @param gpu Carte graphique à utiliser ; nul pour dessiner avec GDI.
    /// @param workers Groupe de threads qui construit les polygones et prépare leurs sommets ; nul pour tout faire sur le thread appelant.
    /// @param builder Constructeur de la scène, qui garde ses tampons d'une image à l'autre ; nul pour en créer un à chaque image.
    /// @param time Temps réel écoulé, en secondes, qui anime le décor (ecosim::BuildBackdrop).
    /// @ingroup affichage
    void DrawOrbitMap(Canvas& canvas, const SimulationSnapshot& simulation, double progress,
                      std::optional<Position> selected, const OrbitCamera& camera, GpuScene* gpu = nullptr,
                      WorkerPool* workers = nullptr, SceneBuilder* builder = nullptr, double time = 0.0);
    /// @brief Dessine les compteurs, l'aide et les boutons par-dessus la carte.
    /// @param canvas Image à compléter.
    /// @param simulation Photo de la simulation.
    /// @param playback État de la lecture.
    /// @param threeD Vrai pour la vue 3D.
    /// @param placing Espèce en cours d'ajout : son bouton est surligné et l'aide l'explique.
    /// @param casting Pouvoir divin choisi : de même.
    /// @param powerMenuOpen Vrai si le menu des pouvoirs est déroulé.
    /// @ingroup affichage
    void DrawHud(Canvas& canvas, const SimulationSnapshot& simulation, const PlaybackState& playback,
                 bool threeD, std::optional<AnimalKind> placing, std::optional<GodPower> casting = std::nullopt,
                 bool powerMenuOpen = false);
    /// @brief Dessine le panneau d'information de la case choisie.
    /// @ingroup affichage
    void DrawCellPanel(Canvas& canvas, const SimulationSnapshot& simulation, std::optional<Position> selected,
                       bool onLeft);
    /// @brief Dessine la confirmation de sortie.
    /// @ingroup affichage
    void DrawExitDialog(Canvas& canvas);

    /// @brief Convertit une couleur du projet en couleur Windows (COLORREF), pour les fonctions GDI.
    /// @param color Couleur du projet.
    /// @return La même couleur, au format de Windows.
    /// @ingroup affichage
    [[nodiscard]] unsigned long ToColorRef(Color color) noexcept;
    /// @brief Position horizontale d'une génération dans la zone de tracé d'une courbe : la première à gauche, la dernière à droite.
    /// @param plot Zone de tracé.
    /// @param index Rang de la génération.
    /// @param count Nombre de générations couvertes par l'axe.
    /// @return Abscisse, en pixels.
    /// @ingroup affichage
    [[nodiscard]] int PointX(UiRect plot, std::size_t index, std::size_t count) noexcept;
}

export namespace ecosim {
    /// @brief L'affichage de l'application : il choisit ce qu'il faut dessiner.
    /// @ingroup affichage
    class Win32Renderer final : public View {
    public:
        /// @brief Crée le rendu. La fenêtre et le contrôleur doivent vivre aussi longtemps que lui.
        Win32Renderer(const Win32Window& window, const UiController& controller, int cellSize);

        /// @copydoc View::DrawHome
        void DrawHome(const SimulationSettings& settings, std::string_view notice) override;
        /// @copydoc View::DrawSimulation
        void DrawSimulation(const SimulationSnapshot& simulation, const PlaybackState& playback) override;

    private:
        /// @brief Affiche l'image, puis attend un court instant avant la suivante.
        static void Finish(const Canvas& canvas);

        /// @brief Fond de la carte 2D, gardé d'une image à l'autre.
        GroundCache ground;
        /// @brief Carte graphique qui remplit la 3D et dessine les animaux en 2D ; créée à la première image de la carte, et vide si Direct3D n'est pas utilisable.
        std::unique_ptr<GpuScene> gpu;
        /// @brief Dessine les animations avec Direct2D ; ses ressources sont gardées d'une image à l'autre.
        EffectPainter effectPainter;
        /// @brief Les threads qui construisent les polygones et les formes de la carte ; créés à la première image de la carte. Ils sont à part de ceux de la simulation, car un seul thread à la fois peut lancer un travail sur un groupe.
        std::unique_ptr<WorkerPool> workers;
        /// @brief Construit les polygones de la 3D, en gardant ses tampons d'une image à l'autre.
        SceneBuilder sceneBuilder;
        /// @brief Navigation à afficher.
        const UiController& controller;
        /// @brief Identifiant de la fenêtre.
        void* window;
        /// @brief Largeur de l'écran.
        int width;
        /// @brief Hauteur de l'écran.
        int height;
        /// @brief Pas du quadrillage décoratif de l'accueil, en pixels.
        int cellSize;
    };
}
