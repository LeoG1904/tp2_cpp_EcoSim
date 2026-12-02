/**
 * @file
 * @brief La construction de la scène 2D : les animaux vus de dessus, en disques et en traits.
 */
export module ecosim.flat_scene;

import std;
export import ecosim.flat_view;
export import ecosim.simulation;
export import ecosim.species_style;
export import ecosim.workers;

export namespace ecosim {
    /// @brief Ce que représente une forme de la scène 2D.
    /// @ingroup interface
    enum class ShapeKind {
        Disc, ///< Un disque plein : le corps, la tête ou un détail.
        Stroke, ///< Un trait épais aux bouts ronds : une oreille, une queue ou un bois.
        Dot ///< Un carré de deux pixels : un animal vu de très loin.
    };

    /// @brief Une forme déjà placée à l'écran, en pixels entiers : GDI et la carte graphique la dessinent de la même façon.
    /// @ingroup interface
    struct FlatShape {
        /// @brief Nature de la forme.
        ShapeKind kind;
        /// @brief Disque : abscisse du centre. Trait : abscisse du départ. Carré : abscisse du coin haut gauche.
        int x;
        /// @brief Disque : ordonnée du centre. Trait : ordonnée du départ. Carré : ordonnée du coin haut gauche.
        int y;
        /// @brief Trait : abscisse de l'arrivée ; inutilisée sinon.
        int endX;
        /// @brief Trait : ordonnée de l'arrivée ; inutilisée sinon.
        int endY;
        /// @brief Disque : distance du centre au bord, en pixels, sans compter le pixel du centre. Trait : épaisseur. Carré : côté.
        int size;
        /// @brief Couleur de la forme.
        Color color;
    };

    /// @brief Transforme les animaux en formes à dessiner, dans l'ordre : les espèces dans l'ordre du catalogue, donc les chasseurs au-dessus des proies, puis chaque animal du plus ancien au plus récent.
    ///
    /// Un animal hors de l'écran n'est pas dessiné. Vu de très loin (corps de moins de 1,5 pixel), il devient un carré de deux pixels. Sinon il est fait d'un corps et d'une tête, puis, si son corps fait au moins 3 pixels de rayon, des détails de son âge ou de son sexe.
    ///
    /// Avec des workers, les animaux sont partagés entre les threads par paquets ; le résultat est identique, forme pour forme, à celui d'un seul thread. Sous 8 192 animaux, les workers ne sont pas réveillés : le calcul est plus court que leur réveil.
    /// @ingroup interface
    /// @param animals Animaux à dessiner, dont les nouveau-nés sont déjà rattachés au trajet de leur parent (ecosim::AttachNewbornsToParents).
    /// @param progress Part écoulée de la génération, de 0 à 1.
    /// @param view Zoom et position de la carte.
    /// @param screen Taille de l'image.
    /// @param workers Groupe de threads qui partage le travail ; nul pour tout faire sur le thread appelant. Un seul thread à la fois doit l'utiliser.
    /// @return Les formes dans l'ordre de dessin.
    [[nodiscard]] std::vector<FlatShape> BuildFlatShapes(std::span<const AnimalSnapshot> animals, double progress,
                                           const FlatView& view, Viewport screen, WorkerPool* workers = nullptr);
}
