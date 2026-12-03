/**
 * @file
 * @brief Le monde : positions, cases, grille et carte aléatoire.
 */
export module ecosim.world;

import std;

export namespace ecosim {
    /// @brief Une case de la grille, repérée par sa colonne et sa ligne.
    /// @ingroup moteur
    struct Position {
        /// @brief Colonne, à partir de 0.
        int x{0};
        /// @brief Ligne, à partir de 0.
        int y{0};

        /// @brief Vrai si les deux valeurs sont identiques.
        bool operator==(const Position&) const = default;
    };

    /// @brief Un point libre sur la carte, mesuré en cases.
    ///
    /// La case (x, y) couvre l'intervalle [x, x+1[ sur [y, y+1[.
    /// @ingroup moteur
    struct Point {
        /// @brief Abscisse, en cases.
        double x{0.0};
        /// @brief Ordonnée, en cases, vers le bas de l'écran en 2D.
        double y{0.0};

        /// @brief Vrai si les deux valeurs sont identiques.
        bool operator==(const Point&) const = default;
    };

    /// @brief La case située sous un point.
    /// @ingroup moteur
    [[nodiscard]] inline Position CellAt(const Point point) {
        return {static_cast<int>(std::floor(point.x)), static_cast<int>(std::floor(point.y))};
    }
    /// @brief Le centre d'une case.
    /// @ingroup moteur
    [[nodiscard]] inline Point CenterOf(const Position cell) { return {cell.x + 0.5, cell.y + 0.5}; }
    /// @brief La distance en ligne droite entre deux points, en cases.
    /// @ingroup moteur
    [[nodiscard]] inline double Distance(const Point a, const Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

    /// @brief La nature d'une case. Seule la prairie est accessible aux animaux.
    /// @ingroup moteur
    enum class Terrain {
        Prairie, ///< Accessible aux animaux ; l'herbe y pousse.
        Eau, ///< Inaccessible.
        Obstacle ///< Inaccessible.
    };

    /// @brief Le milieu d'une prairie. Il ne change pas l'accessibilité, seulement la vie qu'on y mène.
    /// @ingroup moteur
    enum class Biome {
        Meadow, ///< La prairie ordinaire, sans effet.
        Forest, ///< La forêt : un refuge, où l'on avance moins vite.
        Desert, ///< Le désert : peu d'herbe et une soif qui monte vite.
        Marsh ///< Le marais : une herbe riche, mais où l'on s'enlise.
    };
    /// @brief Les biomes qui ont un effet, dans l'ordre où l'accueil les présente.
    /// @ingroup moteur
    inline constexpr std::array<Biome, 3> SpecialBiomes{Biome::Forest, Biome::Desert, Biome::Marsh};

    /// @brief Ce qu'un biome change, en pourcentage de la prairie ordinaire.
    /// @ingroup moteur
    struct BiomeEffects {
        /// @brief Vitesse de marche d'un animal qui s'y trouve.
        int pacePercent{100};
        /// @brief Part de la repousse de l'herbe.
        int growthPercent{100};
        /// @brief Eau perdue par un animal qui y finit sa génération.
        int waterPercent{100};
        /// @brief Distance à laquelle un chasseur repère une proie qui s'y trouve, en part de sa vue.
        int visibilityPercent{100};
        /// @brief Chance, en %, qu'une case en feu allume une case voisine de ce biome pendant une génération.
        int ignitionPercent{45};
    };

    /// @brief Les effets d'un biome.
    /// @ingroup moteur
    [[nodiscard]] constexpr BiomeEffects EffectsOf(const Biome biome) noexcept {
        switch (biome) {
            case Biome::Meadow: break;
            case Biome::Forest: return {.pacePercent = 80, .visibilityPercent = 50, .ignitionPercent = 70};
            case Biome::Desert: return {.growthPercent = 25, .waterPercent = 200, .ignitionPercent = 15};
            case Biome::Marsh: return {.pacePercent = 50, .growthPercent = 200, .ignitionPercent = 0};
        }
        return {};
    }

    /// @brief Une case : son terrain, son biome, sa quantité d'herbe et sa hauteur.
    /// @ingroup moteur
    class Cell {
    public:
        /// @brief Quantité d'herbe maximale d'une case.
        static constexpr int MaxVegetation{100};
        /// @brief Palier le plus haut ; le plus bas est 0.
        static constexpr int MaxElevation{8};

        /// @brief Crée une case.
        /// @param terrain Nature de la case.
        /// @param vegetation Herbe de départ, ramenée entre 0 et MaxVegetation.
        explicit Cell(Terrain terrain = Terrain::Prairie, int vegetation = 0);

        /// @brief La nature de la case.
        [[nodiscard]] Terrain Ground() const noexcept;
        /// @brief La quantité d'herbe.
        [[nodiscard]] int Vegetation() const noexcept;
        /// @brief Change la quantité d'herbe, ramenée entre 0 et MaxVegetation.
        void SetVegetation(int value);
        /// @brief Vrai pour une prairie.
        [[nodiscard]] bool IsAccessible() const noexcept;
        /// @brief La hauteur de la case, en paliers.
        [[nodiscard]] int Elevation() const noexcept;
        /// @brief Change la hauteur de la case, ramenée entre 0 et MaxElevation.
        void SetElevation(int value);
        /// @brief Le biome de la case ; Biome::Meadow quand les biomes sont coupés.
        [[nodiscard]] Biome Zone() const noexcept;
        /// @brief Change le biome de la case.
        void SetZone(Biome value) noexcept;
        /// @brief Vrai pour une case de la mer qui entoure une île : de l'eau reliée au bord de la carte.
        [[nodiscard]] bool IsSea() const noexcept;
        /// @brief Fait d'une case d'eau une case de la mer. Sans effet sur les prairies et les obstacles.
        void MarkSea() noexcept;
        /// @brief Nombre de générations pendant lesquelles une case allumée brûle.
        static constexpr int BurnDuration{2};
        /// @brief Nombre de générations pendant lesquelles une case brûlée reste en cendres : le feu n'y reprend pas.
        static constexpr int AshDuration{12};
        /// @brief Vrai tant que la case est en feu.
        [[nodiscard]] bool IsBurning() const noexcept;
        /// @brief Vrai tant que la case est couverte de cendres, après un feu ou la foudre.
        [[nodiscard]] bool IsScorched() const noexcept;
        /// @brief Allume une prairie : son herbe est consumée et elle brûle pendant BurnDuration générations. Sans effet sur l'eau et les obstacles.
        void Ignite() noexcept;
        /// @brief Grille une prairie sans l'allumer : son herbe disparaît et elle reste en cendres pendant AshDuration générations. Sans effet sur l'eau et les obstacles.
        void Scorch() noexcept;
        /// @brief Éteint le feu et efface les cendres.
        void Extinguish() noexcept;
        /// @brief Fait passer une génération : le feu s'achève en cendres, puis les cendres disparaissent.
        void Cool() noexcept;

    private:
        /// @brief Nature de la case.
        Terrain terrain{Terrain::Prairie};
        /// @brief Quantité d'herbe, de 0 à MaxVegetation.
        int vegetation{0};
        /// @brief Palier, de 0 à MaxElevation.
        int elevation{0};
        /// @brief Biome de la case.
        Biome zone{Biome::Meadow};
        /// @brief Vrai pour la mer.
        bool sea{false};
        /// @brief Générations de feu restantes.
        int burning{0};
        /// @brief Générations de cendres restantes.
        int ash{0};
    };

    /// @brief La carte : une grille rectangulaire de cases.
    ///
    /// Elle ne contient pas les animaux : c'est le rôle de Simulation.
    /// @ingroup moteur
    class World {
    public:
        /// @brief Crée une carte de prairies sans herbe.
        /// @throws std::invalid_argument si une dimension n'est pas strictement positive.
        World(int width, int height);

        /// @brief Nombre de colonnes.
        [[nodiscard]] int Width() const noexcept;
        /// @brief Nombre de lignes.
        [[nodiscard]] int Height() const noexcept;
        /// @brief Vrai si la case existe sur la carte.
        [[nodiscard]] bool IsInside(Position position) const;
        /// @brief Vrai si un animal peut se tenir en ce point : dans la carte et sur une prairie.
        [[nodiscard]] bool IsWalkable(Point point) const;
        /// @brief Accède à une case pour la modifier.
        /// @throws std::out_of_range si la position est hors de la grille.
        Cell& At(Position position);
        /// @brief Lit une case.
        /// @throws std::out_of_range si la position est hors de la grille.
        [[nodiscard]] const Cell& At(Position position) const;
        /// @brief Les cases voisines (haut, bas, gauche, droite) situées dans la carte.
        [[nodiscard]] std::vector<Position> Neighbors(Position position) const;
        /// @brief Vrai si la carte est une île : la mer l'entoure.
        [[nodiscard]] bool IsIsland() const noexcept;
        /// @brief Vrai si la case est une terre qui touche l'eau (mer ou lac) par un côté.
        /// @throws std::out_of_range si la position est hors de la grille.
        [[nodiscard]] bool IsCoast(Position position) const;

    private:
        /// @brief Vérifie qu'une dimension est strictement positive.
        /// @return La valeur reçue.
        /// @throws std::invalid_argument sinon.
        static int ValidDimension(int value);
        /// @brief Rang d'une case dans le tableau, rangé ligne par ligne.
        /// @throws std::out_of_range si la position est hors de la grille.
        [[nodiscard]] std::size_t Index(Position position) const;

        /// @brief Nombre de colonnes.
        int width;
        /// @brief Nombre de lignes.
        int height;
        /// @brief Toutes les cases, ligne par ligne.
        std::vector<Cell> cells;
    };

    /// @brief Le chemin vers l'eau depuis chaque prairie, mesuré une fois pour toutes : il faut le refaire si le terrain change (le pouvoir « source »).
    ///
    /// Un animal boit depuis une berge : une prairie qui touche l'eau par un côté. Le chemin passe de case en case, par les côtés, sans traverser d'obstacle.
    /// @ingroup moteur
    class WaterRoutes {
    public:
        /// @brief Mesure, depuis chaque prairie, le nombre de pas jusqu'à la berge la plus proche.
        explicit WaterRoutes(const World& world);

        /// @brief Vrai si la case est une berge.
        [[nodiscard]] bool CanDrink(Position position) const;
        /// @brief Le nombre de pas jusqu'à la berge la plus proche ; vide hors des prairies ou sans chemin.
        [[nodiscard]] std::optional<int> StepsToDrink(Position position) const;
        /// @brief Le centre de la case voisine qui rapproche d'une berge ; vide sur une berge ou sans chemin.
        [[nodiscard]] std::optional<Point> NextStep(Position position) const;

    private:
        /// @brief Distance d'une case sans chemin vers l'eau.
        static constexpr int Unreachable{-1};
        /// @brief La distance mémorisée d'une case, Unreachable hors de la carte.
        [[nodiscard]] int At(Position position) const;

        /// @brief Nombre de colonnes.
        int width;
        /// @brief Nombre de lignes.
        int height;
        /// @brief Pas jusqu'à la berge, case par case, ligne par ligne.
        std::vector<int> steps;
    };

    /// @brief Part de la carte que la mer occupe autour d'une île, en %, au moins ; le bord entier en fait toujours partie.
    /// @ingroup moteur
    inline constexpr int IslandSeaPercent{28};

    /// @brief Crée une carte cohérente à partir de deux reliefs de bruit tirés au hasard.
    ///
    /// Avec une île, la mer occupe d'abord tout le bord et environ IslandSeaPercent % de la carte, selon une côte irrégulière ; l'altitude monte vers le centre, et les parts d'eau (des lacs) et d'obstacles portent sur la terre qui reste.
    ///
    /// L'altitude place l'eau dans les creux et les obstacles sur les hauteurs, puis découpe la terre en paliers ; l'eau reste au palier 0. Jusqu'à 4 paliers, ils ont des surfaces égales ; au-delà, plus un palier est haut, plus il est étroit, ce qui dessine des sommets. L'humidité fixe l'herbe de départ et, avec les biomes, place le désert sur les terres les plus sèches, la forêt et le marais sur les plus humides. Les prairies restantes sont toutes reliées entre elles ; si une carte est trop morcelée, d'autres reliefs sont essayés.
    /// @param width Nombre de colonnes.
    /// @param height Nombre de lignes.
    /// @param rng Générateur : la même graine redonne la même carte.
    /// @param waterPercent Part de la carte couverte d'eau, en %, avant de combler les prairies isolées.
    /// @param obstaclePercent Part de la carte couverte d'obstacles, en %, avant de combler les prairies isolées.
    /// @param reliefLevels Palier le plus haut, de 0 (carte plate) à Cell::MaxElevation. La même graine donne les mêmes terrains quel que soit le relief.
    /// @param biomes Vrai pour répartir les biomes ; la même graine donne les mêmes terrains, paliers et herbe avec ou sans.
    /// @param island Vrai pour une île entourée par la mer.
    /// @throws std::invalid_argument si les proportions sont négatives ou dépassent 100 au total, ou si le relief sort de ses limites.
    /// @ingroup moteur
    [[nodiscard]] World GenerateRandomWorld(int width, int height, std::mt19937& rng,
                              int waterPercent = 10, int obstaclePercent = 10, int reliefLevels = 0, bool biomes = false,
                              bool island = false);
}
