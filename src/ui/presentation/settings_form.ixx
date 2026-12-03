/**
 * @file
 * @brief Le formulaire des réglages de l'accueil.
 */
export module ecosim.settings_form;

import std;
export import ecosim.settings;
export import ecosim.species_style;

export namespace ecosim {
    /// @brief Un réglage affiché : son nom, ses limites et la valeur qu'il modifie.
    /// @ingroup interface
    struct SettingField {
        /// @brief Colonne : 0 pour le terrain, puis une par espèce.
        std::size_t column;
        /// @brief Nom affiché.
        std::string label;
        /// @brief Plus petite valeur autorisée.
        int minimum;
        /// @brief Plus grande valeur autorisée.
        int maximum;
        /// @brief Lit la valeur dans les réglages, en entier : un réglage vrai ou faux vaut 1 ou 0.
        std::function<int(const SimulationSettings&)> read;
        /// @brief Écrit une nouvelle valeur dans les réglages, avec les changements qu'elle entraîne.
        std::function<void(SimulationSettings&, int)> write;
    };

    /// @brief Titre d'une colonne.
    /// @ingroup interface
    [[nodiscard]] std::string ColumnTitle(std::size_t column);
    /// @brief Couleur d'une colonne.
    /// @ingroup interface
    [[nodiscard]] Color ColumnColor(std::size_t column);
    /// @brief Tous les réglages de l'accueil.
    /// @ingroup interface
    [[nodiscard]] const std::vector<SettingField>& SettingFields();
    /// @brief Nom d'un préréglage.
    /// @ingroup interface
    [[nodiscard]] std::string PresetName(Preset preset);
    /// @brief Description d'un préréglage.
    /// @ingroup interface
    [[nodiscard]] std::string PresetDescription(Preset preset);
    /// @brief Nombre de cases à partir duquel l'accueil prévient que la carte risque d'être lente.
    /// @ingroup interface
    inline constexpr long long LargeMapCells{20000};
    /// @brief L'avertissement d'une grande carte, ou un texte vide.
    /// @ingroup interface
    [[nodiscard]] std::string MapWarning(const SimulationSettings& settings);
    /// @brief Le texte du bouton des saisons : « Saisons : coupées » ou « Saisons : 25 générations ».
    /// @param seasonLength Nombre de générations d'une saison.
    /// @ingroup interface
    [[nodiscard]] std::string SeasonButtonLabel(int seasonLength);
    /// @brief La phrase d'introduction de l'encadré des saisons : comment les activer, ou comment lire leurs effets.
    /// @param seasonLength Nombre de générations d'une saison.
    /// @ingroup interface
    [[nodiscard]] std::string SeasonSummary(int seasonLength);
    /// @brief L'effet d'une saison sur la repousse, par exemple « Herbe : 200 % ».
    /// @ingroup interface
    [[nodiscard]] std::string SeasonGrowthLabel(Season season);
    /// @brief L'effet d'une saison sur les naissances, par exemple « Naissances : 150 % ».
    /// @ingroup interface
    [[nodiscard]] std::string SeasonBirthLabel(Season season);
    /// @brief Le texte du bouton de l'île : « Île : activée » ou « Île : coupée ».
    /// @ingroup interface
    [[nodiscard]] std::string IslandButtonLabel(bool enabled);
    /// @brief Le texte du bouton des biomes : « Biomes : coupés » ou « Biomes : activés ».
    /// @ingroup interface
    [[nodiscard]] std::string BiomeButtonLabel(bool enabled);
    /// @brief La phrase d'introduction de l'encadré des biomes.
    /// @ingroup interface
    [[nodiscard]] std::string BiomeSummary(bool enabled);
    /// @brief Ce qu'un biome change, un effet par ligne, par exemple « Marche : 50 % » ; rien pour la prairie ordinaire.
    /// @ingroup interface
    [[nodiscard]] std::vector<std::string> BiomeLabels(Biome biome);

    /// @brief La saisie d'une valeur au clavier, appliquée seulement à la validation.
    /// @ingroup interface
    class SettingEditor {
    public:
        /// @brief Commence la saisie ; le premier chiffre remplacera la valeur actuelle.
        void Begin(std::size_t field, SimulationSettings& settings);
        /// @brief Ajoute un chiffre, sans dépasser la longueur de la limite haute du réglage.
        void Type(int digit);
        /// @brief Efface le dernier chiffre, ou toute la valeur sélectionnée.
        void Erase();
        /// @brief Applique la valeur, ramenée dans les limites ; une saisie vide garde l'ancienne.
        void Commit(SimulationSettings& settings);
        /// @brief Abandonne la saisie.
        void Cancel();

        /// @brief Réglage en cours de saisie, le cas échéant.
        [[nodiscard]] std::optional<std::size_t> Field() const noexcept;
        /// @brief Texte saisi.
        [[nodiscard]] const std::string& Text() const noexcept;
        /// @brief Vrai tant que la valeur entière est sélectionnée.
        [[nodiscard]] bool IsSelected() const noexcept;

    private:
        /// @brief Réglage en cours de saisie ; vide s'il n'y en a pas.
        std::optional<std::size_t> field;
        /// @brief Chiffres tapés.
        std::string text;
        /// @brief Vrai tant que le premier chiffre doit remplacer la valeur.
        bool selected{false};
    };
}
