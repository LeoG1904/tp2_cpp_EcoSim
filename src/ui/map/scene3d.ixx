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
        Shore ///< Socle de l'île : hauts-fonds, écume, parois et fond sous les cases.
    };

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
        /// @return Les polygones dans l'ordre de dessin ; la liste appartient au constructeur et reste valable jusqu'au prochain appel.
        const std::vector<Face>& Build(const World& world, std::span<const AnimalSnapshot> animals,
                                       double progress, const OrbitCamera& camera, Viewport viewport,
                                       std::optional<Position> selected, WorkerPool* workers = nullptr,
                                       std::optional<Season> season = std::nullopt);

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
    /// @return Les polygones dans l'ordre de dessin.
    [[nodiscard]] std::vector<Face> BuildScene(const World& world, std::span<const AnimalSnapshot> animals,
                                 double progress, const OrbitCamera& camera, Viewport viewport,
                                 std::optional<Position> selected, WorkerPool* workers = nullptr,
                                 std::optional<Season> season = std::nullopt);
}
