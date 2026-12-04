/**
 * @file
 * @brief La construction de la scène 3D.
 */
export module ecosim.scene3d;

import std;
export import ecosim.camera;
export import ecosim.simulation;
export import ecosim.species_style;
export import ecosim.workers;

export namespace ecosim {
    /// @brief Ce que représente un polygone de la scène.
    /// @ingroup interface
    enum class FaceKind {
        Ground, ///< Sol d'une case.
        Cliff, ///< Flanc d'une case plus haute que sa voisine.
        Selection, ///< Cadre de la case choisie.
        Obstacle, ///< Bloc d'un obstacle.
        Grass, ///< Touffe d'herbe.
        Tree, ///< Partie d'un arbre de la forêt.
        Puddle, ///< Flaque d'un marais.
        Animal, ///< Partie d'un animal.
        Sky, ///< Bande du ciel (décor, ecosim::BuildBackdrop).
        Sun, ///< Soleil ou son halo.
        Cloud, ///< Bouffée d'un nuage.
        Sea, ///< Bande de la mer.
        Wave, ///< Vague.
        Shore, ///< Rivage : hauts-fonds, écume, parois du socle et fond sous les cases.
        Beach, ///< Sable d'une case au bord de l'eau.
        Water ///< Nappe d'eau en hauteur (créée par une source) et son écume.
    };

    /// @brief De combien la surface de l'eau est plus basse que le sol de la rive, en cases.
    /// @ingroup interface
    inline constexpr double WaterDrop{0.12};

    /// @brief Vrai pour de l'eau au niveau le plus bas : mer ou lac, que le décor (ecosim::BuildBackdrop) dessine à la place d'une dalle.
    /// @ingroup interface
    [[nodiscard]] inline bool IsLowWater(const Cell& cell) noexcept {
        return cell.Ground() == Terrain::Eau && cell.Elevation() == 0;
    }

    /// @brief Nombre maximal de sommets d'un polygone (une touffe d'herbe).
    /// @ingroup interface
    inline constexpr std::size_t MaxFacePoints{7};

    /// @brief Un polygone déjà projeté sur l'écran.
    /// @ingroup interface
    struct Face {
        /// @brief Sommets ; seuls les pointCount premiers servent.
        std::array<ScreenPoint, MaxFacePoints> points;
        /// @brief Nombre de sommets.
        std::size_t pointCount;
        /// @brief Couleur.
        Color color;
        /// @brief Nature de l'élément.
        FaceKind kind;
        /// @brief Espèce, pour un animal.
        std::optional<AnimalKind> species;
    };

    /// @brief Un polygone découpé en triangles, pour une carte graphique qui ne remplit que des triangles.
    /// @ingroup interface
    struct FaceTriangles {
        /// @brief Rangs des trois sommets de chaque triangle, dans Face::points ; seuls les count premiers servent.
        std::array<std::array<std::uint8_t, 3>, MaxFacePoints - 2> corners;
        /// @brief Nombre de triangles : le nombre de sommets moins deux.
        std::size_t count;
    };

    /// @brief Découpe un polygone en triangles qui le couvrent exactement, même s'il n'est pas convexe (une touffe d'herbe).
    ///
    /// Les sommets doivent former un contour simple, dans un sens ou dans l'autre. Un polygone aplati ou dont le contour se croise est tout de même découpé, en éventail, sans erreur.
    /// @ingroup interface
    /// @param face Polygone à découper.
    /// @return Les triangles, vides si le polygone a moins de trois sommets.
    [[nodiscard]] FaceTriangles Triangulate(const Face& face);

    /// @brief Les couleurs de l'eau pour un moment de l'année : les mêmes pour la mer, les lacs et l'eau en hauteur.
    /// @ingroup interface
    struct WaterLook {
        /// @brief L'eau près de l'horizon.
        Color farSea;
        /// @brief L'eau au bas de l'image.
        Color nearSea;
        /// @brief Ciel à l'horizon, qui éclaircit les vagues et l'écume.
        Color haze;
        /// @brief Bandes d'un rivage, du large vers la terre : deux hauts-fonds puis l'écume.
        std::array<Color, 3> bands;
    };

    /// @brief Les couleurs de l'eau d'une saison ; sans saisons, celles d'un beau jour.
    /// @ingroup interface
    [[nodiscard]] WaterLook WaterLookOf(std::optional<Season> season);

    /// @brief Un mélange de deux couleurs.
    /// @ingroup interface
    /// @param from Couleur quand la part est nulle.
    /// @param to Couleur quand la part vaut 1.
    /// @param part Part de la seconde couleur, de 0 à 1.
    [[nodiscard]] Color MixColors(Color from, Color to, double part);

    /// @brief Assombrit une couleur.
    /// @ingroup interface
    /// @param color Couleur de départ.
    /// @param light Part de lumière conservée, de 0 à 1.
    [[nodiscard]] Color Shade(Color color, double light);

    /// @brief Une valeur de 0 à 1 qui ne dépend que de ses deux nombres : le dessin est le même à chaque image.
    /// @ingroup interface
    [[nodiscard]] double DecorNoise(int index, int salt);

    /// @brief Ajoute le rond d'une bande de rivage autour d'une case de terre ; rien si un de ses sommets est derrière la caméra.
    ///
    /// Le décor et l'eau en hauteur l'utilisent tous les deux : toutes les rives ont ainsi le même dessin.
    /// @ingroup interface
    /// @param faces Liste complétée.
    /// @param frame Caméra figée.
    /// @param world Carte.
    /// @param land Case de terre au bord de l'eau.
    /// @param band Rang de la bande dans WaterLook::bands.
    /// @param y Hauteur de la surface de l'eau.
    /// @param time Temps réel écoulé : il fait aller et venir le bord.
    /// @param bounds Rectangle auquel le rond est coupé (gauche, droite, fond, devant, en cases) ; rien pour ne pas le couper.
    /// @param color Couleur.
    /// @param kind Ce que représentent les polygones.
    void AddShoreDisc(std::vector<Face>& faces, const CameraFrame& frame, const World& world, Position land,
                      std::size_t band, double y, double time, std::optional<std::array<double, 4>> bounds,
                      Color color, FaceKind kind);

    /// @brief Nombre maximal de touffes d'herbe par case.
    /// @ingroup interface
    inline constexpr int MaxGrassTufts{5};
    /// @brief Hauteur maximale de l'herbe, assez basse pour laisser voir les animaux.
    /// @ingroup interface
    inline constexpr double MaxGrassHeight{0.24};

    /// @brief Nombre de touffes pour une quantité d'herbe.
    /// @ingroup interface
    [[nodiscard]] int GrassTuftCount(int vegetation);
    /// @brief Hauteur de l'herbe pour une quantité donnée.
    /// @ingroup interface
    [[nodiscard]] double GrassHeight(int vegetation);

    /// @brief Transforme la simulation en polygones, en gardant ses tampons d'une image à l'autre.
    ///
    /// Les polygones sont rangés dans l'ordre de dessin. Sur une carte plate : le sol, puis les volumes du plus loin au plus près. Avec du relief, les cases sont dessinées de la plus lointaine à la plus proche, chacune suivie de ce qu'elle porte : une hauteur cache ce qui est derrière elle.
    ///
    /// Avec des workers, le tri des cases, la création des objets (herbe, rochers, animaux), la projection des polygones et leur réunion sont partagés entre les threads, par paquets. Le résultat est identique, polygone pour polygone, à celui d'un seul thread.
    ///
    /// Sur une grande carte, une scène occupe plusieurs dizaines de mégaoctets : les obtenir de Windows puis les lui rendre à chaque image coûte presque autant que la construire. Un SceneBuilder garde ses tampons et les réutilise ; après la première image, construire une scène ne réserve plus de mémoire tant que la carte ne grandit pas.
    /// @ingroup interface
    class SceneBuilder {
    public:
        /// @brief Crée un constructeur dont les tampons sont vides.
        SceneBuilder();
        ~SceneBuilder();

        SceneBuilder(const SceneBuilder&) = delete;
        SceneBuilder& operator=(const SceneBuilder&) = delete;

        /// @brief Construit les polygones de la scène.
        /// @param world Carte.
        /// @param animals Animaux à dessiner, dont les nouveau-nés sont déjà rattachés au trajet de leur parent.
        /// @param progress Part écoulée de la génération, de 0 à 1.
        /// @param camera Point de vue.
        /// @param viewport Taille de l'image.
        /// @param selected Case choisie, le cas échéant.
        /// @param workers Groupe de threads qui partage le travail ; nul pour tout faire sur le thread appelant. Un seul thread à la fois doit l'utiliser.
        /// @param season Saison, qui colore les prairies et l'herbe ; rien sans saisons.
        /// @param time Temps réel écoulé, en secondes : il fait bouger l'écume de l'eau en hauteur.
        /// @return Les polygones dans l'ordre de dessin ; la liste appartient au constructeur et reste valable jusqu'au prochain appel.
        const std::vector<Face>& Build(const World& world, std::span<const AnimalSnapshot> animals,
                                       double progress, const OrbitCamera& camera, Viewport viewport,
                                       std::optional<Position> selected, WorkerPool* workers = nullptr,
                                       std::optional<Season> season = std::nullopt, double time = 0.0);

        /// @brief Cède la liste des derniers polygones ; le constructeur perd alors sa mémoire.
        /// @return Les polygones de la dernière scène.
        std::vector<Face> TakeFaces();

    private:
        /// @brief Les tampons ; défini dans le fichier source.
        struct State;

        /// @brief Les tampons gardés d'une image à l'autre.
        std::unique_ptr<State> state;
    };

    /// @brief Transforme la simulation en polygones, avec des tampons neufs ; voir SceneBuilder pour les garder d'une image à l'autre.
    /// @ingroup interface
    /// @param world Carte.
    /// @param animals Animaux à dessiner, dont les nouveau-nés sont déjà rattachés au trajet de leur parent.
    /// @param progress Part écoulée de la génération, de 0 à 1.
    /// @param camera Point de vue.
    /// @param viewport Taille de l'image.
    /// @param selected Case choisie, le cas échéant.
    /// @param workers Groupe de threads qui partage le travail ; nul pour tout faire sur le thread appelant. Un seul thread à la fois doit l'utiliser.
    /// @param season Saison, qui colore les prairies et l'herbe ; rien sans saisons.
    /// @param time Temps réel écoulé, en secondes : il fait bouger l'écume de l'eau en hauteur.
    /// @return Les polygones dans l'ordre de dessin.
    [[nodiscard]] std::vector<Face> BuildScene(const World& world, std::span<const AnimalSnapshot> animals,
                                 double progress, const OrbitCamera& camera, Viewport viewport,
                                 std::optional<Position> selected, WorkerPool* workers = nullptr,
                                 std::optional<Season> season = std::nullopt, double time = 0.0);
}
