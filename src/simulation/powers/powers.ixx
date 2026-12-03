/**
 * @file
 * @brief Les pouvoirs divins : ce que l'utilisateur déclenche sur la carte, et la propagation de l'incendie et de la peste.
 */
export module ecosim.powers;

import std;
export import ecosim.world;
export import ecosim.animal;

export namespace ecosim {
    /// @brief Un pouvoir que l'utilisateur déclenche sur une case.
    /// @ingroup moteur
    enum class GodPower {
        Lightning, ///< La foudre : tue autour de la case et grille son herbe.
        Fire, ///< L'incendie : allume la case et ses voisines, le feu se propage ensuite seul.
        Rain, ///< La pluie : herbe et eau au maximum, feu éteint.
        Manna, ///< La manne : les animaux sont rassasiés et reposés.
        Plague, ///< La peste : rend malades les animaux proches, qui contaminent les autres.
        Tornado, ///< La tornade : emporte les animaux au loin et arrache l'herbe.
        Spring ///< La source : des prairies deviennent de l'eau.
    };
    /// @brief Tous les pouvoirs, dans l'ordre de leurs boutons.
    /// @ingroup moteur
    inline constexpr std::array<GodPower, 7> GodPowers{GodPower::Lightning, GodPower::Fire,   GodPower::Rain,
                                                       GodPower::Manna,     GodPower::Plague, GodPower::Tornado,
                                                       GodPower::Spring};
    /// @brief Herbe qu'une case doit porter pour que le feu d'une voisine l'atteigne.
    /// @ingroup moteur
    inline constexpr int FireFuel{5};
    /// @brief Nombre de générations qu'un animal reste malade de la peste.
    /// @ingroup moteur
    inline constexpr int SicknessDuration{5};
    /// @brief Distance, en cases, à laquelle un malade peut contaminer un autre animal.
    /// @ingroup moteur
    inline constexpr double ContagionRadius{1.0};
    /// @brief Chance, en %, qu'un malade contamine un voisin pendant une génération.
    /// @ingroup moteur
    inline constexpr int ContagionPercent{8};
    /// @brief Chance, en %, qu'un malade meure à la fin de sa maladie ; sinon il guérit et reste immunisé.
    /// @ingroup moteur
    inline constexpr int PlagueMortalityPercent{50};

    /// @brief Rayon d'un pouvoir, en cases, autour du centre de la case visée.
    /// @ingroup moteur
    [[nodiscard]] constexpr double RadiusOf(const GodPower power) noexcept {
        switch (power) {
            case GodPower::Lightning:
            case GodPower::Fire: break;
            case GodPower::Rain:
            case GodPower::Manna: return 3.0;
            case GodPower::Plague: return 2.0;
            case GodPower::Tornado: return 2.5;
            // La case visée et ses quatre voisines.
            case GodPower::Spring: return 1.0;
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

    /// @brief Applique à la carte les effets d'un pouvoir ; les animaux sont traités par StrikeAnimals.
    ///
    /// La foudre laisse des cendres, l'incendie allume ses cases, la pluie fait pousser l'herbe et éteint tout, la tornade arrache l'herbe, la source change les prairies en eau sans changer leur hauteur ; la manne et la peste ne changent pas la carte. L'eau et les obstacles déjà là ne changent jamais.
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

    /// @brief Applique aux animaux les effets d'un pouvoir, après ceux de la carte (StrikeCells).
    ///
    /// La foudre tue, la pluie abreuve, la manne rassasie, la peste rend malade, la tornade dépose sur une prairie à plus de deux rayons de la case visée (ou n'importe où s'il n'y en a pas). La source ramène sur la prairie la plus proche les animaux qui se retrouvent dans l'eau ; sans aucune prairie, ils meurent. L'incendie ne fait rien ici : il tue ceux qui sont sur une case en feu, ce que gère la simulation. Les animaux tués restent dans la liste.
    /// @param world Carte déjà modifiée par le pouvoir.
    /// @param animals Tous les animaux.
    /// @param power Pouvoir.
    /// @param target Case visée.
    /// @param seed Graine de ce lancer : elle décide où la tornade dépose les animaux.
    /// @ingroup moteur
    void StrikeAnimals(const World& world, std::span<const std::unique_ptr<Animal>> animals, GodPower power,
                       Position target, std::uint32_t seed);

    /// @brief Fait passer une génération à la peste.
    ///
    /// Chaque malade peut contaminer les animaux sains et non immunisés à moins de ContagionRadius, quelle que soit leur espèce (ContagionPercent). Puis la maladie de chacun avance ; quand elle se termine, il meurt (PlagueMortalityPercent) ou reste immunisé. Les nouveaux malades ne contaminent qu'à la génération suivante. Le hasard ne dépend que de la graine, des animaux et de la génération : l'ordre de la liste ne compte pas, et le hasard de la simulation n'est pas touché.
    /// @param world Carte, pour chercher les voisins.
    /// @param animals Tous les animaux.
    /// @param seed Graine de la partie.
    /// @param generation Numéro de la génération calculée.
    /// @return Vrai s'il reste des malades.
    /// @ingroup moteur
    bool SpreadPlague(const World& world, std::span<const std::unique_ptr<Animal>> animals, std::uint32_t seed,
                      int generation);
}
