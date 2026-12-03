/**
 * @file
 * @brief Le remplissage des polygones de la scène 3D par la carte graphique (Direct3D 11).
 */
export module ecosim.gpu_scene;

import std;
export import ecosim.scene3d;
export import ecosim.flat_scene;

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

    /// @brief Dessine avec la carte graphique : Direct3D remplit les polygones de la scène 3D, et Direct2D dessine les animaux de la 2D sur le fond, puis l'image est copiée dans celle de la fenêtre.
    ///
    /// En 3D, les polygones arrivent déjà projetés et rangés dans l'ordre de dessin (ecosim::BuildScene) : la carte graphique les remplit dans cet ordre, sans tampon de profondeur. Le résultat est donc le même qu'avec GDI. Les polygones non convexes, comme une touffe d'herbe, sont découpés en triangles (ecosim::Triangulate). En 2D, Direct2D dessine les disques et les traits (ecosim::BuildFlatShapes) sur l'image de fond, avec lissage des bords. Si la carte graphique n'est pas utilisable, IsAvailable() est faux et l'appelant dessine avec GDI.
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
        [[nodiscard]] bool IsAvailable() const noexcept;

        /// @brief Dessine les polygones dans l'image d'une surface GDI.
        /// @param surface Surface GDI (HDC) qui reçoit l'image, de la taille width par height.
        /// @param faces Polygones dans l'ordre de dessin.
        /// @param width Largeur de l'image, en pixels.
        /// @param height Hauteur de l'image, en pixels.
        /// @param background Couleur du fond.
        /// @param workers Groupe de threads qui découpe les polygones en triangles et écrit les sommets ; nul pour tout faire sur le thread appelant. Un seul thread à la fois doit l'utiliser.
        /// @param backdrop Polygones dessinés avant les autres, comme le décor derrière la carte ; ils ne sont pas recopiés avec eux.
        /// @return Vrai si l'image est dessinée ; faux si la carte graphique a échoué, auquel cas elle n'est plus utilisée.
        bool Draw(void* surface, std::span<const Face> faces, int width, int height, Color background,
                  WorkerPool* workers = nullptr, std::span<const Face> backdrop = {});

        /// @brief Dit si le fond de la 2D gardé par la carte graphique est celui de cette version et de cette taille.
        /// @param version Version du fond (ecosim::GroundCache::Version).
        /// @param width Largeur de l'image, en pixels.
        /// @param height Hauteur de l'image, en pixels.
        [[nodiscard]] bool HasBackground(std::uint64_t version, int width, int height) const;

        /// @brief Relit le fond de la 2D dans une surface GDI et le garde dans la mémoire de la carte graphique.
        /// @param surface Surface GDI (HDC) qui porte le fond, de la taille width par height.
        /// @param width Largeur de l'image, en pixels.
        /// @param height Hauteur de l'image, en pixels.
        /// @param version Version du fond, que HasBackground comparera.
        /// @return Vrai si le fond est gardé.
        bool SetBackground(void* surface, int width, int height, std::uint64_t version);

        /// @brief Dessine les formes des animaux sur le fond gardé avec Direct2D, puis copie l'image dans une surface GDI.
        /// @param surface Surface GDI (HDC) qui reçoit l'image, de la taille width par height.
        /// @param shapes Formes dans l'ordre de dessin.
        /// @param width Largeur de l'image, en pixels.
        /// @param height Hauteur de l'image, en pixels.
        /// @return Vrai si l'image est dessinée ; faux sans fond de cette taille, ou si la carte graphique a échoué.
        bool DrawShapes(void* surface, std::span<const FlatShape> shapes, int width, int height);

        /// @brief Les durées de la dernière image dessinée.
        [[nodiscard]] const GpuTimings& LastTimings() const noexcept;

    private:
        /// @brief Les objets Direct3D ; défini dans le fichier source pour que Windows n'apparaisse pas ici.
        struct Device;

        /// @brief Objets Direct3D ; vide quand la carte graphique n'est pas utilisable.
        std::unique_ptr<Device> device;
        /// @brief Durées de la dernière image.
        GpuTimings timings;
    };
}
