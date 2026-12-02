/**
 * @file
 * @brief Le remplissage des polygones de la scène 3D par la carte graphique (Direct3D 11).
 */
export module ecosim.gpu_scene;

import std;
export import ecosim.scene3d;

export namespace ecosim {
    /// @brief Durées de la dernière image dessinée par la carte graphique, en millisecondes.
    /// @ingroup affichage
    struct GpuTimings {
        /// @brief Découpe des polygones en triangles et écriture dans la mémoire de la carte graphique.
        double fillMs{0.0};
        /// @brief Dessin par la carte graphique, jusqu'à la lecture de l'image.
        double drawMs{0.0};
        /// @brief Copie de l'image dans celle de la fenêtre.
        double copyMs{0.0};
    };

    /// @brief Le processeur graphique que Direct3D doit utiliser.
    /// @ingroup affichage
    enum class GpuChoice {
        Default, ///< Celui que Windows choisit pour l'application, souvent le processeur graphique intégré d'un portable.
        Discrete ///< Celui qui a le plus de mémoire vidéo, en général la carte graphique dédiée ; à défaut, le choix de Windows.
    };

    /// @brief Remplit les polygones de la scène 3D avec la carte graphique, puis copie l'image dans celle de la fenêtre.
    ///
    /// Les polygones arrivent déjà projetés et rangés dans l'ordre de dessin (ecosim::BuildScene) : la carte graphique les remplit dans cet ordre, sans tampon de profondeur. Le résultat est donc le même qu'avec GDI. Les polygones non convexes, comme une touffe d'herbe, sont découpés en triangles (ecosim::Triangulate). Si la carte graphique n'est pas utilisable, IsAvailable() est faux et l'appelant dessine avec GDI.
    /// @ingroup affichage
    class GpuScene {
    public:
        /// @brief Prépare Direct3D 11 sur la carte graphique ; l'objet reste inutilisable si elle n'est pas disponible.
        /// @param choice Processeur graphique à utiliser.
        explicit GpuScene(GpuChoice choice = GpuChoice::Default);
        ~GpuScene();

        GpuScene(const GpuScene&) = delete;
        GpuScene& operator=(const GpuScene&) = delete;

        /// @brief Vrai tant que la carte graphique peut dessiner.
        bool IsAvailable() const;

        /// @brief Dessine les polygones dans l'image d'une surface GDI.
        /// @param surface Surface GDI (HDC) qui reçoit l'image, de la taille width par height.
        /// @param faces Polygones dans l'ordre de dessin.
        /// @param width Largeur de l'image, en pixels.
        /// @param height Hauteur de l'image, en pixels.
        /// @param background Couleur du fond.
        /// @return Vrai si l'image est dessinée ; faux si la carte graphique a échoué, auquel cas elle n'est plus utilisée.
        bool Draw(void* surface, const std::vector<Face>& faces, int width, int height, Color background);

        /// @brief Les durées de la dernière image dessinée.
        const GpuTimings& LastTimings() const;

    private:
        /// @brief Les objets Direct3D ; défini dans le fichier source pour que Windows n'apparaisse pas ici.
        struct Device;

        /// @brief Objets Direct3D ; vide quand la carte graphique n'est pas utilisable.
        std::unique_ptr<Device> device;
        /// @brief Durées de la dernière image.
        GpuTimings timings;
    };
}
