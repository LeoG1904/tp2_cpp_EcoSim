/**
 * @file
 * @brief Le cœur du moteur : le cycle d'une génération.
 */
export module ecosim.simulation;

import std;
export import ecosim.clock;
export import ecosim.world;
export import ecosim.species;
export import ecosim.settings;
export import ecosim.stats;
export import ecosim.workers;
export import ecosim.powers;

export namespace ecosim {
    /// @brief Fait repousser l'herbe de toutes les prairies qui ne brûlent pas, pour une génération.
    /// @param world Carte à modifier.
    /// @param growth Repousse normale d'une prairie.
    /// @param generation Numéro de la génération calculée : la saison et la part de chaque biome en dépendent.
    /// @param seasonLength Nombre de générations d'une saison ; 0 sans saisons.
    /// @ingroup moteur
    void GrowVegetation(World& world, int growth = 1, int generation = 1, int seasonLength = 0);

    /// @brief Une copie en lecture d'un animal, destinée à l'affichage et aux tests.
    /// @ingroup moteur
    struct AnimalSnapshot {
        /// @brief Identifiant unique.
        std::uint64_t id;
        /// @brief Case sous l'animal à la fin de la génération.
        Position position;
        /// @brief Espèce.
        AnimalKind kind;
        /// @brief Âge, en générations.
        int age;
        /// @brief Énergie restante.
        int energy;
        /// @brief Trajet de la dernière génération ; le dernier point est la position actuelle.
        Path path;
        /// @brief Identifiant de la mère, s'il est né pendant la simulation.
        std::optional<std::uint64_t> parentId;
        /// @brief Sexe.
        Sex sex{Sex::Female};
        /// @brief Hydratation restante ; vide quand la soif est inactive.
        std::optional<int> hydration{};
        /// @brief Gènes ; vides quand la génétique est coupée.
        std::optional<Genes> genes{};
        /// @brief Vrai tant qu'il est malade de la peste.
        bool sick{false};
    };

    /// @brief Une copie complète de ce qu'il faut afficher, à la fin d'une génération.
    ///
    /// Elle ne dépend plus de la simulation : on peut la lire pendant qu'un autre thread calcule la suite.
    /// @ingroup moteur
    struct SimulationSnapshot {
        /// @brief La carte et son herbe.
        World world;
        /// @brief Les animaux vivants.
        std::vector<AnimalSnapshot> animals;
        /// @brief Numéro de la génération.
        int generation;
        /// @brief Une mesure par génération, la génération 0 comprise.
        std::vector<PopulationSample> history;

        /// @brief Nombre d'animaux vivants d'une espèce.
        [[nodiscard]] std::size_t Count(AnimalKind kind) const;
        /// @brief Vrai quand il ne reste plus aucun animal.
        [[nodiscard]] bool IsFinished() const noexcept;
    };

    /// @brief Le monde, ses animaux et les règles qui les font évoluer.
    ///
    /// Elle fonctionne sans affichage.
    /// @ingroup moteur
    class Simulation {
    public:
        /// @brief Crée une simulation sans animal.
        /// @param world Carte utilisée.
        /// @param rng Générateur de hasard : même graine, même déroulement.
        /// @param settings Réglages de la simulation.
        Simulation(World world, std::mt19937 rng, const SimulationSettings& settings = {});

        /// @brief La carte, en lecture.
        [[nodiscard]] const World& Map() const noexcept;
        /// @brief Numéro de la génération actuelle.
        [[nodiscard]] int Generation() const noexcept;
        /// @brief Nombre d'animaux vivants d'une espèce.
        [[nodiscard]] std::size_t Count(AnimalKind kind) const;
        /// @brief Vrai quand il ne reste plus aucun animal.
        [[nodiscard]] bool IsFinished() const noexcept;
        /// @brief Vrai si le réglage de la soif est activé, même quand aucune eau n'est accessible.
        [[nodiscard]] bool HasThirst() const noexcept;
        /// @brief Nombre de threads qui ont été créés pour aider au calcul ; 0 tant qu'aucun n'a servi.
        [[nodiscard]] std::size_t WorkerCount() const;
        /// @brief Le plus grand nombre de threads sollicités à la fois pendant la dernière génération, thread de calcul compris ; 1 quand il a travaillé seul, 0 avant la première.
        [[nodiscard]] std::size_t ThreadsUsed() const noexcept;
        /// @brief Vrai si la génétique est activée.
        [[nodiscard]] bool HasGenetics() const noexcept;
        /// @brief Une copie de l'état de tous les animaux.
        [[nodiscard]] std::vector<AnimalSnapshot> Animals() const;
        /// @brief L'historique et les événements.
        [[nodiscard]] const SimulationStats& Stats() const noexcept;
        /// @brief Copie l'état à afficher.
        [[nodiscard]] SimulationSnapshot Snapshot() const;

        /// @brief Ajoute un animal au centre d'une case.
        /// @param kind Espèce.
        /// @param position Case de départ.
        /// @param energy Énergie ; si absente, Animal::StartingEnergy.
        /// @throws std::invalid_argument si la case n'est pas une prairie.
        void AddAnimal(AnimalKind kind, Position position, std::optional<int> energy = std::nullopt);
        /// @brief Place des animaux au hasard sur les prairies.
        /// @throws std::invalid_argument si le nombre est négatif.
        /// @throws std::runtime_error s'il n'y a aucune prairie.
        void Seed(AnimalKind kind, int count);
        /// @brief Calcule une génération complète. Sans effet si la simulation est terminée.
        ///
        /// Voir la page @ref fonctionnement.
        void Step();
        /// @brief Lance un pouvoir divin sur une case, entre deux générations.
        ///
        /// La foudre et le feu tuent sur-le-champ les animaux atteints ; la pluie les abreuve ; la manne les rassasie ; la peste les rend malades ; la tornade les emporte au loin ; la source fait naître de l'eau, que les animaux assoiffés peuvent alors rejoindre. Les morts dues à un pouvoir, peste comprise, ne comptent dans aucune cause de décès. Les effectifs de la génération en cours sont mesurés à nouveau.
        /// @param power Pouvoir.
        /// @param cell Case visée.
        /// @throws std::invalid_argument si la case est hors de la carte.
        void Invoke(GodPower power, Position cell);

    private:
        /// @brief La carte et son herbe.
        World world;
        /// @brief Réglages fixés à la création.
        SimulationSettings settings;
        /// @brief Chemins vers l'eau, calculés à la création puis après chaque source.
        WaterRoutes water;
        /// @brief Les animaux vivants, possédés par la simulation.
        std::vector<std::unique_ptr<Animal>> animals;
        /// @brief Générateur de hasard : il rend le déroulement reproductible.
        std::mt19937 rng;
        /// @brief Hasard réservé aux gènes : activer la génétique ne change ni la carte ni les placements de départ.
        std::mt19937 geneRng;
        /// @brief Graine des décisions des animaux, propre à la partie.
        std::uint32_t decisionSeed;
        /// @brief Les workers, créés la première fois qu'il y a plus d'un paquet d'animaux ; vide sinon.
        std::unique_ptr<WorkerPool> workers;
        /// @brief Plus grand nombre de threads sollicités pendant la dernière génération.
        std::size_t threadsUsed{0};
        /// @brief Animaux placés par espèce : ils alternent femelle et mâle pour que chaque espèce ait les deux.
        PerSpecies<std::size_t> placed{};
        /// @brief Identifiant du prochain animal créé.
        std::uint64_t nextId{1};
        /// @brief Numéro de la dernière génération calculée.
        int generation{0};
        /// @brief Historique et événements.
        SimulationStats stats;
        /// @brief Vrai tant que la carte peut porter du feu ou des cendres : sinon ils ne sont pas parcourus.
        bool scorched{false};
        /// @brief Vrai tant que des animaux peuvent être malades : sinon la peste n'est pas calculée.
        bool plagued{false};
        /// @brief Nombre de pouvoirs lancés : il distingue le hasard de deux lancers au même moment.
        std::uint64_t casts{0};

        /// @brief Crée un animal au centre d'une case, sans mesurer les populations.
        /// @throws std::invalid_argument si la case n'est pas une prairie.
        void Spawn(AnimalKind kind, Position position, std::optional<int> energy);
        /// @brief Ce que garde un tour de jeu d'un petit pas à l'autre, pour ne pas réserver de mémoire à chaque fois ; défini dans le fichier source.
        struct Turn;
        /// @brief Joue les petits pas d'une génération : se déplacer, manger et chasser.
        void MoveAndInteract();
        /// @brief Joue le tour d'un groupe pendant un petit pas : tous décident, tous avancent, les cases sont mises à jour, puis chacun agit.
        /// @param turn Ce que garde le tour d'un petit pas à l'autre.
        /// @param preyTurn Vrai pour le tour des proies, faux pour celui des chasseurs.
        /// @param tick Numéro du petit pas, de 0 à TicksPerGeneration - 1.
        void PlayTurn(Turn& turn, bool preyTurn, int tick);
        /// @brief Ajoute aux nouveau-nés la portée d'un couple, de sexes tirés au sort, et compte les naissances ; avec la génétique, chaque petit hérite des deux parents. Quand la soif est coupée, les petits naissent désaltérés.
        void GiveBirth(const Animal& mother, const Animal& father,
                       std::vector<std::unique_ptr<Animal>>& newborns);
        /// @brief Fait vieillir tous les animaux, puis gère les naissances, compte les morts et les retire.
        void LiveAndReproduce();
        /// @brief Tue les animaux qui se trouvent sur une case en feu.
        void BurnAnimals();
        /// @brief Mesure les effectifs, l'énergie moyenne et l'herbe à cet instant.
        [[nodiscard]] PopulationSample Measure() const;
    };

    /// @brief Crée une carte au hasard et y place les populations de départ.
    /// @param width Nombre de colonnes.
    /// @param height Nombre de lignes.
    /// @param settings Réglages.
    /// @param seed Graine : la même redonne la même simulation.
    /// @ingroup moteur
    [[nodiscard]] Simulation CreateRandomSimulation(int width, int height, const SimulationSettings& settings,
                                      std::uint32_t seed);
}
