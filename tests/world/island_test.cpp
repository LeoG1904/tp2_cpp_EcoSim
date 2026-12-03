#include <catch2/catch_all.hpp>

import std;
import ecosim.world;

using namespace ecosim;

namespace {
    World Island(const int width, const int height, const std::uint32_t seed, const int water = 10,
                 const int obstacle = 10, const int relief = 0) {
        std::mt19937 rng{seed};
        return GenerateRandomWorld(width, height, rng, water, obstacle, relief, false, true);
    }

    std::vector<Position> AllCells(const World& world) {
        std::vector<Position> cells;
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) cells.push_back({x, y});
        }
        return cells;
    }
}

TEST_CASE("La mer entoure l'ile et occupe sa part de la carte", "[island]") {
    for (const auto& [width, height] : {std::pair{10, 10}, std::pair{42, 26}, std::pair{80, 45}}) {
        for (std::uint32_t seed = 1; seed <= 20; ++seed) {
            const World world = Island(width, height, seed);
            CAPTURE(width, height, seed);
            REQUIRE(world.IsIsland());
            int sea = 0;
            for (const Position cell : AllCells(world)) {
                const Cell& here = world.At(cell);
                sea += here.IsSea();
                if (cell.x == 0 || cell.y == 0 || cell.x == width - 1 || cell.y == height - 1) REQUIRE(here.IsSea());
                if (here.IsSea()) REQUIRE(here.Ground() == Terrain::Eau);
                // Une eau qui touche la mer en fait partie.
                if (!here.IsSea()) continue;
                for (const Position next : world.Neighbors(cell)) {
                    REQUIRE((world.At(next).IsSea() || world.At(next).Ground() != Terrain::Eau));
                }
            }
            REQUIRE(sea >= (width * height * IslandSeaPercent + 50) / 100);
            REQUIRE(sea < width * height * 3 / 5);
        }
    }
}

TEST_CASE("La cote d'une ile est irreguliere et varie d'une graine a l'autre", "[island]") {
    std::set<std::vector<bool>> shapes;
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        const World world = Island(42, 26, seed, 0, 0);
        std::vector<bool> shape;
        for (const Position cell : AllCells(world)) shape.push_back(world.At(cell).IsSea());
        shapes.insert(shape);
        // La profondeur de la première terre, vue du nord puis du sud, change d'une colonne à l'autre.
        std::set<int> north;
        std::set<int> south;
        for (int x = 8; x < 34; ++x) {
            int top = 0;
            while (top < 26 && world.At({x, top}).IsSea()) ++top;
            north.insert(top);
            int bottom = 25;
            while (bottom >= 0 && world.At({x, bottom}).IsSea()) --bottom;
            south.insert(bottom);
        }
        CAPTURE(seed);
        REQUIRE(north.size() + south.size() >= 4);
    }
    REQUIRE(shapes.size() == 20);
}

TEST_CASE("L'ile garde ses prairies reliees et le meme hasard", "[island]") {
    for (std::uint32_t seed = 1; seed <= 40; ++seed) {
        const World world = Island(42, 26, seed, 25, 20);
        std::vector<Position> reached;
        int prairies = 0;
        for (const Position cell : AllCells(world)) {
            if (!world.At(cell).IsAccessible()) continue;
            if (++prairies == 1) reached.push_back(cell);
        }
        for (std::size_t next = 0; next < reached.size(); ++next) {
            for (const Position neighbor : world.Neighbors(reached[next])) {
                if (world.At(neighbor).IsAccessible() && std::ranges::find(reached, neighbor) == reached.end()) {
                    reached.push_back(neighbor);
                }
            }
        }
        CAPTURE(seed);
        REQUIRE(prairies > 0);
        REQUIRE(static_cast<int>(reached.size()) == prairies);
    }
    std::mt19937 first{7};
    std::mt19937 second{7};
    std::mt19937 third{7};
    const World a = GenerateRandomWorld(42, 26, first, 10, 10, 8, false, true);
    const World b = GenerateRandomWorld(42, 26, second, 10, 10, 8, false, true);
    static_cast<void>(GenerateRandomWorld(42, 26, third, 10, 10, 8));
    // Même graine, même île ; elle ne tire pas plus de hasard qu'une autre carte.
    REQUIRE(first == third);
    for (const Position cell : AllCells(a)) {
        REQUIRE(a.At(cell).Ground() == b.At(cell).Ground());
        REQUIRE(a.At(cell).Elevation() == b.At(cell).Elevation());
        REQUIRE(a.At(cell).IsSea() == b.At(cell).IsSea());
    }
}

TEST_CASE("Sur une ile, les parts d'eau et d'obstacles portent sur la terre", "[island]") {
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        const World bare = Island(42, 26, seed, 0, 0);
        const World world = Island(42, 26, seed, 0, 30);
        const auto land = std::ranges::count_if(AllCells(bare), [&](const Position cell) { return !bare.At(cell).IsSea(); });
        const auto rocks = std::ranges::count_if(AllCells(world), [&](const Position cell) {
            return world.At(cell).Ground() == Terrain::Obstacle;
        });
        CAPTURE(seed, land, rocks);
        // Sans eau demandée, il n'y a que la mer ; les obstacles prennent leur part de la terre, plus les prairies comblées.
        REQUIRE(std::ranges::none_of(AllCells(bare), [&](const Position cell) {
            return bare.At(cell).Ground() == Terrain::Eau && !bare.At(cell).IsSea();
        }));
        REQUIRE(rocks >= (land * 30 + 50) / 100);
        REQUIRE(rocks <= (land * 30 + 50) / 100 + land / 10);
    }
}

TEST_CASE("Les reliefs d'une ile montent vers son centre", "[island]") {
    double inland = 0.0;
    double shore = 0.0;
    int inlandCells = 0;
    int shoreCells = 0;
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        const World world = Island(42, 26, seed, 10, 10, Cell::MaxElevation);
        for (const Position cell : AllCells(world)) {
            const Cell& here = world.At(cell);
            if (here.Ground() == Terrain::Eau) continue;
            if (world.IsCoast(cell)) {
                shore += here.Elevation();
                ++shoreCells;
            } else if (std::abs(cell.x - 21) < 8 && std::abs(cell.y - 13) < 5) {
                inland += here.Elevation();
                ++inlandCells;
            }
        }
    }
    REQUIRE(inland / inlandCells > shore / shoreCells + 1.5);
}

TEST_CASE("Une cote est une terre qui touche l'eau ; sans ile, il n'y a pas de mer", "[island]") {
    const World island = Island(42, 26, 3);
    for (const Position cell : AllCells(island)) {
        const bool beside = std::ranges::any_of(island.Neighbors(cell), [&](const Position next) {
            return island.At(next).Ground() == Terrain::Eau;
        });
        REQUIRE(island.IsCoast(cell) == (island.At(cell).Ground() != Terrain::Eau && beside));
    }
    std::mt19937 rng{3};
    const World plain = GenerateRandomWorld(42, 26, rng, 10, 10);
    REQUIRE_FALSE(plain.IsIsland());
    for (const Position cell : AllCells(plain)) {
        REQUIRE_FALSE(plain.At(cell).IsSea());
    }
    Cell prairie;
    prairie.MarkSea();
    REQUIRE_FALSE(prairie.IsSea());
}
