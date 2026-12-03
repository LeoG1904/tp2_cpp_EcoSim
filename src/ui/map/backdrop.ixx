/**
 * @file
 * @brief Le décor de la vue 3D : ciel, soleil, nuages, mer et socle de l'île.
 */
export module ecosim.backdrop;

import std;
export import ecosim.scene3d;

export namespace ecosim {
    /// @brief Hauteur de la ligne d'horizon, au plus, en part de la hauteur de l'image.
    /// @ingroup interface
    inline constexpr double LowestHorizon{0.42};
    /// @brief Nombre de nuages autour de la carte.
    /// @ingroup interface
    inline constexpr int CloudCount{9};

    /// @brief La profondeur à laquelle se trouve la mer sous le sol de la carte, en cases : plus la carte est grande, plus le socle est épais.
    /// @ingroup interface
    [[nodiscard]] double SeaDepth(int mapWidth, int mapHeight);

    /// @brief L'ordonnée de la ligne d'horizon, en pixels.
    ///
    /// L'horizon reste derrière la carte : il est placé au-dessus de son coin le plus lointain, et jamais plus bas que LowestHorizon. Une valeur nulle ou négative signifie qu'aucun ciel n'est visible.
    /// @ingroup interface
    /// @param camera Point de vue.
    /// @param mapWidth Largeur de la carte, en cases.
    /// @param mapHeight Hauteur de la carte, en cases.
    /// @param viewport Taille de l'image.
    [[nodiscard]] int HorizonLine(const OrbitCamera& camera, int mapWidth, int mapHeight, Viewport viewport);

    /// @brief Construit le décor, à dessiner avant les polygones de la carte.
    ///
    /// Il couvre toute l'image : le ciel au-dessus de l'horizon, la mer en dessous, puis le socle de l'île. Il ne lit ni les cases ni les animaux et ne tire rien du hasard de la simulation. Seul le socle suit le contour de la carte : le reste a un nombre de polygones borné quelle que soit sa taille.
    /// @ingroup interface
    /// @param camera Point de vue.
    /// @param mapWidth Largeur de la carte, en cases.
    /// @param mapHeight Hauteur de la carte, en cases.
    /// @param viewport Taille de l'image.
    /// @param time Temps réel écoulé, en secondes : il fait dériver les nuages et bouger l'eau.
    /// @param season Saison, qui colore le ciel, le soleil et la mer ; rien sans saisons.
    /// @return Les polygones dans l'ordre de dessin.
    [[nodiscard]] std::vector<Face> BuildBackdrop(const OrbitCamera& camera, int mapWidth, int mapHeight,
                                                  Viewport viewport, double time,
                                                  std::optional<Season> season = std::nullopt);
}
