/**
 * @file
 * @brief Les animations des pouvoirs divins et du feu : leur déroulement et les formes à dessiner à chaque instant.
 */
export module ecosim.effects;

import std;
export import ecosim.flat_view;
export import ecosim.powers;
export import ecosim.species_style;

export namespace ecosim {
    /// @brief Avance maximale d'une animation en une image : après une image très lente, elle reste visible.
    /// @ingroup interface
    inline constexpr double MaxEffectStep{0.1};
    /// @brief Nombre de cases en feu au-delà duquel les étincelles et la fumée sont omises.
    /// @ingroup interface
    inline constexpr std::size_t MaxDetailedFires{250};
    /// @brief Nombre maximal de cases en feu qui portent des flammes animées ; au-delà, elles sont réparties.
    /// @ingroup interface
    inline constexpr std::size_t MaxAnimatedFires{500};

    /// @brief Durée de l'animation d'un pouvoir, en secondes réelles.
    /// @ingroup interface
    [[nodiscard]] constexpr double DurationOf(const GodPower power) noexcept {
        switch (power) {
            case GodPower::Lightning: return 0.9;
            case GodPower::Fire: return 1.4;
            case GodPower::Rain: return 2.4;
            case GodPower::Manna:
            case GodPower::Plague: break;
            case GodPower::Tornado: return 2.6;
            case GodPower::Spring: return 2.0;
        }
        return 2.2;
    }

    /// @brief Moment de l'animation où le pouvoir agit sur le monde, en secondes : l'éclair touche, le météore s'écrase, les gouttes ou les grains arrivent au sol, le miasme couvre la zone, la tornade est formée, l'eau jaillit.
    /// @ingroup interface
    [[nodiscard]] constexpr double ImpactTimeOf(const GodPower power) noexcept {
        switch (power) {
            case GodPower::Lightning: return 0.12;
            case GodPower::Fire: return 0.4;
            case GodPower::Rain: return 0.7;
            case GodPower::Manna:
            case GodPower::Tornado: break;
            case GodPower::Plague: return 0.6;
            case GodPower::Spring: return 0.5;
        }
        return 0.9;
    }

    /// @brief Un pouvoir en cours d'animation. Elle suit le temps réel : la pause ne l'arrête pas.
    /// @ingroup interface
    struct PowerEffect {
        /// @brief Pouvoir lancé.
        GodPower power;
        /// @brief Case visée.
        Position cell;
        /// @brief Numéro de l'animation : deux lancers n'ont pas les mêmes détails.
        std::uint32_t number{0};
        /// @brief Temps écoulé depuis le clic, en secondes.
        double age{0.0};
        /// @brief Vrai quand la simulation a reçu le pouvoir.
        bool applied{false};
    };

    /// @brief Où une animation se pose à l'écran.
    /// @ingroup interface
    struct EffectSpot {
        /// @brief Centre de la case, à hauteur du sol.
        ScreenPoint ground;
        /// @brief Côté d'une case à cet endroit, en pixels.
        double cell;
        /// @brief Écrasement d'un cercle posé au sol : 1 vu de dessus, moins en 3D.
        double flattening;
    };

    /// @brief La nature d'une forme d'animation.
    /// @ingroup interface
    enum class SpriteKind {
        Wash, ///< Voile de couleur sur toute l'image.
        Glow, ///< Halo : une ellipse dont la couleur s'efface vers le bord.
        Disc, ///< Ellipse pleine.
        Ring, ///< Contour d'une ellipse.
        Line, ///< Segment aux bouts arrondis.
        Path, ///< Ligne brisée.
        Flame ///< Langue de feu : large à sa base, pointue au sommet.
    };

    /// @brief Une forme à dessiner par-dessus la carte, en pixels et avec transparence.
    /// @ingroup interface
    struct EffectSprite {
        /// @brief Nature de la forme.
        SpriteKind kind{SpriteKind::Disc};
        /// @brief Couleur.
        Color color{255, 255, 255};
        /// @brief Opacité, de 0 à 1.
        double opacity{1.0};
        /// @brief Abscisse du centre, du départ du segment ou de la base de la flamme.
        double x{0.0};
        /// @brief Ordonnée du même point.
        double y{0.0};
        /// @brief Demi-largeur d'une ellipse, ou largeur d'une flamme.
        double width{0.0};
        /// @brief Demi-hauteur d'une ellipse, ou hauteur d'une flamme.
        double height{0.0};
        /// @brief Abscisse de la fin d'un segment, ou penchant de la pointe d'une flamme, en pixels.
        double toX{0.0};
        /// @brief Ordonnée de la fin d'un segment.
        double toY{0.0};
        /// @brief Épaisseur d'un trait ou d'un contour.
        double thickness{1.0};
        /// @brief Sommets d'une ligne brisée ; vide pour les autres formes.
        std::vector<ScreenPoint> points{};
    };

    /// @brief Fait vieillir les animations et retire celles qui sont finies.
    /// @param effects Animations en cours.
    /// @param seconds Temps écoulé, compté au plus pour MaxEffectStep.
    /// @ingroup interface
    void AgeEffects(std::vector<PowerEffect>& effects, double seconds);

    /// @brief L'emplacement d'une case en vue 2D.
    /// @param view Zoom et position de la carte.
    /// @param cell Case.
    /// @ingroup interface
    [[nodiscard]] EffectSpot SpotOnMap(const FlatView& view, Position cell);

    /// @brief L'emplacement d'une case en vue 3D, à la hauteur de son palier ; vide si la case est hors de la carte ou derrière la caméra.
    /// @param camera Point de vue.
    /// @param world Carte, pour le relief.
    /// @param cell Case.
    /// @param viewport Taille de l'image.
    /// @ingroup interface
    [[nodiscard]] std::optional<EffectSpot> SpotInScene(const OrbitCamera& camera, const World& world,
                                                        Position cell, Viewport viewport);

    /// @brief Ajoute les formes d'un pouvoir à un instant de son animation.
    ///
    /// Les détails sont tirés au hasard, mais ne dépendent que de l'animation et de son âge : le hasard de la simulation n'est pas touché.
    /// @param sprites Liste complétée, dans l'ordre de dessin.
    /// @param effect Animation.
    /// @param spot Emplacement de la case visée.
    /// @ingroup interface
    void AddPowerSprites(std::vector<EffectSprite>& sprites, const PowerEffect& effect, const EffectSpot& spot);

    /// @brief Tout ce qui s'anime par-dessus la carte : flammes et fumée des cases qui brûlent, puis les pouvoirs en cours.
    /// @param world Carte affichée.
    /// @param effects Pouvoirs en cours d'animation.
    /// @param time Temps réel écoulé, qui fait bouger les flammes.
    /// @param view Vue 2D.
    /// @param camera Point de vue en 3D ; nul pour la vue 2D.
    /// @param viewport Taille de l'image.
    /// @ingroup interface
    [[nodiscard]] std::vector<EffectSprite> BuildEffects(const World& world, std::span<const PowerEffect> effects,
                                                         double time, const FlatView& view,
                                                         const OrbitCamera* camera, Viewport viewport);
}
