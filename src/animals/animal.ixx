/**
 * @file
 * @brief Ce qui est commun à tous les animaux, et ce qu'ils perçoivent.
 */
export module ecosim.animal;

import std;
export import ecosim.world;

export namespace ecosim {
    /// @brief Les espèces du projet.
    /// @ingroup moteur
    enum class AnimalKind {
        Deer, ///< Le cerf : le grand herbivore.
        Rabbit, ///< Le lapin : le petit herbivore, qui se contente d'une herbe rase.
        Wolf, ///< Le loup : chasse les cerfs et les lapins, parfois en meute.
        Fox ///< Le renard : ne chasse que les lapins, toujours seul.
    };
    /// @brief Nombre d'espèces.
    /// @ingroup moteur
    inline constexpr std::size_t SpeciesCount{4};

    /// @brief Le sexe d'un animal : il faut un de chaque pour avoir des petits.
    /// @ingroup moteur
    enum class Sex {
        Female, ///< Femelle : elle met les petits au monde.
        Male ///< Mâle.
    };

    /// @brief Une valeur pour chaque espèce, désignée par son nom plutôt que par un numéro.
    /// @tparam T Type de la valeur ; il doit se construire sans argument, pour que chaque espèce ait une valeur de départ.
    /// @ingroup moteur
    template <typename T>
        requires std::default_initializable<T>
    struct PerSpecies {
        /// @brief Les valeurs, dans l'ordre d'AnimalKind.
        std::array<T, SpeciesCount> values{};

        /// @brief La valeur d'une espèce, modifiable.
        T& operator[](const AnimalKind kind) { return values.at(static_cast<std::size_t>(kind)); }
        /// @brief La valeur d'une espèce, en lecture.
        const T& operator[](const AnimalKind kind) const {
            return values.at(static_cast<std::size_t>(kind));
        }
        /// @brief Vrai si les deux valeurs sont identiques.
        bool operator==(const PerSpecies&) const = default;
    };

    /// @brief Nombre de petits pas dans une génération.
    /// @ingroup moteur
    inline constexpr int TicksPerGeneration{10};
    /// @brief Le trajet d'une génération : le point de départ, puis un point par petit pas.
    /// @ingroup moteur
    using Path = std::array<Point, TicksPerGeneration + 1>;

    /// @brief La décision de déplacement d'un animal pour un petit pas.
    /// @ingroup moteur
    struct Steering {
        /// @brief Direction voulue, en radians : 0 vers l'est, sens des y croissants.
        double heading{0.0};
        /// @brief Allure, de 0 (immobile) à 1 (pleine vitesse).
        double pace{0.0};
    };

    /// @brief Plus grand rayon de corps qu'un animal puisse avoir, gène de taille compris, en cases.
    ///
    /// Il borne la recherche des animaux qui se touchent.
    /// @ingroup moteur
    inline constexpr double MaxBodyRadius{0.26};

    /// @brief Le patrimoine d'un animal : chaque gène est un pourcentage de la valeur normale de son espèce.
    ///
    /// Tout avantage a un prix : la vitesse, la vue et la taille augmentent l'énergie perdue (Animal::UpkeepPercent).
    /// @ingroup moteur
    struct Genes {
        /// @brief Plus petite valeur d'un gène.
        static constexpr int Minimum{70};
        /// @brief Plus grande valeur d'un gène.
        static constexpr int Maximum{130};
        /// @brief La valeur de l'espèce, sans effet.
        static constexpr int Normal{100};
        /// @brief Écart maximal des gènes d'un animal placé au départ autour de Normal.
        static constexpr int FounderSpread{10};
        /// @brief Écart maximal ajouté par une mutation à la naissance.
        static constexpr int MutationStep{5};

        /// @brief Vitesse : distance parcourue.
        int speed{Normal};
        /// @brief Vue : distance à laquelle il repère nourriture, proies, chasseurs et partenaires.
        int vision{Normal};
        /// @brief Taille : corps, réserves d'énergie, bouchées d'un herbivore et repas offert à un chasseur.
        int size{Normal};

        /// @brief Vrai si les trois gènes sont identiques.
        bool operator==(const Genes&) const = default;
    };

    /// @brief Les gènes d'un animal placé au départ, un peu différents d'un individu à l'autre.
    /// @ingroup moteur
    [[nodiscard]] Genes RandomFounderGenes(std::mt19937& rng);
    /// @brief Les gènes d'un petit : chacun vient au hasard de la mère ou du père, puis mute légèrement.
    /// @param mother Gènes de la mère.
    /// @param father Gènes du père.
    /// @param rng Générateur de hasard.
    /// @ingroup moteur
    [[nodiscard]] Genes InheritGenes(const Genes& mother, const Genes& father, std::mt19937& rng);

    /// @brief Ce qui fait une espèce : des caractéristiques fixes, que l'utilisateur ne règle pas.
    /// @ingroup moteur
    struct SpeciesTraits {
        /// @brief Énergie perdue à chaque génération.
        int energyLoss;
        /// @brief Âge auquel l'animal meurt.
        int maxAge;
        /// @brief Herbe mangée au maximum (herbivore) ou énergie par proie (chasseur).
        int foodEnergy;
        /// @brief Énergie minimale pour se reproduire.
        int reproductionEnergy;
        /// @brief Distance par génération à pleine allure, en % de case.
        int speed;
        /// @brief Taille du repas offert au chasseur, en % de son énergie par proie.
        int mealPercent{100};
        /// @brief Rayon du corps rond de l'animal, en cases, au plus MaxBodyRadius.
        double bodyRadius{0.15};
        /// @brief Plus petit nombre de petits d'une portée.
        int litterMin{1};
        /// @brief Plus grand nombre de petits d'une portée.
        int litterMax{1};
        /// @brief Générations d'attente après une portée, pour les deux parents.
        int breedingRest{0};
        /// @brief Hydratation perdue à chaque génération, quand la soif est active.
        int waterLoss{3};

        /// @brief Vrai si les deux valeurs sont identiques.
        bool operator==(const SpeciesTraits&) const = default;
    };

    /// @brief Ce que l'utilisateur peut régler sur les animaux d'une espèce.
    /// @ingroup moteur
    struct AnimalOptions {
        /// @brief Chance de naissance, en %, quand les conditions sont réunies.
        int birthPercent{20};
        /// @brief Instinct de l'espèce, 0 pour le désactiver.
        ///
        /// Proie : chance, en %, d'être sur ses gardes. Chasseur : ajoute autant de cases à sa vue ; pour le loup, c'est aussi l'esprit de meute.
        int instinct{0};

        /// @brief Vrai si les deux valeurs sont identiques.
        bool operator==(const AnimalOptions&) const = default;
    };

    /// @brief Le générateur d'une décision : très petit, il est recréé pour chaque animal à chaque petit pas.
    ///
    /// Un générateur commun ne pourrait pas être partagé entre des threads sans changer le résultat d'une exécution à l'autre.
    /// @ingroup moteur
    using DecisionRng = std::minstd_rand;

    /// @brief La graine d'une décision : elle ne dépend que de la partie, de l'animal et du moment, jamais de l'ordre des calculs.
    /// @param simulationSeed Graine propre à la partie.
    /// @param animal Identifiant de l'animal.
    /// @param generation Génération en cours.
    /// @param tick Petit pas.
    /// @ingroup moteur
    [[nodiscard]] std::uint32_t DecisionSeed(std::uint32_t simulationSeed, std::uint64_t animal, int generation, int tick);

    class Animal;

    /// @brief Ce qu'un animal peut percevoir et modifier autour de lui.
    ///
    /// Il évite aux animaux de connaître toute la simulation. Les obstacles ne bloquent pas la vue.
    /// @ingroup moteur
    class Habitat {
    public:
        virtual ~Habitat() = default;
        /// @brief La carte, modifiable (pour brouter).
        virtual World& Map() = 0;
        /// @brief La carte, en lecture.
        [[nodiscard]] virtual const World& Map() const = 0;
        /// @brief La proie la plus proche que ce chasseur mange (Animal::Eats), s'il y en a une dans le rayon.
        /// @param hunter Chasseur qui cherche.
        /// @param from Centre de la recherche.
        /// @param radius Rayon, en cases.
        [[nodiscard]] virtual std::optional<Point> NearestPrey(const Animal& hunter, Point from,
                                                 double radius) const = 0;
        /// @brief Les positions des chasseurs qui mangent cette proie, dans le rayon.
        /// @param prey Animal menacé.
        /// @param from Centre de la recherche.
        /// @param radius Rayon, en cases.
        [[nodiscard]] virtual std::vector<Point> ThreatsNear(const Animal& prey, Point from,
                                               double radius) const = 0;
        /// @brief Les positions des autres animaux vivants de la même espèce, dans le rayon.
        /// @param animal Animal qui cherche ; il n'est pas compté.
        /// @param from Centre de la recherche.
        /// @param radius Rayon, en cases.
        [[nodiscard]] virtual std::vector<Point> MatesNear(const Animal& animal, Point from,
                                             double radius) const = 0;
        /// @brief Le partenaire possible le plus proche (Animal::CanBreedWith) et encore sans couple, dans le rayon.
        /// @param seeker Animal qui cherche.
        /// @param from Centre de la recherche.
        /// @param radius Rayon, en cases.
        [[nodiscard]] virtual std::optional<Point> NearestMate(const Animal& seeker, Point from,
                                                 double radius) const = 0;
        /// @brief Le prochain point à viser pour rejoindre l'eau ; vide si la soif est inactive, sur une berge ou sans chemin.
        /// @param from Position de l'animal.
        [[nodiscard]] virtual std::optional<Point> TowardWater(Point from) const = 0;
        /// @brief Capture la proie à portée la plus proche parmi celles que ce chasseur mange.
        /// @return La taille du repas qu'offre la proie (SpeciesTraits::mealPercent, selon son gène de taille), ou rien sans capture.
        virtual std::optional<int> CatchPrey(const Animal& hunter, Point from, double reach) = 0;
        /// @brief Partage un repas avec les congénères proches.
        /// @return La part qui reste au chasseur.
        virtual int ShareMeal(const Animal& hunter, int energy) = 0;
    };

    /// @brief Classe de base de tous les animaux.
    ///
    /// Elle gère l'identité, l'âge, l'énergie et le déplacement. Chaque espèce décide où aller (Steer) et quoi faire (Act).
    /// @ingroup moteur
    class Animal {
    public:
        /// @brief Énergie maximale.
        static constexpr int MaxEnergy{100};
        /// @brief Énergie d'un animal placé au départ.
        static constexpr int StartingEnergy{50};
        /// @brief Hydratation d'un animal qui vient de boire ou d'être placé au départ.
        static constexpr int MaxHydration{100};
        /// @brief Hydratation d'un nouveau-né : sous ThirstThreshold, il naît donc assoiffé.
        static constexpr int NewbornHydration{50};
        /// @brief Hydratation à partir de laquelle un animal a soif et va boire.
        static constexpr int ThirstThreshold{60};
        /// @brief Âge à partir duquel un animal peut se reproduire.
        static constexpr int AdultAge{5};
        /// @brief Distance, en cases, à laquelle un animal prêt repère un partenaire.
        static constexpr double MateSight{8.0};
        /// @brief Distance à laquelle deux partenaires forment un couple.
        static constexpr double MatingDistance{0.6};
        /// @brief Énergie que chaque parent dépense pour une portée.
        static constexpr int ReproductionCost{20};
        /// @brief Énergie d'un nouveau-né.
        static constexpr int NewbornEnergy{30};
        /// @brief Virage maximal par petit pas, en radians : les trajectoires restent courbes.
        static constexpr double MaxTurnPerTick{0.65};
        /// @brief Part de sa vitesse qu'un animal garde pendant qu'il monte.
        static constexpr double ClimbPace{0.5};
        /// @brief Distance devant l'animal, en cases, à partir de laquelle un palier plus haut le ralentit.
        static constexpr double ClimbReach{0.5};

        virtual ~Animal() = default;
        Animal(const Animal&) = delete;
        Animal& operator=(const Animal&) = delete;

        /// @brief Identifiant unique.
        [[nodiscard]] std::uint64_t Id() const noexcept;
        /// @brief Identifiant de la mère ; vide pour un animal placé au départ.
        [[nodiscard]] std::optional<std::uint64_t> ParentId() const noexcept;
        /// @brief Le sexe.
        [[nodiscard]] Sex Gender() const noexcept;
        /// @brief Choisit le sexe, à la création de l'animal.
        void SetGender(Sex value);
        /// @brief Le partenaire trouvé pendant cette génération, ou nullptr. Il n'est pas possédé et ne vaut que jusqu'à la fin de la génération.
        [[nodiscard]] Animal* Partner() const noexcept;
        /// @brief Position libre actuelle.
        [[nodiscard]] Point Location() const noexcept;
        /// @brief Case située sous l'animal.
        [[nodiscard]] Position CellUnder() const;
        /// @brief Direction actuelle, en radians.
        [[nodiscard]] double Heading() const noexcept;
        /// @brief Trajet de la dernière génération.
        [[nodiscard]] const Path& Trajectory() const noexcept;
        /// @brief Âge, en générations.
        [[nodiscard]] int Age() const noexcept;
        /// @brief Énergie restante.
        [[nodiscard]] int Energy() const noexcept;
        /// @brief Hydratation restante, de 0 à MaxHydration ; elle ne baisse que si la soif est active.
        [[nodiscard]] int Hydration() const noexcept;
        /// @brief Vrai quand l'hydratation est tombée à ThirstThreshold ou moins.
        [[nodiscard]] bool IsThirsty() const noexcept;
        /// @brief Les caractéristiques de son espèce.
        [[nodiscard]] const SpeciesTraits& Characteristics() const noexcept;
        /// @brief Ses gènes.
        [[nodiscard]] const Genes& Genome() const noexcept;
        /// @brief Choisit les gènes, à la création de l'animal ; chacun est ramené entre ses limites, et l'énergie sous la nouvelle réserve.
        void SetGenome(const Genes& value);
        /// @brief Réserve d'énergie de cet individu : MaxEnergy selon son gène de taille.
        [[nodiscard]] int EnergyCapacity() const noexcept;
        /// @brief Rayon de son corps, en cases, selon son gène de taille.
        [[nodiscard]] double BodyRadius() const noexcept;
        /// @brief Énergie minimale pour qu'il se reproduise, selon son gène de taille.
        [[nodiscard]] int ReproductionEnergy() const noexcept;
        /// @brief Part de l'énergie de base qu'il perd par génération, en % : 100 plus le surcoût de ses gènes ; la vue compte pour moitié.
        [[nodiscard]] int UpkeepPercent() const;
        /// @brief Les réglages de cet individu, transmis à ses petits.
        [[nodiscard]] const AnimalOptions& Options() const noexcept;
        /// @brief Vrai s'il lui reste de l'énergie et de l'eau, et qu'il n'a pas atteint l'âge maximum.
        [[nodiscard]] bool IsAlive() const noexcept;
        /// @brief Vrai tant que l'animal est malade de la peste.
        [[nodiscard]] bool IsSick() const noexcept;
        /// @brief Vrai s'il est vivant, sain et pas immunisé : il peut tomber malade.
        [[nodiscard]] bool CanCatch() const noexcept;

        /// @brief Installe l'animal à un endroit, sans trajet.
        void Place(Point point, double direction);
        /// @brief Efface le trajet de la génération précédente.
        void StartPath();
        /// @brief Effectue un petit pas : tourne vers la direction voulue, avance et contourne les obstacles.
        ///
        /// La forêt et le marais réduisent la distance parcourue (BiomeEffects::pacePercent).
        ///
        /// Seul cet animal est modifié, la carte est seulement lue : des animaux différents peuvent avancer en même temps, dans des threads différents.
        /// @param world Carte à respecter.
        /// @param steering Direction et allure voulues.
        /// @param tick Numéro du petit pas, de 0 à TicksPerGeneration - 1.
        void Advance(const World& world, Steering steering, int tick);
        /// @brief Déplace l'animal parce qu'un autre le pousse.
        ///
        /// Devant un obstacle, il glisse le long d'un axe, ou reste en place : il n'est jamais poussé hors des prairies. Sa direction ne change pas.
        /// @param world Carte à respecter.
        /// @param offset Déplacement voulu, en cases.
        /// @param tick Numéro du petit pas qui vient d'être joué.
        void Push(const World& world, Point offset, int tick);
        /// @brief Vieillit d'une génération et perd de l'énergie. Les fractions de point sont cumulées d'une génération à l'autre.
        void SpendGeneration();
        /// @brief Boit : l'hydratation revient à MaxHydration.
        void Drink();
        /// @brief Perd l'eau d'une génération (SpeciesTraits::waterLoss).
        /// @param percent Part de la perte normale, en % : le désert la double.
        void LoseWater(int percent = 100);
        /// @brief Tue l'animal.
        void Die();
        /// @brief Rassasie l'animal et met fin à son repos après une portée : la manne.
        void Feast();
        /// @brief Rend malade pour un nombre de générations. Sans effet s'il est déjà malade, immunisé ou mort.
        void Infect(int generations);
        /// @brief Fait passer une génération à sa maladie.
        /// @return Vrai si elle vient de se terminer : l'animal est alors immunisé.
        bool AgeSickness();
        /// @brief Vrai s'il est vivant, sans soif, adulte, assez nourri et reposé depuis sa dernière portée.
        [[nodiscard]] bool CanReproduce() const;
        /// @brief Vrai si les deux sont de la même espèce, de sexes différents et prêts à se reproduire.
        [[nodiscard]] bool CanBreedWith(const Animal& other) const;
        /// @brief Forme un couple pour cette génération : chacun devient le partenaire de l'autre.
        void PairWith(Animal& other);
        /// @brief Dépense ReproductionCost et commence le temps de repos.
        void PayReproductionCost();
        /// @brief Crée un petit auprès de cet animal, sa mère.
        /// @param id Identifiant du nouveau-né.
        /// @param sex Sexe du nouveau-né.
        [[nodiscard]] std::unique_ptr<Animal> CreateOffspring(std::uint64_t id, Sex sex) const;
        /// @brief Gagne de l'énergie en mangeant, sans dépasser sa réserve (EnergyCapacity).
        void ReceiveMeal(int energy);

        /// @brief L'espèce de l'animal.
        [[nodiscard]] virtual AnimalKind Kind() const = 0;
        /// @brief Vrai pour une proie. Les proies jouent avant les chasseurs.
        [[nodiscard]] virtual bool IsPrey() const;
        /// @brief Vrai si les animaux de cette espèce font partie de son régime ; faux par défaut.
        [[nodiscard]] virtual bool Eats(AnimalKind kind) const;
        /// @brief Décisions prises une seule fois au début d'une génération.
        virtual void BeginGeneration(std::mt19937& rng);
        /// @brief Choisit la direction et l'allure du prochain petit pas.
        ///
        /// Elle ne modifie rien : plusieurs animaux peuvent décider en même temps, dans des threads différents.
        [[nodiscard]] virtual Steering Steer(const Habitat& habitat, DecisionRng& rng) const = 0;
        /// @brief Agit après un petit pas : manger ou chasser.
        virtual void Act(Habitat& habitat, int tick) = 0;

    protected:
        /// @brief Crée un animal au centre d'une case.
        /// @throws std::invalid_argument si l'énergie n'est pas entre 1 et MaxEnergy.
        Animal(std::uint64_t id, Position cell, int energy, const SpeciesTraits& traits,
               const AnimalOptions& options);
        /// @brief La direction qui mène d'un point à un autre, en radians.
        static double HeadingTo(Point from, Point to);
        /// @brief Une distance de vue, allongée ou raccourcie par le gène de vue.
        [[nodiscard]] double Seen(double distance) const noexcept;
        /// @brief La marche vers l'eau, si l'animal a soif et connaît un chemin.
        [[nodiscard]] std::optional<Steering> SeekWater(const Habitat& habitat) const;
        /// @brief La direction vers un partenaire, si l'animal est prêt, sans couple, et qu'il en repère un.
        [[nodiscard]] std::optional<Steering> SeekMate(const Habitat& habitat) const;
        /// @brief Un écart aléatoire entre -spread et +spread radians.
        static double Jitter(DecisionRng& rng, double spread);
        /// @brief Crée un petit de la même espèce.
        [[nodiscard]] virtual std::unique_ptr<Animal> MakeOffspring(std::uint64_t id) const = 0;

    private:
        /// @brief Écrit la position actuelle dans le trajet, du petit pas donné jusqu'à la fin.
        void FollowPath(int tick);

        /// @brief Identifiant unique, attribué par la simulation.
        std::uint64_t id;
        /// @brief Identifiant de la mère ; vide pour un animal placé au départ.
        std::optional<std::uint64_t> parentId;
        /// @brief Sexe ; par défaut d'après l'identifiant, la simulation le choisit ensuite.
        Sex sex;
        /// @brief Partenaire de la génération en cours (référence non possédée).
        Animal* partner{nullptr};
        /// @brief Générations d'attente avant de pouvoir se reproduire à nouveau.
        int restLeft{0};
        /// @brief Générations de maladie restantes ; 0 quand il est sain.
        int sickness{0};
        /// @brief Vrai après une maladie terminée : il ne peut plus l'attraper.
        bool immune{false};
        /// @brief Position libre actuelle, en cases.
        Point location;
        /// @brief Direction actuelle, en radians.
        double heading;
        /// @brief Trajet de la génération en cours ou de la dernière calculée.
        Path path{};
        /// @brief Âge, en générations.
        int age{0};
        /// @brief Énergie restante ; l'animal meurt à 0.
        int energy;
        /// @brief Hydratation restante ; l'animal meurt de soif à 0.
        int hydration{MaxHydration};
        /// @brief Caractéristiques fixes de l'espèce.
        SpeciesTraits traits;
        /// @brief Gènes de l'individu.
        Genes genes{};
        /// @brief Centièmes de point d'énergie dus et pas encore retirés.
        int energyDebt{0};
        /// @brief Réglages propres à l'individu, transmis à ses petits.
        AnimalOptions options;
    };
}
