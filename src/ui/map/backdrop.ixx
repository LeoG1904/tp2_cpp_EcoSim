/**
 * @file
 * @brief Le décor de la vue 3D : ciel, soleil, nuages, mer et rivage.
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

    /// @brief Pour une carte qui n'est pas une île, la profondeur de la mer sous son sol, en cases : plus la carte est grande, plus le socle est épais.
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
    /// Il couvre toute l'image : le ciel au-dessus de l'horizon, la mer en dessous, puis les rivages. La mer et les lacs de la carte ont le même dessin : leur eau au plus bas (ecosim::IsLowWater) est celle du décor, avec hauts-fonds et écume le long de la terre. Une carte qui n'est pas une île (World::IsIsland) est de plus posée sur un socle de terre et de roche. Il ne lit pas les animaux et ne tire rien du hasard de la simulation. Les rivages, le socle, les surfaces des lacs et le découpage du fond grossissent avec la carte.
    /// @ingroup interface
    /// @param camera Point de vue.
    /// @param world Carte : sa taille et la place de son eau.
    /// @param viewport Taille de l'image.
    /// @param time Temps réel écoulé, en secondes : il fait dériver les nuages et bouger l'eau.
    /// @param season Saison, qui colore le ciel, le soleil et la mer ; rien sans saisons.
    /// @return Les polygones dans l'ordre de dessin.
    [[nodiscard]] std::vector<Face> BuildBackdrop(const OrbitCamera& camera, const World& world,
                                                  Viewport viewport, double time,
                                                  std::optional<Season> season = std::nullopt);
}
