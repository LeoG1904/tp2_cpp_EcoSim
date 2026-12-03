/**
 * @file
 * @brief Liste des réglages et saisie.
 */
module ecosim.settings_form;

import std;

namespace {
    using ecosim::SettingField;
    using ecosim::SimulationSettings;

    /// @brief Le type d'un réglage que le formulaire saisit comme un entier : un entier, ou un booléen saisi comme 0 ou 1.
    template <typename T>
    concept SettingValue = std::same_as<T, int> || std::same_as<T, bool>;

    /// @brief Un réglage qui est simplement un membre des réglages.
    /// @tparam T Type du membre ; il vérifie SettingValue.
    /// @param column Colonne du formulaire.
    /// @param label Nom affiché.
    /// @param minimum Plus petite valeur autorisée.
    /// @param maximum Plus grande valeur autorisée.
    /// @param member Membre des réglages qui porte la valeur.
    template <SettingValue T>
    SettingField Member(const std::size_t column, std::string label, const int minimum, const int maximum,
                        T SimulationSettings::* const member) {
        return {column, std::move(label), minimum, maximum,
                [member](const SimulationSettings& s) { return static_cast<int>(s.*member); },
                [member](SimulationSettings& s, const int value) { s.*member = static_cast<T>(value); }};
    }

    /// @brief Construit la liste des réglages : le terrain, puis les mêmes lignes pour chaque espèce.
    std::vector<SettingField> BuildFields() {
        std::vector<SettingField> fields;
        fields.push_back(Member(0, "Eau (%)", 0, 50, &SimulationSettings::waterPercent));
        fields.push_back(Member(0, "Obstacles (%)", 0, 40, &SimulationSettings::obstaclePercent));
        fields.push_back(Member(0, "Relief (paliers)", 0, ecosim::Cell::MaxElevation, &SimulationSettings::reliefLevels));
        fields.push_back(Member(0, "Repousse végétation", 0, 20, &SimulationSettings::vegetationGrowth));
        fields.push_back(Member(0, "Soif (0 ou 1)", 0, 1, &SimulationSettings::thirstEnabled));
        fields.push_back(Member(0, "Génétique (0 ou 1)", 0, 1, &SimulationSettings::geneticsEnabled));
        // Changer une dimension adapte aussi les populations de départ.
        fields.push_back({0, "Largeur (X)", ecosim::MinMapSize, ecosim::InputLimit,
                          [](const SimulationSettings& s) { return s.mapWidth; },
                          [](SimulationSettings& s, const int width) { ecosim::ResizeMap(s, width, s.mapHeight); }});
        fields.push_back({0, "Hauteur (Y)", ecosim::MinMapSize, ecosim::InputLimit,
                          [](const SimulationSettings& s) { return s.mapHeight; },
                          [](SimulationSettings& s, const int height) { ecosim::ResizeMap(s, s.mapWidth, height); }});
        for (const ecosim::SpeciesInfo& info : ecosim::SpeciesCatalog()) {
            const ecosim::AnimalKind kind = info.kind;
            const ecosim::SpeciesStyle& style = ecosim::StyleOf(kind);
            const std::size_t column = 1 + static_cast<std::size_t>(kind);
            fields.push_back({column, "Nombre au départ", 0, ecosim::InputLimit,
                [kind](const SimulationSettings& s) { return s.species[kind].initialCount; },
                [kind](SimulationSettings& s, const int value) { s.species[kind].initialCount = value; }});
            fields.push_back({column, "Chance de naissance (%)", 0, 100,
                [kind](const SimulationSettings& s) { return s.species[kind].options.birthPercent; },
                [kind](SimulationSettings& s, const int value) { s.species[kind].options.birthPercent = value; }});
            fields.push_back({column, style.instinctLabel, 0, style.instinctMaximum,
                [kind](const SimulationSettings& s) { return s.species[kind].options.instinct; },
                [kind](SimulationSettings& s, const int value) { s.species[kind].options.instinct = value; }});
        }
        return fields;
    }
}

namespace ecosim {
    const std::vector<SettingField>& SettingFields() {
        static const std::vector<SettingField> fields = BuildFields();
        return fields;
    }

    std::string ColumnTitle(const std::size_t column) {
        if (column == 0) return "Terrain";
        return SpeciesCatalog().at(column - 1).pluralName;
    }

    Color ColumnColor(const std::size_t column) {
        if (column == 0) return {120, 200, 130};
        return StyleOf(SpeciesCatalog().at(column - 1).kind).color;
    }

    std::string PresetName(const Preset preset) {
        switch (preset) {
            case Preset::Balance: return "Équilibre";
            case Preset::Famine: return "Famine";
            case Preset::Invasion: return "Invasion";
        }
        return {};
    }

    std::string PresetDescription(const Preset preset) {
        switch (preset) {
            case Preset::Balance: return "Les quatre espèces tiennent souvent 400 générations.";
            case Preset::Famine: return "La végétation ne repousse plus : les herbivores meurent de faim.";
            case Preset::Invasion: return "Des meutes massives prennent les herbivores par surprise et les déciment.";
        }
        return {};
    }

    std::string SeasonButtonLabel(const int seasonLength) {
        if (seasonLength <= 0) return "Saisons : coupées";
        return std::format("Saisons : {} générations", seasonLength);
    }

    std::string SeasonSummary(const int seasonLength) {
        if (seasonLength <= 0) return "Cliquez sur le bouton pour les activer.";
        return "À partir du printemps. 100 % : vos réglages.";
    }

    std::string SeasonGrowthLabel(const Season season) {
        const int percent = EffectsOf(season).growthPercent;
        if (percent == 0) return "Herbe : aucune";
        return std::format("Herbe : {} %", percent);
    }

    std::string SeasonBirthLabel(const Season season) {
        return std::format("Naissances : {} %", EffectsOf(season).birthPercent);
    }

    std::string IslandButtonLabel(const bool enabled) { return enabled ? "Île : activée" : "Île : coupée"; }

    std::string BiomeButtonLabel(const bool enabled) { return enabled ? "Biomes : activés" : "Biomes : coupés"; }

    std::string BiomeSummary(const bool enabled) {
        if (!enabled) return "Cliquez sur le bouton pour les activer.";
        return "Placés selon l'humidité ; le reste est prairie.";
    }

    std::vector<std::string> BiomeLabels(const Biome biome) {
        const BiomeEffects effects = EffectsOf(biome);
        // Seuls les effets qui changent quelque chose sont annoncés.
        const std::array<std::pair<std::string_view, int>, 4> all{{{"Proies repérées", effects.visibilityPercent},
                                                                   {"Herbe", effects.growthPercent},
                                                                   {"Marche", effects.pacePercent},
                                                                   {"Soif", effects.waterPercent}}};
        std::vector<std::string> labels;
        for (const auto& [name, percent] : all) {
            if (percent != 100) labels.push_back(std::format("{} : {} %", name, percent));
        }
        return labels;
    }

    std::string MapWarning(const SimulationSettings& settings) {
        const long long cells = static_cast<long long>(settings.mapWidth) * settings.mapHeight;
        if (cells < LargeMapCells) return {};
        return std::format("Grande carte ({} cases) : la simulation et la 3D risquent d'être lentes.", cells);
    }

    void SettingEditor::Begin(const std::size_t index, SimulationSettings& settings) {
        text = std::to_string(SettingFields()[index].read(settings));
        field = index;
        selected = true;
    }

    void SettingEditor::Type(const int digit) {
        if (!field || digit < 0 || digit > 9) return;
        if (selected) text.clear();
        selected = false;
        // Pas plus de chiffres que n'en a la limite haute.
        if (text.size() < std::to_string(SettingFields()[*field].maximum).size()) {
            text.push_back(static_cast<char>('0' + digit));
        }
    }

    void SettingEditor::Erase() {
        if (selected) text.clear();
        else if (!text.empty()) text.pop_back();
        selected = false;
    }

    void SettingEditor::Commit(SimulationSettings& settings) {
        if (field && !text.empty()) {
            const SettingField& target = SettingFields()[*field];
            const int value = std::clamp(std::stoi(text), target.minimum, target.maximum);
            target.write(settings, value);
        }
        Cancel();
    }

    void SettingEditor::Cancel() {
        field.reset();
        text.clear();
        selected = false;
    }

    std::optional<std::size_t> SettingEditor::Field() const noexcept { return field; }
    const std::string& SettingEditor::Text() const noexcept { return text; }
    bool SettingEditor::IsSelected() const noexcept { return selected; }
}
