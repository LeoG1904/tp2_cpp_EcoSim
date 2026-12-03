/**
 * @file
 * @brief Le dessin des animations avec Direct2D : transparence, halos et bords lissés.
 */
export module ecosim.effect_painter;

import std;
export import ecosim.effects;

export namespace ecosim {
    /// @brief Dessine les formes des animations (ecosim::BuildEffects) par-dessus une image GDI, avec Direct2D.
    ///
    /// Direct2D utilise la carte graphique quand il le peut, et son dessin logiciel sinon. Seul le rectangle qui contient les formes est traité. Si Direct2D échoue, les animations ne sont pas dessinées : le reste de l'image n'est pas touché.
    /// @ingroup affichage
    class EffectPainter {
    public:
        /// @brief Ne crée aucun objet Direct2D : ils le sont au premier dessin.
        EffectPainter();
        ~EffectPainter();

        EffectPainter(const EffectPainter&) = delete;
        EffectPainter& operator=(const EffectPainter&) = delete;

        /// @brief Dessine les formes dans l'ordre de la liste.
        /// @param surface Surface GDI (HDC) à compléter, de la taille width par height.
        /// @param sprites Formes ; rien n'est fait si la liste est vide.
        /// @param width Largeur de l'image, en pixels.
        /// @param height Hauteur de l'image, en pixels.
        /// @return Vrai si les formes sont dessinées, ou s'il n'y en avait pas.
        bool Draw(void* surface, std::span<const EffectSprite> sprites, int width, int height);

    private:
        /// @brief Les objets Direct2D ; défini dans le fichier source pour que Windows n'apparaisse pas ici.
        struct Resources;

        /// @brief Objets Direct2D, créés au premier dessin.
        std::unique_ptr<Resources> resources;
    };
}
