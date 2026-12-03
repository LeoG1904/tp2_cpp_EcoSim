/**
 * @file
 * @brief Le thread qui calcule la simulation, à part de l'affichage.
 */
export module ecosim.runner;

import std;
export import ecosim.simulation;

export namespace ecosim {
    /// @brief Le temps passé à calculer les générations, sans la copie envoyée à l'écran ni le dessin.
    /// @ingroup interface
    struct StepTiming {
        /// @brief Durée de la dernière génération, en millisecondes.
        double lastMs{0.0};
        /// @brief Durée cumulée de toutes les générations, en millisecondes.
        double totalMs{0.0};
        /// @brief Nombre de générations chronométrées.
        int steps{0};

        /// @brief Durée moyenne d'une génération depuis le début, en millisecondes ; 0 avant la première.
        [[nodiscard]] double AverageMs() const { return steps > 0 ? totalMs / steps : 0.0; }
    };

    /// @brief La mesure d'une génération.
    /// @ingroup interface
    struct StepSample {
        /// @brief Temps de calcul, en millisecondes.
        double ms{0.0};
        /// @brief Plus grand nombre de threads sollicités à la fois, thread de calcul compris.
        std::size_t threads{0};
    };

    /// @brief Ce que le thread de calcul montre à un instant donné.
    /// @ingroup interface
    struct RunnerState {
        /// @brief La dernière photo publiée ; jamais vide.
        std::shared_ptr<const SimulationSnapshot> snapshot;
        /// @brief Vrai tant que des générations demandées restent à calculer.
        bool busy{false};
        /// @brief Vrai si le calcul a échoué, par exemple faute de mémoire ; le thread ne calcule plus.
        bool failed{false};
        /// @brief Temps de calcul, à jour avec la photo.
        StepTiming timing{};
        /// @brief Plus grand nombre de threads sollicités pendant la dernière génération, thread de calcul compris ; 0 avant la première.
        std::size_t threadsUsed{0};
        /// @brief Nombre de threads disponibles, thread de calcul compris ; 1 tant qu'aucun worker n'est créé.
        std::size_t threadsAvailable{1};
    };

    /// @brief Possède une simulation et la fait avancer dans son propre thread.
    ///
    /// Après la construction, seul ce thread touche à la simulation. Les autres lui demandent des générations et lisent des photos qui ne changent plus : un verrou ne protège que cet échange.
    /// @ingroup interface
    class SimulationRunner {
    public:
        /// @brief Durée au-delà de laquelle une série de générations est écourtée, en secondes.
        static constexpr double MaxSecondsPerRequest{0.25};
        /// @brief Pendant une longue série, délai entre deux photos intermédiaires, en secondes.
        static constexpr double SecondsBetweenSnapshots{0.05};

        /// @brief Prend la simulation, publie sa première photo et démarre le thread.
        explicit SimulationRunner(Simulation simulation);
        /// @brief Arrête le thread, après la génération en cours.
        ~SimulationRunner() = default;
        SimulationRunner(const SimulationRunner&) = delete;
        SimulationRunner& operator=(const SimulationRunner&) = delete;

        /// @brief Demande des générations, sans attendre leur calcul.
        ///
        /// Une série trop longue est écourtée : le retard n'est pas rattrapé. Au moins une génération est calculée.
        /// @param steps Nombre de générations ; une valeur nulle ou négative est ignorée.
        void Request(int steps);
        /// @brief Demande l'ajout d'un animal au centre d'une case, sans attendre.
        ///
        /// Il est ajouté entre deux générations, avant les suivantes, et une nouvelle photo est publiée. Une case qui n'est pas une prairie est ignorée. L'ajout ne rend pas le thread « occupé » : l'animation en cours n'est pas interrompue.
        /// @param kind Espèce.
        /// @param cell Case choisie.
        void Add(AnimalKind kind, Position cell);
        /// @brief Demande un pouvoir divin sur une case, sans attendre.
        ///
        /// Il est lancé entre deux générations, dans l'ordre des demandes, avec les ajouts d'animaux. Une case hors de la carte est ignorée.
        /// @param power Pouvoir.
        /// @param cell Case visée.
        void Invoke(GodPower power, Position cell);
        /// @brief La dernière photo et l'activité du thread, lues ensemble.
        [[nodiscard]] RunnerState State() const;
        /// @brief Les mesures de toutes les générations calculées jusqu'à la dernière photo publiée, dans l'ordre.
        [[nodiscard]] std::vector<StepSample> Samples() const;
        /// @brief Attend que tout ce qui a été demandé soit calculé. Sert surtout aux tests.
        void Wait() const;

    private:
        /// @brief Une action de l'utilisateur sur la carte : ajouter un animal ou lancer un pouvoir.
        struct Intervention {
            /// @brief Espèce à ajouter, ou pouvoir à lancer.
            std::variant<AnimalKind, GodPower> action;
            /// @brief Case choisie.
            Position cell;
        };

        /// @brief Met une intervention dans la file et réveille le thread.
        void Enqueue(Intervention intervention);
        /// @brief Applique à la simulation les interventions demandées, hors du verrou, puis publie une photo.
        void Intervene(std::span<const Intervention> requests);
        /// @brief La boucle du thread : attendre une demande, la calculer, publier.
        void Work(std::stop_token stop);
        /// @brief Calcule une série de générations, hors du verrou.
        void Compute(int steps, const std::stop_token& stop);
        /// @brief Remplace la photo publiée par l'état actuel.
        void Publish();

        /// @brief La simulation ; après la construction, réservée au thread de calcul.
        Simulation simulation;
        /// @brief Temps de calcul accumulé ; réservé au thread de calcul.
        StepTiming measured;
        /// @brief Mesures pas encore publiées ; réservées au thread de calcul.
        std::vector<StepSample> pending;
        /// @brief Protège les dix membres suivants.
        mutable std::mutex mutex;
        /// @brief Réveille le thread de calcul quand une demande arrive.
        std::condition_variable_any wake;
        /// @brief Signale à Wait que tout est calculé.
        mutable std::condition_variable idle;
        /// @brief La dernière photo publiée.
        std::shared_ptr<const SimulationSnapshot> latest;
        /// @brief Temps de calcul correspondant à la photo publiée.
        StepTiming publishedTiming;
        /// @brief Mesures des générations jusqu'à la photo publiée.
        std::vector<StepSample> publishedSamples;
        /// @brief Threads sollicités par la génération de la photo publiée.
        std::size_t publishedUsed{0};
        /// @brief Threads disponibles au moment de la photo publiée.
        std::size_t publishedAvailable{1};
        /// @brief Générations demandées et pas encore commencées.
        int requested{0};
        /// @brief Vrai pendant que des générations demandées restent à calculer.
        bool busy{false};
        /// @brief Ajouts et pouvoirs demandés et pas encore pris en charge.
        std::vector<Intervention> interventions;
        /// @brief Vrai tant que des interventions demandées ne sont pas publiées.
        bool intervening{false};
        /// @brief Vrai après un échec.
        bool failed{false};
        /// @brief Le thread. Déclaré en dernier : il est arrêté avant la destruction de ce qu'il utilise.
        std::jthread worker;
    };
}
