/**
 * @file
 * @brief Les pouvoirs divins : ce que l'utilisateur déclenche sur la carte, et la propagation de l'incendie.
 */
export module ecosim.powers;

import std;
export import ecosim.world;

export namespace ecosim {
    /// @brief Un pouvoir que l'utilisateur déclenche sur une case.
    /// @ingroup moteur
    enum class GodPower {
        Lightning, ///< La foudre : tue autour de la case et grille son herbe.
        Fire, ///< L'incendie : allume la case et ses voisines, le feu se propage ensuite seul.
        Rain, ///< La pluie : herbe et eau au maximum, feu éteint.
        Manna ///< La manne : les animaux sont rassasiés et reposés.
    };
    /// @brief Tous les pouvoirs, dans l'ordre de leurs boutons.
    /// @ingroup moteur
    inline constexpr std::array<GodPower, 4> GodPowers{GodPower::Lightning, GodPower::Fire, GodPower::Rain,
                                                       GodPower::Manna};
    /// @brief Herbe qu'une case doit porter pour que le feu d'une voisine l'atteigne.
    /// @ingroup moteur
    inline constexpr int FireFuel{5};

    /// @brief Rayon d'un pouvoir, en cases, autour du centre de la case visée.
    /// @ingroup moteur
    [[nodiscard]] constexpr double RadiusOf(const GodPower power) noexcept {
        switch (power) {
            case GodPower::Lightning:
            case GodPower::Fire: break;
            case GodPower::Rain:
            case GodPower::Manna: return 3.0;
        }
        // La foudre et le départ d'un feu couvrent un carré de 3 cases de côté.
        return 1.5;
    }

    /// @brief Vrai si le pouvoir lancé sur une case atteint un point de la carte.
    /// @param power Pouvoir.
    /// @param target Case visée.
    /// @param point Endroit examiné, par exemple la position d'un animal.
    /// @ingroup moteur
    [[nodiscard]] bool Reaches(GodPower power, Position target, Point point);

    /// @brief Applique à la carte les effets d'un pouvoir ; les animaux sont traités par la simulation.
    ///
    /// La foudre laisse des cendres, l'incendie allume ses cases, la pluie fait pousser l'herbe et éteint tout ; la manne ne change pas la carte. L'eau et les obstacles ne changent jamais.
    /// @param world Carte à modifier.
    /// @param power Pouvoir.
    /// @param target Case visée.
    /// @ingroup moteur
    void StrikeCells(World& world, GodPower power, Position target);

    /// @brief Fait passer une génération au feu et aux cendres.
    ///
    /// Chaque case en feu essaie d'allumer ses quatre voisines, selon leur biome (BiomeEffects::ignitionPercent) ; une voisine doit porter au moins FireFuel d'herbe et ne pas être déjà brûlée. Puis les feux et les cendres vieillissent. Le hasard ne dépend que de la graine, de la case et de la génération : il ne touche pas celui de la simulation.
    /// @param world Carte à modifier.
    /// @param seed Graine de la partie.
    /// @param generation Numéro de la génération calculée.
    /// @return Vrai s'il reste du feu ou des cendres.
    /// @ingroup moteur
    bool SpreadFire(World& world, std::uint32_t seed, int generation);
}
