/**
 * @file
 * @brief Le déroulement de l'application et ses interfaces d'entrée et d'affichage.
 */
export module ecosim.application;

import std;
export import ecosim.simulation;
export import ecosim.runner;
export import ecosim.benchmark;
export import ecosim.controller;
export import ecosim.effects;

export namespace ecosim {
    /// @brief Les commandes de l'utilisateur pour une image.
    /// @ingroup interface
    struct FrameInput {
        /// @brief Action demandée.
        UiAction action{UiAction::None};
        /// @brief Vitesse choisie au clavier, le cas échéant.
        std::optional<int> speed;
        /// @brief Vrai tant que la confirmation de sortie est affichée.
        bool exitDialogOpen{false};
        /// @brief Animal à placer, avec l'action UiAction::AddAnimal.
        std::optional<AnimalPlacement> placement{};
        /// @brief Durée choisie pour le test des workers, avec l'action UiAction::StartBenchmark.
        int benchmarkGenerations{BenchmarkLengths[1]};
        /// @brief Pouvoir à lancer, avec l'action UiAction::CastPower.
        std::optional<PowerCast> cast{};
    };

    /// @brief D'où viennent les commandes : le clavier et la souris, ou un scénario de test.
    /// @ingroup interface
    class InputSource {
    public:
        virtual ~InputSource() = default;
        /// @brief Lit les commandes ; sur l'accueil, peut modifier les réglages.
        /// @param isHomeScreen Vrai sur l'accueil.
        /// @param paused Vrai pendant la pause.
        /// @param settings Réglages que l'accueil peut modifier.
        /// @param world Carte affichée, pour viser une case en relief ; nul sur l'accueil.
        virtual FrameInput Read(bool isHomeScreen, bool paused, SimulationSettings& settings,
                                const World* world) = 0;
        /// @brief Signale que le test des workers est fini : son bilan doit être montré.
        virtual void ShowBenchmarkResults() = 0;
    };

    /// @brief L'état de la lecture, utile à l'affichage.
    /// @ingroup interface
    struct PlaybackState {
        /// @brief Multiplicateur de vitesse.
        int speed;
        /// @brief Vrai pendant la pause.
        bool paused;
        /// @brief Part écoulée de la génération en cours, de 0 à 1.
        double progress;
        /// @brief Temps de calcul des générations, affiché pour comparer avec et sans workers.
        StepTiming timing{};
        /// @brief Threads sollicités par la dernière génération, thread de calcul compris.
        std::size_t threadsUsed{0};
        /// @brief Threads disponibles pour le calcul, thread de calcul compris.
        std::size_t threadsAvailable{1};
        /// @brief Le test des workers en cours ou fini (référence non possédée) ; nul pendant une partie ordinaire.
        const Benchmark* benchmark{nullptr};
        /// @brief Les pouvoirs en cours d'animation (référence non possédée), valables le temps du dessin.
        std::span<const PowerEffect> effects{};
        /// @brief Temps réel écoulé, en secondes, hors confirmation de sortie : il anime les flammes et le décor de la 3D, pause comprise.
        double time{0.0};
    };

    /// @brief Ce qu'un affichage doit savoir faire.
    /// @ingroup interface
    class View {
    public:
        virtual ~View() = default;
        /// @brief Dessine l'accueil.
        /// @param settings Réglages à afficher.
        /// @param notice Message à signaler, par exemple une carte impossible à créer ; vide sinon.
        virtual void DrawHome(const SimulationSettings& settings, std::string_view notice) = 0;
        /// @brief Dessine la simulation.
        virtual void DrawSimulation(const SimulationSnapshot& simulation,
                                    const PlaybackState& playback) = 0;
    };

    /// @brief Relie les commandes, la simulation, l'horloge et l'affichage.
    ///
    /// Elle ne connaît que des interfaces : elle se teste sans fenêtre.
    /// @ingroup interface
    class Application {
    public:
        /// @brief Vitesse d'animation d'un pas avancé à la main (un quart de seconde).
        static constexpr double ManualStepsPerSecond{4.0};

        /// @brief Crée l'application sur l'accueil.
        /// @param input Source des commandes, qui doit vivre aussi longtemps que l'application.
        /// @param view Affichage, qui doit vivre aussi longtemps que l'application.
        /// @param mapWidth Largeur de la carte proposée au départ, en cases.
        /// @param mapHeight Hauteur de la carte proposée au départ, en cases.
        /// @param seed Graine des cartes à venir.
        /// @param history Historique où ranger le bilan de chaque test fini, et qu'il écrit dans son fichier ; il doit vivre aussi longtemps que l'application. Nul : les bilans ne sont pas gardés.
        Application(InputSource& input, View& view, int mapWidth, int mapHeight, std::uint32_t seed,
                    BenchmarkHistory* history = nullptr);

        /// @brief Traite une image.
        /// @param elapsedSeconds Temps écoulé depuis la précédente.
        /// @return Faux quand l'utilisateur quitte.
        bool RunFrame(double elapsedSeconds);

        /// @brief La dernière photo de la simulation en cours ; vide sur l'accueil.
        [[nodiscard]] std::shared_ptr<const SimulationSnapshot> CurrentSimulation() const;
        /// @brief Attend que le thread ait calculé les générations demandées. Sert aux tests.
        void WaitForSimulation() const;
        /// @brief L'horloge.
        [[nodiscard]] const SimulationClock& Clock() const noexcept;
        /// @brief Les réglages choisis.
        [[nodiscard]] const SimulationSettings& Settings() const noexcept;
        /// @brief Le message affiché sur l'accueil ; vide s'il n'y a rien à signaler.
        [[nodiscard]] const std::string& Notice() const noexcept;
        /// @brief Le test des workers en cours ou fini ; nul pendant une partie ordinaire et sur l'accueil.
        [[nodiscard]] const Benchmark* CurrentBenchmark() const noexcept;

    private:
        /// @brief Exécute l'action demandée : démarrer, lancer le test, revenir au menu, pause, vitesse, pas à pas ou ajout d'un animal.
        void Apply(const FrameInput& frame);
        /// @brief Crée et lance une simulation ordinaire.
        void Start();
        /// @brief Lance le test des workers : la même carte jouée avec eux, puis sans.
        /// @param generations Nombre de générations de chaque partie.
        void StartBenchmark(int generations);
        /// @brief Lance la partie en cours du test, à la vitesse BenchmarkSpeed.
        void LaunchBenchmarkRun();
        /// @brief Relève les mesures du test et passe à la partie suivante quand la précédente est finie.
        void FollowBenchmark();
        /// @brief Remplace la simulation en cours ; si la mémoire manque, reste sur l'accueil avec un message.
        /// @param create Fabrique la nouvelle simulation.
        void Launch(const std::function<Simulation()>& create);
        /// @brief Remet l'horloge et les animations à zéro.
        void ResetPlayback();
        /// @brief Fait avancer les animations, et envoie au thread les pouvoirs arrivés au moment de leur impact.
        /// @param elapsedSeconds Temps écoulé.
        void AdvanceEffects(double elapsedSeconds);
        /// @brief Fait passer le temps et compte les générations dues.
        /// @param frame Commandes de l'image.
        /// @param elapsedSeconds Temps écoulé.
        /// @param state État du thread au début de l'image.
        void Advance(const FrameInput& frame, double elapsedSeconds, const RunnerState& state);
        /// @brief Envoie au thread les générations dues, s'il est libre. Pendant le test, la durée choisie n'est pas dépassée.
        void Dispatch();
        /// @brief Abandonne la simulation dont le calcul a échoué et le signale sur l'accueil.
        void Abandon();
        /// @brief Crée une simulation avec les réglages choisis.
        ///
        /// La graine est nouvelle, sauf si seul l'usage des workers a changé depuis la partie précédente : la même carte est alors reprise, pour comparer.
        Simulation CreateSimulation();

        /// @brief Historique des tests (référence non possédée) ; nul : les bilans ne sont pas gardés.
        BenchmarkHistory* history;
        /// @brief Source des commandes.
        InputSource& input;
        /// @brief Affichage utilisé.
        View& view;
        /// @brief Largeur de la carte proposée au départ, en cases.
        int mapWidth;
        /// @brief Hauteur de la carte proposée au départ, en cases.
        int mapHeight;
        /// @brief Fournit la graine de chaque nouvelle simulation.
        std::mt19937 seeds;
        /// @brief Réglages de l'accueil, conservés au retour au menu.
        SimulationSettings settings;
        /// @brief Réglages de la dernière partie créée ; vide avant la première.
        std::optional<SimulationSettings> lastSettings;
        /// @brief Graine de la dernière partie créée.
        std::uint32_t lastSeed{0};
        /// @brief Le thread de la simulation en cours ; vide sur l'accueil.
        std::unique_ptr<SimulationRunner> runner;
        /// @brief Générations dues et pas encore demandées au thread.
        int due{0};
        /// @brief Vitesse, pause et temps écoulé.
        SimulationClock clock;
        /// @brief Vrai pendant l'animation d'un pas avancé à la main.
        bool animatingStep{false};
        /// @brief Message à afficher sur l'accueil.
        std::string notice;
        /// @brief Le test des workers ; vide pendant une partie ordinaire et sur l'accueil.
        std::optional<Benchmark> benchmark;
        /// @brief Pouvoirs en cours d'animation.
        std::vector<PowerEffect> effects;
        /// @brief Nombre de pouvoirs lancés : il numérote le suivant.
        std::uint32_t effectCount{0};
        /// @brief Temps réel écoulé, pour les animations.
        double effectTime{0.0};
    };
}
