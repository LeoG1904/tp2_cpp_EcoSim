/**
 * @file
 * @brief Implémentation du monde et de la génération de carte par bruit.
 */
module ecosim.world;

import std;

namespace {
    /// @brief Écart, en cases, entre deux valeurs tirées au sort pour les grandes formes.
    constexpr int ReliefSpacing{8};
    /// @brief Écart, en cases, pour les détails qui rendent les contours irréguliers.
    constexpr int DetailSpacing{4};
    /// @brief Poids des détails par rapport aux grandes formes.
    constexpr double DetailWeight{0.5};
    /// @brief Part des prairies que la plus grande zone doit réunir pour que la carte soit acceptée.
    constexpr double ConnectedShare{0.95};
    /// @brief Nombre de reliefs essayés avant de garder le moins morcelé.
    constexpr int MaxAttempts{20};
    /// @brief Part des prairies les plus sèches qui devient désert, en %.
    constexpr std::size_t DesertShare{20};
    /// @brief Part des prairies les plus humides qui devient marais, en %.
    constexpr std::size_t MarshShare{10};
    /// @brief Part des prairies qui devient forêt, en %, juste sous les marais en humidité.
    constexpr std::size_t ForestShare{25};

    /// @brief Part de l'altitude qui déplace la côte d'une île : les hauteurs avancent en caps, les creux forment des baies.
    constexpr double CoastRoughness{0.7};
    /// @brief De combien l'altitude baisse du centre d'une île vers ses bords : les montagnes se trouvent au milieu.
    constexpr double CentralRise{0.55};

    /// @brief Courbe douce de 0 à 1, plate aux extrémités : elle évite les cassures entre deux valeurs.
    double Smooth(const double t) { return t * t * (3.0 - 2.0 * t); }

    /// @brief Bruit de valeur : des valeurs au sort sur une grille espacée, lissées entre elles.
    /// @return Une valeur par case, ligne par ligne.
    std::vector<double> ValueNoise(const int width, const int height, const int spacing,
                                   std::mt19937& rng) {
        const int columns = width / spacing + 2;
        const int rows = height / spacing + 2;
        std::uniform_real_distribution<double> draw{0.0, 1.0};
        std::vector<double> corners(static_cast<std::size_t>(columns) * rows);
        for (double& corner : corners) corner = draw(rng);
        const auto corner = [&](const int x, const int y) {
            return corners[static_cast<std::size_t>(y) * columns + x];
        };

        std::vector<double> noise;
        noise.reserve(static_cast<std::size_t>(width) * height);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const int left = x / spacing;
                const int top = y / spacing;
                const double across = Smooth(static_cast<double>(x % spacing) / spacing);
                const double down = Smooth(static_cast<double>(y % spacing) / spacing);
                const double above = std::lerp(corner(left, top), corner(left + 1, top), across);
                const double below = std::lerp(corner(left, top + 1), corner(left + 1, top + 1), across);
                noise.push_back(std::lerp(above, below, down));
            }
        }
        return noise;
    }

    /// @brief Un relief : de grandes formes, plus des détails.
    std::vector<double> Landscape(const int width, const int height, std::mt19937& rng) {
        std::vector<double> result = ValueNoise(width, height, ReliefSpacing, rng);
        const std::vector<double> details = ValueNoise(width, height, DetailSpacing, rng);
        for (std::size_t i = 0; i < result.size(); ++i) result[i] += DetailWeight * details[i];
        return result;
    }

    /// @brief Les rangs des cases, de la valeur la plus basse à la plus haute.
    std::vector<std::size_t> Ascending(const std::span<const double> values) {
        std::vector<std::size_t> order(values.size());
        std::iota(order.begin(), order.end(), std::size_t{0});
        std::ranges::stable_sort(order, {}, [&values](const std::size_t i) { return values[i]; });
        return order;
    }

    /// @brief Les groupes de prairies reliées par un côté, chacun sous forme de liste de cases.
    std::vector<std::vector<ecosim::Position>> PrairieRegions(const ecosim::World& world) {
        const int width = world.Width();
        std::vector<bool> seen(static_cast<std::size_t>(width) * world.Height(), false);
        const auto visit = [&](const ecosim::Position cell, std::vector<ecosim::Position>& region) {
            const auto index = static_cast<std::size_t>(cell.y) * width + cell.x;
            if (seen[index] || !world.At(cell).IsAccessible()) return;
            seen[index] = true;
            region.push_back(cell);
        };

        std::vector<std::vector<ecosim::Position>> regions;
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < width; ++x) {
                std::vector<ecosim::Position> region;
                visit({x, y}, region);
                // La liste s'allonge pendant son parcours : elle sert aussi de file d'attente.
                for (std::size_t next = 0; next < region.size(); ++next) {
                    for (const ecosim::Position neighbor : world.Neighbors(region[next])) {
                        visit(neighbor, region);
                    }
                }
                if (!region.empty()) regions.push_back(std::move(region));
            }
        }
        return regions;
    }

    /// @brief La part des prairies réunie dans la plus grande zone ; 1 sans prairie.
    double LargestShare(const ecosim::World& world) {
        std::size_t largest = 0;
        std::size_t total = 0;
        for (const auto& region : PrairieRegions(world)) {
            largest = std::max(largest, region.size());
            total += region.size();
        }
        return total == 0 ? 1.0 : static_cast<double>(largest) / static_cast<double>(total);
    }

    /// @brief Ne garde que la plus grande zone de prairies : aucun animal ne peut naître enfermé.
    /// @param world Carte à corriger.
    /// @param altitude Altitude de chaque case : une poche basse devient de l'eau, une poche haute un obstacle.
    /// @param waterPercent Part d'eau demandée.
    /// @param obstaclePercent Part d'obstacles demandée.
    void FillIsolatedPrairies(ecosim::World& world, const std::span<const double> altitude,
                              const int waterPercent, const int obstaclePercent) {
        std::vector<std::vector<ecosim::Position>> regions = PrairieRegions(world);
        if (regions.size() < 2) return;
        const auto largest = std::ranges::max_element(regions, {}, [](const auto& region) {
            return region.size();
        });
        std::vector<double> sorted{altitude.begin(), altitude.end()};
        std::ranges::sort(sorted);
        const double median = sorted[sorted.size() / 2];
        for (auto region = regions.begin(); region != regions.end(); ++region) {
            if (region == largest) continue;
            for (const ecosim::Position cell : *region) {
                bool low = altitude[static_cast<std::size_t>(cell.y) * world.Width() + cell.x] < median;
                // Un terrain que l'utilisateur a mis à 0 % n'est jamais ajouté.
                if (waterPercent == 0) low = false;
                if (obstaclePercent == 0) low = true;
                world.At(cell) = ecosim::Cell{low ? ecosim::Terrain::Eau : ecosim::Terrain::Obstacle};
            }
        }
    }

    /// @brief Dernier réglage de relief dont les paliers ont des surfaces égales ; au-delà, les sommets sont plus rares.
    constexpr int EvenLevels{4};

    /// @brief Découpe la terre en paliers, du plus bas au plus haut ; l'eau reste au palier 0.
    ///
    /// Jusqu'à EvenLevels, les paliers ont des surfaces égales. Au-delà, la part de la terre située sous une case est élevée à la puissance reliefLevels / EvenLevels : les plaines s'élargissent et les sommets se resserrent.
    /// @param world Carte dont le terrain est définitif.
    /// @param altitude Altitude de chaque case, ligne par ligne.
    /// @param reliefLevels Palier le plus haut.
    void RaiseLand(ecosim::World& world, const std::span<const double> altitude, const int reliefLevels) {
        if (reliefLevels == 0) return;
        const auto cellAt = [&world](const std::size_t index) {
            return ecosim::Position{static_cast<int>(index % world.Width()),
                                    static_cast<int>(index / world.Width())};
        };
        std::vector<std::size_t> land = Ascending(altitude);
        std::erase_if(land, [&](const std::size_t index) {
            return world.At(cellAt(index)).Ground() == ecosim::Terrain::Eau;
        });
        const double steepness = static_cast<double>(reliefLevels) / EvenLevels;
        for (std::size_t rank = 0; rank < land.size(); ++rank) {
            // Le calcul en entiers garde les cartes à surfaces égales exactement identiques.
            const int level = reliefLevels <= EvenLevels
                ? static_cast<int>(rank * (reliefLevels + 1) / land.size())
                : static_cast<int>(std::pow(static_cast<double>(rank) / static_cast<double>(land.size()), steepness)
                                   * (reliefLevels + 1));
            world.At(cellAt(land[rank])).SetElevation(level);
        }
    }

    /// @brief Répartit les biomes sur les prairies selon leur humidité, sans tirage au sort : les zones suivent le relief d'humidité.
    /// @param world Carte dont le terrain est définitif.
    /// @param humidity Humidité de chaque case, ligne par ligne.
    void PlaceBiomes(ecosim::World& world, const std::span<const double> humidity) {
        const auto cellAt = [&world](const std::size_t index) {
            return ecosim::Position{static_cast<int>(index % world.Width()),
                                    static_cast<int>(index / world.Width())};
        };
        std::vector<std::size_t> land = Ascending(humidity);
        std::erase_if(land, [&](const std::size_t index) { return !world.At(cellAt(index)).IsAccessible(); });
        for (std::size_t rank = 0; rank < land.size(); ++rank) {
            const std::size_t place = rank * 100;
            ecosim::Biome zone = ecosim::Biome::Meadow;
            if (place < DesertShare * land.size()) zone = ecosim::Biome::Desert;
            else if (place >= (100 - MarshShare) * land.size()) zone = ecosim::Biome::Marsh;
            else if (place >= (100 - MarshShare - ForestShare) * land.size()) zone = ecosim::Biome::Forest;
            world.At(cellAt(land[rank])).SetZone(zone);
        }
    }

    /// @brief Une carte proposée, avant de combler ses prairies isolées.
    struct Draft {
        /// @brief La carte.
        ecosim::World world;
        /// @brief Altitude de chaque case, ligne par ligne.
        std::vector<double> altitude;
        /// @brief Humidité de chaque case, ligne par ligne.
        std::vector<double> humidity;
        /// @brief Part des prairies réunie dans la plus grande zone.
        double connectedShare;
    };

    /// @brief Choisit les cases de la mer autour d'une île et abaisse l'altitude vers les bords.
    ///
    /// L'éloignement du centre suit une forme entre l'ellipse et le rectangle, pour que l'île remplisse la carte ; l'altitude le déplace, ce qui découpe la côte. Rien n'est tiré au sort de plus.
    /// @param width Nombre de colonnes.
    /// @param height Nombre de lignes.
    /// @param altitude Altitude de chaque case, ligne par ligne ; abaissée vers les bords.
    /// @return Vrai pour chaque case de la mer : tout le bord, puis les cases les plus au large jusqu'à ecosim::IslandSeaPercent.
    std::vector<bool> ShapeIsland(const int width, const int height, std::vector<double>& altitude) {
        const std::size_t count = altitude.size();
        std::vector<double> offshore(count);
        std::size_t border = 0;
        const double mean = std::accumulate(altitude.begin(), altitude.end(), 0.0) / static_cast<double>(count);
        for (std::size_t i = 0; i < count; ++i) {
            const int x = static_cast<int>(i % width);
            const int y = static_cast<int>(i / width);
            // De 0 au centre à 1 au milieu d'un bord.
            const double across = std::abs((x + 0.5) / width * 2.0 - 1.0);
            const double down = std::abs((y + 0.5) / height * 2.0 - 1.0);
            const double distance = std::pow(std::pow(across, 2.5) + std::pow(down, 2.5), 1.0 / 2.5);
            const bool edge = x == 0 || y == 0 || x == width - 1 || y == height - 1;
            border += edge;
            offshore[i] = edge ? 10.0 : distance - CoastRoughness * (altitude[i] - mean);
            altitude[i] -= CentralRise * distance * distance;
        }
        const std::size_t water = std::max(border, (count * ecosim::IslandSeaPercent + 50) / 100);
        const std::vector<std::size_t> inlandFirst = Ascending(offshore);
        std::vector<bool> sea(count, false);
        for (std::size_t rank = count - std::min(count, water); rank < count; ++rank) sea[inlandFirst[rank]] = true;
        return sea;
    }

    /// @brief L'eau qui touche la mer en fait partie : un lac ouvert sur le large est une baie.
    void SpreadSea(ecosim::World& world) {
        std::vector<ecosim::Position> queue;
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) {
                if (world.At({x, y}).IsSea()) queue.push_back({x, y});
            }
        }
        // La liste s'allonge pendant son parcours : elle sert de file d'attente.
        for (std::size_t next = 0; next < queue.size(); ++next) {
            for (const ecosim::Position neighbor : world.Neighbors(queue[next])) {
                ecosim::Cell& cell = world.At(neighbor);
                if (cell.IsSea() || cell.Ground() != ecosim::Terrain::Eau) continue;
                cell.MarkSea();
                queue.push_back(neighbor);
            }
        }
    }

    /// @brief Tire deux reliefs et en déduit le terrain et l'herbe de chaque case.
    Draft Sculpt(const int width, const int height, std::mt19937& rng, const int waterPercent,
                 const int obstaclePercent, const bool island) {
        using ecosim::Cell;
        using ecosim::Position;
        using ecosim::Terrain;
        ecosim::World world{width, height};
        std::vector<double> altitude = Landscape(width, height, rng);
        std::vector<double> humidity = Landscape(width, height, rng);
        const std::size_t count = altitude.size();
        const auto cellAt = [width](const std::size_t index) {
            return Position{static_cast<int>(index % width), static_cast<int>(index / width)};
        };

        // L'herbe de départ suit l'humidité. Le classement répartit toutes les quantités à parts égales.
        const std::vector<std::size_t> dryToWet = Ascending(humidity);
        for (std::size_t rank = 0; rank < count; ++rank) {
            const int vegetation = count < 2 ? Cell::MaxVegetation / 2
                : static_cast<int>(rank * Cell::MaxVegetation / (count - 1));
            world.At(cellAt(dryToWet[rank])) = Cell{Terrain::Prairie, vegetation};
        }
        const std::vector<bool> sea = island ? ShapeIsland(width, height, altitude) : std::vector<bool>(count, false);
        // Les cases de terre les plus basses sont noyées, les plus hautes sont des obstacles.
        std::vector<std::size_t> lowToHigh = Ascending(altitude);
        std::erase_if(lowToHigh, [&sea](const std::size_t index) { return sea[index]; });
        const std::size_t land = lowToHigh.size();
        const std::size_t water = (land * waterPercent + 50) / 100;
        const std::size_t obstacles = std::min(land - water, (land * obstaclePercent + 50) / 100);
        for (std::size_t i = 0; i < water; ++i) {
            world.At(cellAt(lowToHigh[i])) = Cell{Terrain::Eau};
        }
        for (std::size_t i = land - obstacles; i < land; ++i) {
            world.At(cellAt(lowToHigh[i])) = Cell{Terrain::Obstacle};
        }
        for (std::size_t i = 0; i < count; ++i) {
            if (!sea[i]) continue;
            world.At(cellAt(i)) = Cell{Terrain::Eau};
            world.At(cellAt(i)).MarkSea();
        }
        const double share = LargestShare(world);
        return {std::move(world), std::move(altitude), std::move(humidity), share};
    }
}

namespace ecosim {
    Cell::Cell(const Terrain terrain, const int vegetation)
        : terrain{terrain}, vegetation{std::clamp(vegetation, 0, MaxVegetation)} {}

    Terrain Cell::Ground() const noexcept { return terrain; }
    int Cell::Vegetation() const noexcept { return vegetation; }
    void Cell::SetVegetation(const int value) { vegetation = std::clamp(value, 0, MaxVegetation); }
    bool Cell::IsAccessible() const noexcept { return terrain == Terrain::Prairie; }
    int Cell::Elevation() const noexcept { return elevation; }
    void Cell::SetElevation(const int value) { elevation = std::clamp(value, 0, MaxElevation); }
    Biome Cell::Zone() const noexcept { return zone; }
    void Cell::SetZone(const Biome value) noexcept { zone = value; }
    bool Cell::IsBurning() const noexcept { return burning > 0; }
    bool Cell::IsScorched() const noexcept { return ash > 0; }
    bool Cell::IsSea() const noexcept { return sea; }
    void Cell::MarkSea() noexcept {
        if (terrain == Terrain::Eau) sea = true;
    }

    void Cell::Ignite() noexcept {
        if (!IsAccessible()) return;
        vegetation = 0;
        burning = BurnDuration;
        ash = 0;
    }

    void Cell::Scorch() noexcept {
        if (!IsAccessible()) return;
        vegetation = 0;
        burning = 0;
        ash = AshDuration;
    }

    void Cell::Extinguish() noexcept {
        burning = 0;
        ash = 0;
    }

    void Cell::Cool() noexcept {
        if (burning > 0) {
            if (--burning == 0) ash = AshDuration;
        } else if (ash > 0) {
            --ash;
        }
    }

    World::World(const int width, const int height)
        : width{ValidDimension(width)},
          height{ValidDimension(height)},
          cells(static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {}

    int World::Width() const noexcept { return width; }
    int World::Height() const noexcept { return height; }

    bool World::IsInside(const Position position) const {
        return position.x >= 0 && position.x < width && position.y >= 0 && position.y < height;
    }

    bool World::IsWalkable(const Point point) const {
        const Position cell = CellAt(point);
        return IsInside(cell) && At(cell).IsAccessible();
    }

    Cell& World::At(const Position position) { return cells[Index(position)]; }
    const Cell& World::At(const Position position) const { return cells[Index(position)]; }

    std::vector<Position> World::Neighbors(const Position position) const {
        constexpr std::array<Position, 4> offsets{{{0, -1}, {0, 1}, {-1, 0}, {1, 0}}};
        std::vector<Position> result;
        for (const auto offset : offsets) {
            const Position neighbor{position.x + offset.x, position.y + offset.y};
            if (IsInside(neighbor)) result.push_back(neighbor);
        }
        return result;
    }

    bool World::IsIsland() const noexcept { return cells.front().IsSea(); }

    bool World::IsCoast(const Position position) const {
        if (At(position).Ground() == Terrain::Eau) return false;
        constexpr std::array<Position, 4> offsets{{{0, -1}, {0, 1}, {-1, 0}, {1, 0}}};
        return std::ranges::any_of(offsets, [this, position](const Position offset) {
            const Position next{position.x + offset.x, position.y + offset.y};
            return IsInside(next) && At(next).Ground() == Terrain::Eau;
        });
    }

    int World::ValidDimension(const int value) {
        if (value <= 0) throw std::invalid_argument{"Les dimensions du monde doivent être strictement positives"};
        return value;
    }

    std::size_t World::Index(const Position position) const {
        if (!IsInside(position)) throw std::out_of_range{"Position hors de la grille"};
        return static_cast<std::size_t>(position.y) * static_cast<std::size_t>(width)
             + static_cast<std::size_t>(position.x);
    }

    WaterRoutes::WaterRoutes(const World& world)
        : width{world.Width()}, height{world.Height()},
          steps(static_cast<std::size_t>(width) * height, Unreachable) {
        const auto index = [this](const Position cell) {
            return static_cast<std::size_t>(cell.y) * width + cell.x;
        };
        // Parcours en largeur parti de toutes les berges à la fois ; la liste sert de file d'attente.
        std::vector<Position> queue;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                if (!world.At({x, y}).IsAccessible()) continue;
                const bool bank = std::ranges::any_of(world.Neighbors({x, y}), [&world](const Position next) {
                    return world.At(next).Ground() == Terrain::Eau;
                });
                if (!bank) continue;
                steps[index({x, y})] = 0;
                queue.push_back({x, y});
            }
        }
        for (std::size_t head = 0; head < queue.size(); ++head) {
            const Position cell = queue[head];
            for (const Position next : world.Neighbors(cell)) {
                if (!world.At(next).IsAccessible() || steps[index(next)] != Unreachable) continue;
                steps[index(next)] = steps[index(cell)] + 1;
                queue.push_back(next);
            }
        }
    }

    bool WaterRoutes::CanDrink(const Position position) const { return At(position) == 0; }

    std::optional<int> WaterRoutes::StepsToDrink(const Position position) const {
        const int distance = At(position);
        if (distance == Unreachable) return std::nullopt;
        return distance;
    }

    std::optional<Point> WaterRoutes::NextStep(const Position position) const {
        const int distance = At(position);
        if (distance <= 0) return std::nullopt;
        for (const Position offset : {Position{0, -1}, Position{0, 1}, Position{-1, 0}, Position{1, 0}}) {
            const Position next{position.x + offset.x, position.y + offset.y};
            if (At(next) == distance - 1) return CenterOf(next);
        }
        return std::nullopt;
    }

    int WaterRoutes::At(const Position position) const {
        if (position.x < 0 || position.x >= width || position.y < 0 || position.y >= height) return Unreachable;
        return steps[static_cast<std::size_t>(position.y) * width + position.x];
    }

    World GenerateRandomWorld(const int width, const int height, std::mt19937& rng,
                              const int waterPercent, const int obstaclePercent,
                              const int reliefLevels, const bool biomes, const bool island) {
        if (waterPercent < 0 || obstaclePercent < 0 || waterPercent + obstaclePercent > 100) {
            throw std::invalid_argument{"Proportions de terrain invalides"};
        }
        if (reliefLevels < 0 || reliefLevels > Cell::MaxElevation) {
            throw std::invalid_argument{"Relief invalide"};
        }
        std::optional<Draft> best;
        for (int attempt = 0; attempt < MaxAttempts; ++attempt) {
            Draft draft = Sculpt(width, height, rng, waterPercent, obstaclePercent, island);
            if (!best || draft.connectedShare > best->connectedShare) best = std::move(draft);
            if (best->connectedShare >= ConnectedShare) break;
        }
        FillIsolatedPrairies(best->world, best->altitude, waterPercent, obstaclePercent);
        if (island) SpreadSea(best->world);
        // En dernier : le terrain ne changera plus.
        RaiseLand(best->world, best->altitude, reliefLevels);
        if (biomes) PlaceBiomes(best->world, best->humidity);
        return std::move(best->world);
    }
}
