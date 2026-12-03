/**
 * @file
 * @brief Couleurs, silhouettes et limites de chaque espèce.
 */
module ecosim.species_style;

import std;

namespace ecosim {
    const SpeciesStyle& StyleOf(const AnimalKind kind) {
        // Une entrée par espèce, dans l'ordre du catalogue.
        static const std::vector<SpeciesStyle> styles{
            {{245, 210, 70},
             {{255, 234, 140}, {255, 234, 140}},
             {{218, 160, 40}, {245, 232, 200}},
             {{214, 166, 104}, {255, 250, 236}},
             "Chance de fuir (%)", 100,
             0.28, 0.17, 0.26},
            {{232, 232, 240},
             {{252, 228, 234}, {238, 120, 165}},
             {{178, 196, 228}, {78, 100, 158}},
             {{208, 205, 214}, {128, 122, 138}},
             "Chance de fuir (%)", 100,
             0.19, 0.12, 0.17},
            {{220, 85, 75},
             {{242, 140, 118}, {255, 232, 214}},
             {{182, 52, 48}, {88, 20, 24}},
             {{200, 128, 112}, {96, 40, 36}},
             "Esprit de meute (vue +)", 4,
             0.34, 0.20, 0.40},
            {{190, 110, 230},
             {{224, 170, 248}, {224, 170, 248}},
             {{150, 72, 204}, {255, 255, 255}},
             {{200, 160, 232}, {200, 160, 232}},
             "Flair (vue +)", 4, 0.25, 0.13, 0.25},
        };
        return styles.at(static_cast<std::size_t>(kind));
    }

    double SizeScale(const std::optional<Genes>& genes) {
        return genes ? static_cast<double>(genes->size) / Genes::Normal : 1.0;
    }

    int ShownVegetation(const int vegetation) {
        constexpr int step{Cell::MaxVegetation / GrassShades};
        return std::clamp((vegetation + step / 2) / step * step, 0, Cell::MaxVegetation);
    }

    Color LevelTint(const Color ground, const int elevation) {
        // Au-dessus du 4e palier, la case ne s'éclaircit plus : la roche et la neige prennent le relais.
        const int rise = std::min(elevation, 4) * 13;
        const auto lighter = [rise](const int channel) { return std::min(255, channel + rise); };
        return {lighter(ground.red), lighter(ground.green), lighter(ground.blue)};
    }

    Color SummitTint(const Color ground, const int elevation) {
        if (elevation < RockLevel) return ground;
        const auto mix = [](const Color from, const Color to, const int percent) {
            const auto channel = [percent](const int a, const int b) { return (a * (100 - percent) + b * percent) / 100; };
            return Color{channel(from.red, to.red), channel(from.green, to.green), channel(from.blue, to.blue)};
        };
        const Color rocky = mix(ground, {132, 116, 100}, elevation == RockLevel ? 40 : 65);
        if (elevation < SnowLevel) return rocky;
        // Pas de blanc pur : l'herbe doit se deviner sous la neige.
        return mix(rocky, {238, 244, 255}, elevation == SnowLevel ? 30 : 60);
    }

    std::string SeasonName(const Season season) {
        switch (season) {
            case Season::Spring: return "Printemps";
            case Season::Summer: return "Été";
            case Season::Autumn: return "Automne";
            case Season::Winter: return "Hiver";
        }
        return {};
    }

    Color SeasonTint(const Color ground, const std::optional<Season> season) {
        if (!season) return ground;
        // La couleur vers laquelle la prairie glisse, et la part de ce glissement en %.
        struct Blend {
            Color target;
            int percent;
        };
        const Blend blend = *season == Season::Spring ? Blend{{120, 215, 90}, 18}
                          : *season == Season::Summer ? Blend{{205, 185, 75}, 32}
                          : *season == Season::Autumn ? Blend{{185, 105, 40}, 45}
                                                      : Blend{{232, 238, 246}, 70};
        Color base = ground;
        if (*season == Season::Winter) {
            // La neige éteint d'abord les couleurs : sans cela, une herbe vive resterait vert menthe.
            const int gray = (30 * ground.red + 59 * ground.green + 11 * ground.blue) / 100;
            const auto fade = [gray](const int channel) { return (channel * 30 + gray * 70) / 100; };
            base = {fade(ground.red), fade(ground.green), fade(ground.blue)};
        }
        const auto mix = [&blend](const int from, const int to) {
            return (from * (100 - blend.percent) + to * blend.percent) / 100;
        };
        return {mix(base.red, blend.target.red), mix(base.green, blend.target.green),
                mix(base.blue, blend.target.blue)};
    }

    Color SeasonBandColor(const Season season) {
        switch (season) {
            case Season::Spring: return {36, 54, 44};
            case Season::Summer: return {56, 52, 36};
            case Season::Autumn: return {58, 43, 36};
            case Season::Winter: break;
        }
        return {45, 54, 72};
    }

    std::string BiomeName(const Biome biome) {
        switch (biome) {
            case Biome::Meadow: break;
            case Biome::Forest: return "Forêt";
            case Biome::Desert: return "Désert";
            case Biome::Marsh: return "Marais";
        }
        return "Prairie";
    }

    Color BiomeTint(const Color ground, const Biome biome) {
        if (biome == Biome::Meadow) return ground;
        const Color target = biome == Biome::Forest ? Color{22, 78, 40}
                           : biome == Biome::Desert ? Color{226, 196, 128}
                                                    : Color{52, 98, 118};
        const int percent = biome == Biome::Desert ? 72 : biome == Biome::Forest ? 58 : 70;
        const auto mix = [percent](const int from, const int to) {
            return (from * (100 - percent) + to * percent) / 100;
        };
        return {mix(ground.red, target.red), mix(ground.green, target.green), mix(ground.blue, target.blue)};
    }

    Color LeafColor(const std::optional<Season> season) {
        // Un sapin enneigé garde du vert : teinté comme le sol, il disparaîtrait.
        if (season == Season::Winter) return {88, 122, 114};
        return SeasonTint({30, 96, 50}, season);
    }

    Color FireTint(const Color ground, const bool burning, const bool scorched) {
        if (burning) return {196, 78, 30};
        if (!scorched) return ground;
        // Les cendres laissent deviner le sol : on voit où le feu est passé.
        constexpr int percent{70};
        const auto mix = [](const int from, const int to) { return (from * (100 - percent) + to * percent) / 100; };
        return {mix(ground.red, 52), mix(ground.green, 46), mix(ground.blue, 42)};
    }

    Color SickTint(const Color body) {
        // Assez de vert pour reconnaître les malades de loin, assez du pelage pour reconnaître l'espèce.
        constexpr int percent{60};
        const auto mix = [](const int from, const int to) { return (from * (100 - percent) + to * percent) / 100; };
        return {mix(body.red, 140), mix(body.green, 225), mix(body.blue, 40)};
    }

    std::string PowerName(const GodPower power) {
        switch (power) {
            case GodPower::Lightning: return "Foudre";
            case GodPower::Fire: return "Incendie";
            case GodPower::Rain: return "Pluie";
            case GodPower::Manna: return "Manne";
            case GodPower::Plague: return "Peste";
            case GodPower::Tornado: return "Tornade";
            case GodPower::Spring: break;
        }
        return "Source";
    }

    std::string PowerHelp(const GodPower power) {
        switch (power) {
            case GodPower::Lightning: return "tue autour et grille l'herbe";
            case GodPower::Fire: return "allume 9 cases, le feu s'étend ensuite";
            case GodPower::Rain: return "herbe et eau au maximum, feu éteint";
            case GodPower::Manna: return "rassasie et repose les animaux proches";
            case GodPower::Plague: return "infecte les animaux proches, qui en contaminent d'autres";
            case GodPower::Tornado: return "emporte les animaux au loin et arrache l'herbe";
            case GodPower::Spring: break;
        }
        return "fait jaillir un petit lac";
    }

    bool IsYoung(const int age) { return age < Animal::AdultAge; }

    const SexLook& LookOf(const AnimalKind kind, const Sex sex, const int age) {
        const SpeciesStyle& style = StyleOf(kind);
        if (IsYoung(age)) return style.young;
        return sex == Sex::Female ? style.female : style.male;
    }
}
