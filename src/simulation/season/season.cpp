/**
 * @file
 * @brief Calcul de la saison d'une génération et de ses effets.
 */
module ecosim.season;

import std;

namespace ecosim {
    std::optional<Season> SeasonAt(const int generation, const int seasonLength) noexcept {
        if (seasonLength <= 0) return std::nullopt;
        if (generation <= 0) return Season::Spring;
        return Seasons[static_cast<std::size_t>((generation - 1) / seasonLength) % Seasons.size()];
    }

    int SeasonalGrowth(const int growth, const int generation, const int seasonLength,
                       const int sharePercent) noexcept {
        const std::optional<Season> season = SeasonAt(generation, seasonLength);
        // La repousse d'une génération, en dix-millièmes : saison et sol réunis.
        const long long rate = static_cast<long long>(growth) * sharePercent
                               * (season ? EffectsOf(*season).growthPercent : 100);
        // Le total depuis le début de la saison, moins celui d'avant cette génération : la répartition est exacte
        // sur la saison, sans nombre à virgule ni mémoire d'une génération à l'autre.
        const long long since = std::max(0, generation - 1);
        const long long before = season ? since % seasonLength : since;
        return static_cast<int>(rate * (before + 1) / 10000 - rate * before / 10000);
    }

    double SeasonalBirthChance(const int birthPercent, const std::optional<Season> season) noexcept {
        if (!season) return birthPercent / 100.0;
        return std::min(1.0, birthPercent * EffectsOf(*season).birthPercent / 10000.0);
    }
}
