/**
 * @file
 * @brief L'apparence de chaque espèce.
 */
export module ecosim.species_style;

import std;
export import ecosim.species;
export import ecosim.season;
export import ecosim.powers;

export namespace ecosim {
    /// @brief Une couleur : rouge, vert et bleu, de 0 à 255.
    /// @ingroup interface
    struct Color {
        /// @brief Part de rouge.
        int red;
        /// @brief Part de vert.
        int green;
        /// @brief Part de bleu.
        int blue;
    };

    /// @brief L'apparence propre à un sexe.
    /// @ingroup interface
    struct SexLook {
        /// @brief Couleur du corps : le mâle est plus foncé, la femelle plus claire.
        Color body;
        /// @brief Couleur du détail qui distingue : bois, oreilles, crinière, museau ou bout de queue.
        Color accent;
    };

    /// @brief Taille d'un jeune à l'écran, en part de celle d'un adulte.
    ///
    /// Elle ne concerne que le dessin : les collisions utilisent le même corps à tout âge.
    /// @ingroup interface
    inline constexpr double YoungScale{0.65};

    /// @brief La présentation d'une espèce.
    /// @ingroup interface
    struct SpeciesStyle {
        /// @brief Couleur de l'espèce, pour les titres et les courbes.
        Color color;
        /// @brief Apparence de la femelle.
        SexLook female;
        /// @brief Apparence du mâle.
        SexLook male;
        /// @brief Apparence d'un jeune, la même pour les deux sexes ; le détail est celui des jeunes de l'espèce.
        SexLook young;
        /// @brief Nom du réglage d'instinct.
        std::string instinctLabel;
        /// @brief Limite haute de l'instinct.
        int instinctMaximum;
        /// @brief Longueur du corps, en fraction de case.
        double length;
        /// @brief Largeur du corps.
        double thickness;
        /// @brief Hauteur du modèle 3D.
        double height;
    };

    /// @brief L'apparence d'une espèce.
    /// @ingroup interface
    [[nodiscard]] const SpeciesStyle& StyleOf(AnimalKind kind);
    /// @brief L'échelle du dessin d'après le gène de taille ; 1 sans génétique.
    /// @ingroup interface
    [[nodiscard]] double SizeScale(const std::optional<Genes>& genes);

    /// @brief Nombre de paliers de couleur de l'herbe en 2D, entre une case nue et une case pleine.
    /// @ingroup interface
    inline constexpr int GrassShades{10};
    /// @brief La quantité d'herbe que la couleur d'une case montre en 2D : arrondie au palier le plus proche.
    ///
    /// La simulation garde la quantité exacte. Moins de couleurs différentes, ce sont moins de cases à repeindre quand l'herbe pousse.
    /// @param vegetation Quantité d'herbe de la case, de 0 à Cell::MaxVegetation.
    /// @ingroup interface
    [[nodiscard]] int ShownVegetation(int vegetation);

    /// @brief La couleur d'un sol, d'autant plus claire que son palier est haut.
    /// @ingroup interface
    [[nodiscard]] Color LevelTint(Color ground, int elevation);
    /// @brief Sable des plages d'une île.
    /// @ingroup interface
    inline constexpr Color BeachSand{222, 202, 148};
    /// @brief L'eau loin de toute terre, en 2D : mer comme lac.
    /// @ingroup interface
    inline constexpr Color DeepWater{36, 92, 140};
    /// @brief L'eau le long d'une terre : en 2D, et en 3D pour l'eau en hauteur.
    /// @ingroup interface
    inline constexpr Color ShallowWater{66, 146, 170};
    /// @brief Dernier palier où une côte a une plage ; plus haute, elle est une falaise.
    /// @ingroup interface
    inline constexpr int BeachLevel{1};
    /// @brief Premier palier où le sol laisse voir la roche.
    /// @ingroup interface
    inline constexpr int RockLevel{5};
    /// @brief Premier palier enneigé.
    /// @ingroup interface
    inline constexpr int SnowLevel{7};
    /// @brief La couleur d'un sommet : rocheuse à partir de RockLevel, enneigée à partir de SnowLevel, de plus en plus marquée en montant.
    /// @param ground Couleur de la case sans la hauteur ; il en reste une trace, qui montre l'herbe.
    /// @param elevation Palier de la case ; sous RockLevel, la couleur est inchangée.
    /// @ingroup interface
    [[nodiscard]] Color SummitTint(Color ground, int elevation);

    /// @brief Vrai à cet âge pour un jeune, qui ne peut pas encore se reproduire (Animal::AdultAge).
    /// @ingroup interface
    [[nodiscard]] bool IsYoung(int age);
    /// @brief L'apparence d'un animal : celle des jeunes de l'espèce, sinon celle de son sexe.
    /// @ingroup interface
    [[nodiscard]] const SexLook& LookOf(AnimalKind kind, Sex sex, int age);
    /// @brief Le nom d'une saison : « Printemps », « Été », « Automne » ou « Hiver ».
    /// @ingroup interface
    [[nodiscard]] std::string SeasonName(Season season);
    /// @brief La couleur de l'herbe et du sol d'une prairie selon la saison : vive au printemps, jaunie en été, rousse en automne, enneigée en hiver.
    /// @param ground Couleur sans saison.
    /// @param season Saison ; rien, sans saisons : la couleur est inchangée.
    /// @ingroup interface
    [[nodiscard]] Color SeasonTint(Color ground, std::optional<Season> season);
    /// @brief Le fond sombre d'une saison, derrière les courbes et sur l'accueil : discret, pour que le reste se lise.
    /// @ingroup interface
    [[nodiscard]] Color SeasonBandColor(Season season);
    /// @brief Le nom d'un biome : « Prairie », « Forêt », « Désert » ou « Marais ».
    /// @ingroup interface
    [[nodiscard]] std::string BiomeName(Biome biome);
    /// @brief La couleur d'une prairie selon son biome : sombre en forêt, sableuse au désert, bleu-vert au marais.
    /// @param ground Couleur de la prairie ordinaire, qui garde la trace de la quantité d'herbe.
    /// @param biome Biome ; Biome::Meadow laisse la couleur inchangée.
    /// @ingroup interface
    [[nodiscard]] Color BiomeTint(Color ground, Biome biome);
    /// @brief La couleur du feuillage d'un arbre de la forêt : il suit la saison, mais reste visible sur la neige.
    /// @ingroup interface
    [[nodiscard]] Color LeafColor(std::optional<Season> season);
    /// @brief La couleur d'une case marquée par le feu : orangée quand elle brûle, charbonneuse sous les cendres.
    /// @param ground Couleur de la case sans le feu.
    /// @param burning Vrai si la case est en feu.
    /// @param scorched Vrai si elle est couverte de cendres.
    /// @ingroup interface
    [[nodiscard]] Color FireTint(Color ground, bool burning, bool scorched);
    /// @brief La couleur d'un animal malade de la peste : celle de son pelage, tirée vers un vert maladif.
    /// @ingroup interface
    [[nodiscard]] Color SickTint(Color body);
    /// @brief Le nom d'un pouvoir divin, écrit sur son bouton.
    /// @ingroup interface
    [[nodiscard]] std::string PowerName(GodPower power);
    /// @brief Ce que fait un pouvoir divin, en quelques mots, pour le bandeau d'aide.
    /// @ingroup interface
    [[nodiscard]] std::string PowerHelp(GodPower power);
}
