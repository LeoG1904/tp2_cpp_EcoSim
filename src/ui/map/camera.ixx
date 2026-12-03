/**
 * @file
 * @brief La caméra 3D et ses calculs de projection.
 */
export module ecosim.camera;

import std;
export import ecosim.world;

export namespace ecosim {
    /// @brief Un point de l'espace 3D. La case (x, y) de la carte occupe [x, x+1] sur x et [y, y+1] sur z ; y est la hauteur.
    /// @ingroup interface
    struct Vec3 {
        /// @brief Axe des colonnes.
        double x;
        /// @brief Hauteur.
        double y;
        /// @brief Axe des lignes.
        double z;
    };

    /// @brief Hauteur d'un palier du relief en 3D, en cases.
    /// @ingroup interface
    inline constexpr double LevelHeight{0.3};

    /// @brief Hauteur du dessus d'un palier en 3D, en cases : une marche de LevelHeight jusqu'au 4e palier, deux au-delà, pour que les sommets se dressent.
    /// @ingroup interface
    [[nodiscard]] constexpr double HeightOfLevel(const int level) noexcept {
        return LevelHeight * (level + std::max(0, level - 4));
    }

    /// @brief Un point de l'écran, en pixels.
    /// @ingroup interface
    struct ScreenPoint {
        /// @brief Abscisse, en pixels.
        int x;
        /// @brief Ordonnée, en pixels.
        int y;
    };

    /// @brief La taille de l'image.
    /// @ingroup interface
    struct Viewport {
        /// @brief Largeur, en pixels.
        int width;
        /// @brief Hauteur, en pixels.
        int height;
    };

    /// @brief La caméra figée pour une image : sa position, ses axes et sa focale ne sont calculés qu'une fois.
    ///
    /// Projeter un point avec OrbitCamera::Project recalcule tout cela à chaque appel ; une scène qui projette des centaines de milliers de points passe par cette classe.
    /// @ingroup interface
    class CameraFrame {
    public:
        /// @brief Fige une caméra.
        /// @param eye Position de la caméra.
        /// @param forward Direction du regard, de longueur 1.
        /// @param right Droite de l'image, de longueur 1.
        /// @param up Haut de l'image, de longueur 1.
        /// @param focal Distance focale, en pixels.
        /// @param viewport Taille de l'image.
        CameraFrame(Vec3 eye, Vec3 forward, Vec3 right, Vec3 up, double focal, Viewport viewport);

        /// @brief Projette un point de l'espace sur l'écran ; vide s'il est derrière la caméra.
        [[nodiscard]] std::optional<ScreenPoint> Project(Vec3 point) const;

    private:
        /// @brief Position de la caméra.
        Vec3 eye;
        /// @brief Direction du regard.
        Vec3 forward;
        /// @brief Droite de l'image.
        Vec3 right;
        /// @brief Haut de l'image.
        Vec3 up;
        /// @brief Distance focale, en pixels.
        double focal;
        /// @brief Taille de l'image.
        Viewport viewport;
    };

    /// @brief Une caméra qui tourne autour du centre de la carte.
    /// @ingroup interface
    class OrbitCamera {
    public:
        /// @brief Inclinaison minimale : presque au ras du sol.
        static constexpr double MinPitch{0.30};
        /// @brief Inclinaison maximale : presque à la verticale.
        static constexpr double MaxPitch{1.45};

        /// @brief Crée la caméra en vue d'ensemble.
        OrbitCamera(int mapWidth, int mapHeight);

        /// @brief Revient à la vue d'ensemble.
        void Reset();
        /// @brief Tourne autour de la carte et change l'inclinaison, en radians.
        void Rotate(double yawDelta, double pitchDelta);
        /// @brief Zoome ; un cran positif rapproche.
        void Zoom(int notches);

        /// @brief Angle autour de la carte.
        [[nodiscard]] double Yaw() const noexcept;
        /// @brief Inclinaison.
        [[nodiscard]] double Pitch() const noexcept;
        /// @brief Distance au centre.
        [[nodiscard]] double Distance() const noexcept;
        /// @brief Position de la caméra dans l'espace.
        [[nodiscard]] Vec3 Position3d() const;

        /// @brief Fige la caméra pour une image de la taille donnée : à utiliser pour projeter beaucoup de points.
        [[nodiscard]] CameraFrame Frame(Viewport viewport) const;
        /// @brief Projette un point de l'espace sur l'écran ; vide s'il est derrière la caméra.
        [[nodiscard]] std::optional<ScreenPoint> Project(Vec3 point, Viewport viewport) const;
        /// @brief La case située sous un point de l'écran ; le dessus et le flanc d'un palier la désignent tous les deux.
        /// @param screen Point visé.
        /// @param viewport Taille de l'image.
        /// @param world Carte dont le relief est pris en compte ; nul pour un sol plat.
        [[nodiscard]] std::optional<Position> PickCell(ScreenPoint screen, Viewport viewport,
                                         const World* world = nullptr) const;

    private:
        /// @brief Les trois axes de la caméra, de longueur 1.
        struct Basis {
            /// @brief Direction du regard.
            Vec3 forward;
            /// @brief Droite de l'image.
            Vec3 right;
            /// @brief Haut de l'image.
            Vec3 up;
        };
        /// @brief Calcule les axes de la caméra, qui regarde le centre de la carte.
        [[nodiscard]] Basis Axes() const;
        /// @brief Distance focale en pixels, d'après le champ de vision et la hauteur de l'image.
        static double FocalLength(Viewport viewport);

        /// @brief Largeur de la carte, en cases.
        int mapWidth;
        /// @brief Profondeur de la carte, en cases.
        int mapHeight;
        /// @brief Angle autour de la carte, en radians.
        double yaw{0.0};
        /// @brief Inclinaison au-dessus du sol, en radians.
        double pitch{0.0};
        /// @brief Distance au centre de la carte.
        double distance{0.0};
    };
}
