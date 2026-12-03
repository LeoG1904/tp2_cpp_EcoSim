/**
 * @file
 * @brief Effets des pouvoirs divins sur la carte et propagation du feu.
 */
module ecosim.powers;

import std;
import ecosim.animal;

namespace {
    /// @brief Le côté d'une case où se trouve sa voisine : 0 en haut, 1 en bas, 2 à gauche, 3 à droite.
    int SideOf(const ecosim::Position from, const ecosim::Position next) {
        if (next.y != from.y) return next.y < from.y ? 0 : 1;
        return next.x < from.x ? 2 : 3;
    }
}

namespace ecosim {
    bool Reaches(const GodPower power, const Position target, const Point point) {
        return Distance(CenterOf(target), point) <= RadiusOf(power);
    }

    void StrikeCells(World& world, const GodPower power, const Position target) {
        if (power == GodPower::Manna) return;
        const int reach = static_cast<int>(std::ceil(RadiusOf(power)));
        for (int y = target.y - reach; y <= target.y + reach; ++y) {
            for (int x = target.x - reach; x <= target.x + reach; ++x) {
                const Position position{x, y};
                if (!world.IsInside(position) || !Reaches(power, target, CenterOf(position))) continue;
                Cell& cell = world.At(position);
                if (!cell.IsAccessible()) continue;
                if (power == GodPower::Lightning) cell.Scorch();
                if (power == GodPower::Fire) cell.Ignite();
                if (power == GodPower::Rain) {
                    cell.Extinguish();
                    cell.SetVegetation(Cell::MaxVegetation);
                }
            }
        }
    }

    bool SpreadFire(World& world, const std::uint32_t seed, const int generation) {
        // Les cases qui s'allument sont notées à part : elles ne propagent le feu qu'à la génération suivante.
        std::vector<Position> catching;
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) {
                if (!world.At(Position{x, y}).IsBurning()) continue;
                for (const Position next : world.Neighbors({x, y})) {
                    const Cell& cell = world.At(next);
                    const auto index = static_cast<std::uint64_t>(next.y) * world.Width() + next.x;
                    // Un tirage par couple de cases voisines : deux foyers ont chacun leur chance.
                    // Le côté, et non le rang dans la liste des voisines, qui se décale au bord de la carte.
                    DecisionRng rng{DecisionSeed(seed ^ 0xF12EF12Eu, index, generation, SideOf({x, y}, next))};
                    if (!cell.IsAccessible() || cell.IsBurning() || cell.IsScorched()) continue;
                    if (cell.Vegetation() < FireFuel) continue;
                    std::uniform_int_distribution<int> draw{0, 99};
                    if (draw(rng) < EffectsOf(cell.Zone()).ignitionPercent) catching.push_back(next);
                }
            }
        }
        bool remaining = !catching.empty();
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) {
                Cell& cell = world.At(Position{x, y});
                cell.Cool();
                remaining = remaining || cell.IsBurning() || cell.IsScorched();
            }
        }
        for (const Position position : catching) world.At(position).Ignite();
        return remaining;
    }
}
