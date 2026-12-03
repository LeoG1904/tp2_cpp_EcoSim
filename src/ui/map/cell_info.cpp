/**
 * @file
 * @brief Rédaction du panneau d'une case.
 */
module ecosim.cell_info;

import std;
import ecosim.species_style;

namespace {
    /// @brief Le nom français d'une case : son terrain, ou le biome d'une prairie et la marque du feu.
    std::string PlaceName(const ecosim::Cell& cell) {
        switch (cell.Ground()) {
            case ecosim::Terrain::Eau: return cell.IsSea() ? "Mer" : "Eau";
            case ecosim::Terrain::Obstacle: return "Obstacle";
            case ecosim::Terrain::Prairie: break;
        }
        std::string name = ecosim::BiomeName(cell.Zone());
        if (cell.IsBurning()) name += " (en feu)";
        if (cell.IsScorched()) name += " (brûlé)";
        return name;
    }

}

namespace ecosim {
    std::vector<std::string> DescribeCell(const SimulationSnapshot& simulation, const Position position) {
        const Cell& cell = simulation.world.At(position);
        // Seuls les animaux de la case sont copiés.
        std::vector<AnimalSnapshot> present;
        std::ranges::copy_if(simulation.animals, std::back_inserter(present),
                             [position](const AnimalSnapshot& animal) {
                                 return animal.position == position;
                             });
        std::string counts;
        for (const SpeciesInfo& species : SpeciesCatalog()) {
            const auto number = std::ranges::count(present, species.kind, &AnimalSnapshot::kind);
            if (!counts.empty()) counts += "    ";
            counts += std::format("{} : {}", species.pluralName, number);
        }

        std::vector<std::string> lines{
            // Colonnes et lignes numérotées à partir de 1 pour l'affichage.
            std::format("Case : colonne {}, ligne {}", position.x + 1, position.y + 1),
            // La hauteur n'est précisée qu'au-dessus du sol.
            cell.Elevation() == 0
                ? std::format("Terrain : {}", PlaceName(cell))
                : std::format("Terrain : {}, palier {}", PlaceName(cell), cell.Elevation()),
            cell.IsAccessible()
                ? std::format("Végétation : {} / {}", cell.Vegetation(), Cell::MaxVegetation)
                : std::string{"Inaccessible aux animaux"},
            counts,
        };
        // Avec la génétique, chaque animal prend deux lignes : on en liste moins.
        const bool genetics = !present.empty() && present.front().genes.has_value();
        const std::size_t listed = std::min(present.size(), genetics ? MaxListedWithGenes : MaxListedAnimals);
        for (std::size_t i = 0; i < listed; ++i) {
            const AnimalSnapshot& animal = present[i];
            lines.push_back(std::format("{} {}{} n°{} : âge {}, énergie {}", SpeciesOf(animal.kind).name,
                                        animal.age < Animal::AdultAge ? "jeune " : "",
                                        animal.sex == Sex::Female ? "femelle" : "mâle", animal.id,
                                        animal.age, animal.energy));
            if (animal.hydration) lines.back() += std::format(", eau {}", *animal.hydration);
            if (animal.sick) lines.back() += ", malade";
            if (animal.genes) {
                lines.push_back(std::format("      vitesse {} %, vue {} %, taille {} %", animal.genes->speed,
                                            animal.genes->vision, animal.genes->size));
            }
        }
        if (present.size() > listed) {
            lines.push_back(std::format("Autres animaux : {}", present.size() - listed));
        }
        return lines;
    }
}
