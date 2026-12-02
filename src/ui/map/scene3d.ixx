/**
 * @file
 * @brief La construction de la scène 3D.
 */
export module ecosim.scene3d;

import std;
export import ecosim.camera;
export import ecosim.simulation;
export import ecosim.species_style;

export namespace ecosim {
    /// @brief Ce que représente un polygone de la scène.
    /// @ingroup interface
    enum class FaceKind {
        Ground, ///< Sol d'une case.
        Cliff, ///< Flanc d'une case plus haute que sa voisine.
        Selection, ///< Cadre de la case choisie.
        Obstacle, ///< Bloc d'un obstacle.
        Grass, ///< Touffe d'herbe.
        Animal ///< Partie d'un animal.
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
    FaceTriangles Triangulate(const Face& face);

    /// @brief Nombre maximal de touffes d'herbe par case.
    /// @ingroup interface
    inline constexpr int MaxGrassTufts{5};
    /// @brief Hauteur maximale de l'herbe, assez basse pour laisser voir les animaux.
    /// @ingroup interface
    inline constexpr double MaxGrassHeight{0.24};

    /// @brief Nombre de touffes pour une quantité d'herbe.
    /// @ingroup interface
    int GrassTuftCount(int vegetation);
    /// @brief Hauteur de l'herbe pour une quantité donnée.
    /// @ingroup interface
    double GrassHeight(int vegetation);

    /// @brief Transforme la simulation en polygones.
    ///
    /// Ils sont rangés dans l'ordre de dessin. Sur une carte plate : le sol, puis les volumes du plus loin au plus près. Avec du relief, les cases sont dessinées de la plus lointaine à la plus proche, chacune suivie de ce qu'elle porte : une hauteur cache ce qui est derrière elle.
    /// @ingroup interface
    std::vector<Face> BuildScene(const World& world, const std::vector<AnimalSnapshot>& animals,
                                 double progress, const OrbitCamera& camera, Viewport viewport,
                                 std::optional<Position> selected);
}
