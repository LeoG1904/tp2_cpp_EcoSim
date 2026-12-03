/**
 * @file
 * @brief Ce que les animaux perçoivent pendant une génération.
 */
export module ecosim.grid_habitat;

import std;
export import ecosim.animal;
export import ecosim.stats;
export import ecosim.workers;

export namespace ecosim {
    /// @brief Un petit pas sur combien est suivi d'un écartement des corps : entre deux, les animaux se déplacent librement.
    ///
    /// Le décompte part de la fin de la génération : son dernier petit pas est toujours suivi d'un écartement, et les animaux s'arrêtent donc écartés.
    /// @ingroup moteur
    inline constexpr int SeparationInterval{3};

    /// @brief Largeur de la zone de contact, en cases, ajoutée au rayon de chaque corps pendant un écartement.
    ///
    /// Les corps sont écartés jusqu'à laisser entre eux deux fois cette largeur : les petits pas sans écartement ne les font pas se superposer aussitôt. Elle ne s'applique pas entre un chasseur et les proies qu'il mange, qui doivent pouvoir se toucher.
    /// @ingroup moteur
    inline constexpr double ContactMargin{0.05};

    /// @brief Plus longue poussée permise à chaque écartement, en cases : dans une foule, personne n'est projeté.
    /// @ingroup moteur
    inline constexpr double MaxPushPerSeparation{0.2};

    /// @brief Dit si un écartement suit le petit pas donné : un sur SeparationInterval, en comptant depuis le dernier de la génération.
    ///
    /// Le premier petit pas n'en reçoit jamais : les animaux viennent d'être écartés à la fin de la génération précédente.
    /// @ingroup moteur
    /// @param tick Numéro du petit pas qui vient d'être joué, de 0 à TicksPerGeneration - 1.
    /// @return Vrai quand les corps doivent être écartés.
    [[nodiscard]] inline constexpr bool SeparatesAfter(const int tick) {
        return tick > 0 && (TicksPerGeneration - 1 - tick) % SeparationInterval == 0;
    }

    /// @brief L'habitat réel d'une génération.
    ///
    /// Les animaux sont rangés par case : chercher ses voisins ne demande de parcourir que les cases proches. Elle ne possède pas les animaux.
    /// @ingroup moteur
    class GridHabitat final : public Habitat {
    public:
        /// @brief Range les animaux vivants dans leur case.
        /// @param world Carte, qui doit vivre aussi longtemps que l'habitat.
        /// @param animals Animaux à ranger, qui doivent vivre aussi longtemps que l'habitat.
        /// @param stats Statistiques où compter les captures.
        /// @param water Chemins vers l'eau, qui doivent vivre aussi longtemps que l'habitat ; nul quand la soif est inactive.
        GridHabitat(World& world, std::span<const std::unique_ptr<Animal>> animals,
                    SimulationStats& stats, const WaterRoutes* water = nullptr);

        /// @brief Change un animal de rangement après son déplacement.
        /// @param animal Animal déplacé.
        /// @param from Case qu'il occupait.
        void Moved(Animal& animal, Position from);

        /// @brief Écarte les animaux dont les corps se superposent : les collisions souples.
        ///
        /// Toutes les poussées sont calculées avant d'être appliquées : le résultat ne favorise pas les premiers de la liste. Le plus petit corps recule davantage. Chaque corps compte avec sa zone de contact (ContactMargin), sauf entre un chasseur et ses proies. Un petit chevauchement peut subsister dans une foule ou contre un obstacle.
        /// @param tick Numéro du petit pas qui vient d'être joué.
        /// @param workers Groupe qui calcule les poussées, ou nullptr ; le résultat est identique dans les deux cas.
        /// @return Le nombre de threads sollicités pour le calcul des poussées, thread appelant compris ; 0 sans animal.
        std::size_t Separate(int tick, WorkerPool* workers = nullptr);

        /// @brief Forme les couples : chaque femelle prête et libre prend le mâle libre le plus proche, à Animal::MatingDistance au plus.
        void FormCouples();

        /// @brief La carte, modifiable.
        World& Map() override;
        /// @brief La carte, en lecture.
        [[nodiscard]] const World& Map() const noexcept override;
        /// @copydoc Habitat::NearestPrey
        [[nodiscard]] std::optional<Point> NearestPrey(const Animal& hunter, Point from,
                                         double radius) const override;
        /// @copydoc Habitat::ThreatsNear
        [[nodiscard]] std::vector<Point> ThreatsNear(const Animal& prey, Point from, double radius) const override;
        /// @copydoc Habitat::MatesNear
        [[nodiscard]] std::vector<Point> MatesNear(const Animal& animal, Point from, double radius) const override;
        /// @copydoc Habitat::NearestMate
        [[nodiscard]] std::optional<Point> NearestMate(const Animal& seeker, Point from, double radius) const override;
        /// @copydoc Habitat::TowardWater
        [[nodiscard]] std::optional<Point> TowardWater(Point from) const override;
        /// @brief Capture la proie à portée la plus proche et compte sa mort.
        std::optional<int> CatchPrey(const Animal& hunter, Point from, double reach) override;
        /// @brief Partage le repas avec les congénères à Wolf::SharingDistance au plus.
        int ShareMeal(const Animal& hunter, int energy) override;

    private:
        /// @brief Rang d'une case dans le tableau des rangements.
        [[nodiscard]] std::size_t Index(Position position) const;
        /// @brief Appelle visit pour chaque animal vivant à une distance inférieure ou égale à radius.
        /// @tparam Visit Fonction recevant l'animal et sa distance.
        template <typename Visit>
        void ForEachNear(Point from, double radius, const Visit& visit) const;
        /// @brief La poussée que les voisins exercent sur un animal, limitée à MaxPushPerSeparation.
        [[nodiscard]] Point PushOn(const Animal& animal) const;
        /// @brief Le partenaire possible et libre le plus proche dans le rayon, ou nullptr.
        [[nodiscard]] Animal* ClosestMate(const Animal& seeker, Point from, double radius) const;
        /// @brief La proie la plus proche dans le rayon parmi celles que le chasseur mange, ou nullptr.
        /// @param hunter Chasseur qui cherche.
        /// @param from Centre de la recherche.
        /// @param radius Rayon, en cases.
        /// @param bySight Vrai quand il la cherche des yeux : une proie en forêt n'est alors repérée que de plus près.
        [[nodiscard]] Animal* ClosestPrey(const Animal& hunter, Point from, double radius, bool bySight) const;

        /// @brief La carte, partagée avec la simulation.
        World& world;
        /// @brief Statistiques où sont comptées les captures.
        SimulationStats& stats;
        /// @brief Chemins vers l'eau (référence non possédée) ; nul quand la soif est inactive.
        const WaterRoutes* water;
        /// @brief Pour chaque case, les animaux qui s'y trouvent (références non possédées).
        std::vector<std::vector<Animal*>> buckets;
    };
}
