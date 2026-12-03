/**
 * @file
 * @brief Dessin de la carte 2D.
 */
module;

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

module ecosim.render;

import std;
import ecosim.animation;
import ecosim.layout;
import ecosim.flat_view;
import ecosim.flat_scene;

namespace {
    /// @brief Couleur d'une case sans tenir compte de sa hauteur, selon le terrain, l'herbe, le biome et la saison.
    ecosim::Color TerrainColor(const ecosim::Cell& cell, const std::optional<ecosim::Season> season) {
        switch (cell.Ground()) {
            case ecosim::Terrain::Eau: return ecosim::DeepWater;
            // Un rocher reste de la roche, même au sommet : sa neige est un signe posé dessus (DrawZoneMark).
            case ecosim::Terrain::Obstacle:
                return ecosim::SummitTint({90, 90, 90}, std::min(cell.Elevation(), ecosim::SnowLevel - 1));
            case ecosim::Terrain::Prairie: break;
        }
        const double ratio = static_cast<double>(ecosim::ShownVegetation(cell.Vegetation()))
                             / ecosim::Cell::MaxVegetation;
        const ecosim::Color grass{static_cast<int>(150 - ratio * 90), static_cast<int>(110 + ratio * 90), 70};
        const ecosim::Color ground = ecosim::SeasonTint(ecosim::BiomeTint(grass, cell.Zone()), season);
        return ecosim::FireTint(ecosim::SummitTint(ground, cell.Elevation()), cell.IsBurning(), cell.IsScorched());
    }

    /// @brief Les quatre côtés d'une case.
    constexpr std::array<ecosim::Position, 4> Sides{{{0, -1}, {0, 1}, {-1, 0}, {1, 0}}};

    /// @brief Vrai si la case voisine de ce côté existe et est de l'eau, ou n'en est pas, selon ce qui est demandé.
    bool Neighbor(const ecosim::World& world, const ecosim::Position cell, const ecosim::Position side, const bool water) {
        const ecosim::Position next{cell.x + side.x, cell.y + side.y};
        return world.IsInside(next) && (world.At(next).Ground() == ecosim::Terrain::Eau) == water;
    }

    /// @brief Couleur d'une case en 2D : son terrain et sa saison, éclaircis selon son palier. Toute l'eau (mer, lac ou source) a les mêmes teintes, quel que soit son palier : plus claire le long de la terre.
    ecosim::Color ColorOf(const ecosim::World& world, const ecosim::Position position,
                          const std::optional<ecosim::Season> season) {
        const ecosim::Cell& cell = world.At(position);
        if (cell.Ground() == ecosim::Terrain::Eau) {
            const bool shallow = std::ranges::any_of(Sides, [&](const ecosim::Position side) {
                return Neighbor(world, position, side, false);
            });
            return shallow ? ecosim::ShallowWater : ecosim::DeepWater;
        }
        return ecosim::LevelTint(TerrainColor(cell, season), cell.Elevation());
    }

    /// @brief Dessine le sable d'une case basse au bord de l'eau, le long de chaque côté qui la touche.
    void DrawBeach(ecosim::Canvas& canvas, const ecosim::World& world, const ecosim::Position cell,
                   const ecosim::UiRect area, const std::optional<ecosim::Season> season) {
        const ecosim::Cell& here = world.At(cell);
        if (!here.IsAccessible() || here.Elevation() > ecosim::BeachLevel || area.width < 3) return;
        const ecosim::Color sand = ecosim::LevelTint(ecosim::SeasonTint(ecosim::BeachSand, season), here.Elevation());
        const int thickness = std::max(1, area.width / 4);
        for (const ecosim::Position side : Sides) {
            if (!Neighbor(world, cell, side, true)) continue;
            ecosim::UiRect strip = area;
            if (side.x != 0) {
                strip.width = thickness;
                if (side.x > 0) strip.x = area.x + area.width - thickness;
            } else {
                strip.height = thickness;
                if (side.y > 0) strip.y = area.y + area.height - thickness;
            }
            canvas.Fill(strip, sand);
        }
    }

    /// @brief Dessine l'ombre au pied d'une case plus haute, à l'intérieur de la case basse.
    /// @param canvas Image à compléter.
    /// @param world Carte.
    /// @param cell La case basse.
    /// @param area Rectangle de la case basse, en pixels.
    /// @param season Saison, qui colore la case.
    void DrawSlopeShadows(ecosim::Canvas& canvas, const ecosim::World& world, const ecosim::Position cell,
                          const ecosim::UiRect area, const std::optional<ecosim::Season> season) {
        const int elevation = world.At(cell).Elevation();
        const int thickness = std::max(1, area.width / 9);
        // La couleur de la case assombrie : une ombre, et non un mur.
        const ecosim::Color base = ColorOf(world, cell, season);
        const ecosim::Color shade{base.red * 3 / 5, base.green * 3 / 5, base.blue * 3 / 5};
        for (const ecosim::Position neighbor : world.Neighbors(cell)) {
            if (world.At(neighbor).Elevation() <= elevation) continue;
            ecosim::UiRect shadow = area;
            if (neighbor.x != cell.x) {
                shadow.width = thickness;
                if (neighbor.x > cell.x) shadow.x = area.x + area.width - thickness;
            } else {
                shadow.height = thickness;
                if (neighbor.y > cell.y) shadow.y = area.y + area.height - thickness;
            }
            canvas.Fill(shadow, shade);
        }
    }

    /// @brief En dessous de cette taille de case, en pixels, le sol est dessiné pixel par pixel.
    constexpr double SmallestDrawnCell{4.0};

    /// @brief Le rectangle d'une case à l'écran, avec un pixel de retrait qui dessine le quadrillage.
    ecosim::UiRect CellArea(const ecosim::FlatView& view, const ecosim::Position cell) {
        const auto edge = [](const double value) { return static_cast<int>(std::floor(value)); };
        const int left = edge(view.ScreenX(cell.x));
        const int top = edge(view.ScreenY(cell.y));
        return {left, top, edge(view.ScreenX(cell.x + 1)) - left - 1, edge(view.ScreenY(cell.y + 1)) - top - 1};
    }

    /// @brief Le signe posé sur une case : un sapin en forêt (noirci par le feu et les cendres), deux flaques au marais ou la neige d'un rocher au sommet. Trop petite, la case n'a que sa couleur.
    /// @param canvas Image à compléter.
    /// @param cell Case à marquer.
    /// @param area Rectangle de la case, en pixels.
    /// @param season Saison, qui colore le sapin.
    void DrawZoneMark(ecosim::Canvas& canvas, const ecosim::Cell& cell, const ecosim::UiRect area,
                      const std::optional<ecosim::Season> season) {
        constexpr int smallest{8};
        if (area.width < smallest) return;
        const int unit = std::max(1, area.width / 8);
        const int centerX = area.x + area.width / 2;
        if (cell.Ground() == ecosim::Terrain::Obstacle && cell.Elevation() >= ecosim::SnowLevel) {
            // Une pointe enneigée.
            constexpr ecosim::Color snow{238, 242, 250};
            canvas.Fill({centerX - unit, area.y + 2 * unit, 2 * unit, unit}, snow);
            canvas.Fill({centerX - 2 * unit, area.y + 3 * unit, 4 * unit, unit}, snow);
            canvas.Fill({centerX - 3 * unit, area.y + 4 * unit, 6 * unit, unit}, snow);
            return;
        }
        if (!cell.IsAccessible()) return;
        if (cell.Zone() == ecosim::Biome::Forest) {
            const bool charred = cell.IsBurning() || cell.IsScorched();
            const ecosim::Color leaves = charred ? ecosim::Color{40, 34, 30} : ecosim::LeafColor(season);
            canvas.Fill({centerX - unit, area.y + unit, 2 * unit, 2 * unit}, leaves);
            canvas.Fill({centerX - 2 * unit, area.y + 3 * unit, 4 * unit, 2 * unit}, leaves);
            canvas.Fill({centerX - unit / 2, area.y + 5 * unit, std::max(1, unit), 2 * unit}, {96, 68, 44});
        } else if (cell.Zone() == ecosim::Biome::Marsh) {
            const ecosim::Color water = ecosim::SeasonTint({70, 122, 150}, season);
            canvas.Fill({area.x + unit, area.y + 2 * unit, 3 * unit, unit}, water);
            canvas.Fill({centerX, area.y + 5 * unit, 3 * unit, unit}, water);
        }
    }

    /// @brief Dessine une case : sa couleur, sa plage, puis les ombres de ses voisines plus hautes. Rien ne dépasse de sa place sur la grille.
    void DrawCell(ecosim::Canvas& canvas, const ecosim::World& world, const ecosim::FlatView& view,
                  const ecosim::Position cell, const std::optional<ecosim::Season> season) {
        ecosim::UiRect area = CellArea(view, cell);
        // L'eau n'a pas de quadrillage : elle remplit aussi le pixel qui sépare les cases.
        if (world.At(cell).Ground() == ecosim::Terrain::Eau) {
            ++area.width;
            ++area.height;
        }
        canvas.Fill(area, ColorOf(world, cell, season));
        DrawZoneMark(canvas, world.At(cell), area, season);
        DrawBeach(canvas, world, cell, area, season);
        DrawSlopeShadows(canvas, world, cell, area, season);
    }

    /// @brief Dessine les cases visibles.
    void DrawGround(ecosim::Canvas& canvas, const ecosim::World& world, const ecosim::FlatView& view,
                    const std::optional<ecosim::Season> season) {
        const ecosim::CellRange visible = view.VisibleCells();
        const auto edge = [](const double value) { return static_cast<int>(std::floor(value)); };
        if (view.CellSize() >= SmallestDrawnCell) {
            for (int y = visible.top; y < visible.bottom; ++y) {
                for (int x = visible.left; x < visible.right; ++x) DrawCell(canvas, world, view, {x, y}, season);
            }
            return;
        }
        // De loin, il y a plus de cases que de pixels utiles : chaque pixel montre la case située dessous.
        const int left = std::max(0, edge(view.ScreenX(visible.left)));
        const int top = std::max(0, edge(view.ScreenY(visible.top)));
        const int right = std::min(canvas.Width(), edge(view.ScreenX(visible.right)));
        const int bottom = std::min(canvas.Height(), edge(view.ScreenY(visible.bottom)));
        const int wide = right - left;
        const int tall = bottom - top;
        if (wide <= 0 || tall <= 0) return;
        std::vector<std::uint32_t> pixels(static_cast<std::size_t>(wide) * tall, 0x1E1E1E);
        for (int y = 0; y < tall; ++y) {
            for (int x = 0; x < wide; ++x) {
                const auto cell = view.PickCell({left + x, top + y});
                if (!cell) continue;
                const ecosim::Color color = ColorOf(world, *cell, season);
                pixels[static_cast<std::size_t>(y) * wide + x] =
                    static_cast<std::uint32_t>(color.red << 16 | color.green << 8 | color.blue);
            }
        }
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = wide;
        // Une hauteur négative range les lignes de haut en bas.
        info.bmiHeader.biHeight = -tall;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        SetDIBitsToDevice(static_cast<HDC>(canvas.Context()), left, top, wide, tall, 0, 0, 0, tall,
                          pixels.data(), &info, DIB_RGB_COLORS);
    }
}

namespace {
    /// @brief Convertit une couleur du projet en couleur Windows.
    COLORREF Paint(const ecosim::Color color) { return RGB(color.red, color.green, color.blue); }

    /// @brief Numéro de la dernière version du fond, commun à tous les fonds : deux fonds n'ont jamais la même.
    std::uint64_t lastVersion{0};

    /// @brief Dessine les formes des animaux avec GDI, dans l'ordre.
    void DrawFlatShapes(ecosim::Canvas& canvas, const std::span<const ecosim::FlatShape> shapes) {
        const HDC buffer = static_cast<HDC>(canvas.Context());
        const HGDIOBJ previousPen = SelectObject(buffer, GetStockObject(NULL_PEN));
        // Le pinceau système change de couleur sans créer un objet par disque.
        const HGDIOBJ previousBrush = SelectObject(buffer, GetStockObject(DC_BRUSH));
        // Un stylo par épaisseur et par couleur, créé à la demande et gardé jusqu'à la fin de l'image.
        std::map<std::pair<int, std::uint32_t>, HPEN> pens;
        for (const ecosim::FlatShape& shape : shapes) {
            switch (shape.kind) {
                case ecosim::ShapeKind::Disc:
                    SetDCBrushColor(buffer, Paint(shape.color));
                    Ellipse(buffer, shape.x - shape.size, shape.y - shape.size, shape.x + shape.size + 1,
                            shape.y + shape.size + 1);
                    break;
                case ecosim::ShapeKind::Stroke: {
                    const std::pair key{shape.size, static_cast<std::uint32_t>(Paint(shape.color))};
                    auto pen = pens.find(key);
                    if (pen == pens.end()) {
                        pen = pens.emplace(key, CreatePen(PS_SOLID, shape.size, Paint(shape.color))).first;
                    }
                    SelectObject(buffer, pen->second);
                    MoveToEx(buffer, shape.x, shape.y, nullptr);
                    LineTo(buffer, shape.endX, shape.endY);
                    SelectObject(buffer, GetStockObject(NULL_PEN));
                    break;
                }
                case ecosim::ShapeKind::Dot:
                    canvas.Fill({shape.x, shape.y, shape.size, shape.size}, shape.color);
                    break;
            }
        }
        SelectObject(buffer, previousBrush);
        SelectObject(buffer, previousPen);
        for (const auto& [key, pen] : pens) DeleteObject(pen);
    }
}

namespace ecosim {
    void GroundCache::Update(Canvas& canvas, const World& world, const FlatView& view,
                             const std::optional<Season> season) {
        const std::array<double, 3> placed{view.CellSize(), view.ScreenX(0.0), view.ScreenY(0.0)};
        const std::array<int, 2> size{world.Width(), world.Height()};
        // Comparer les cases coûte bien moins que les dessiner. Une case de plus tout autour : ses voisines font des ombres.
        const CellRange visible = view.VisibleCells();
        const CellRange read{std::max(0, visible.left - 1), std::max(0, visible.top - 1),
                             std::min(size[0], visible.right + 1), std::min(size[1], visible.bottom + 1)};
        current.clear();
        for (int y = read.top; y < read.bottom; ++y) {
            for (int x = read.left; x < read.right; ++x) {
                const Cell& cell = world.At(Position{x, y});
                const Color color = ColorOf(world, {x, y}, season);
                // L'octet bas résume le relief (bits 0 à 3), le biome (4 et 5) et le feu (6 et 7) ; le bit 32 dit l'eau.
                const int shape = cell.Elevation() | static_cast<int>(cell.Zone()) << 4
                                  | static_cast<int>(cell.IsBurning()) << 6 | static_cast<int>(cell.IsScorched()) << 7;
                current.push_back(static_cast<std::uint64_t>(cell.Ground() == Terrain::Eau) << 32
                                  | static_cast<std::uint32_t>(color.red << 24 | color.green << 16
                                                               | color.blue << 8 | shape));
            }
        }
        const bool resized = !image || image->Width() != canvas.Width() || image->Height() != canvas.Height();
        bool redrawAll = resized || placed != placement || size != mapSize || current.size() != cells.size();
        // De loin, le sol est une image calculée pixel par pixel : elle se refait en entier.
        const bool farAway = view.CellSize() < SmallestDrawnCell;
        // Les ombres suivent les paliers des voisines et les plages leur eau : un palier différent, donc une autre carte,
        // ou une case devenue de l'eau (une source) redessine tout. Le feu n'en fait pas partie : il ne change que sa case.
        constexpr std::uint64_t reliefBiomeAndWater{0x1'0000'003F};
        for (std::size_t i = 0; !redrawAll && i < current.size(); ++i) {
            const bool otherMap = (current[i] & reliefBiomeAndWater) != (cells[i] & reliefBiomeAndWater);
            if (current[i] != cells[i] && (farAway || otherMap)) redrawAll = true;
        }
        if (redrawAll) {
            if (resized) image = std::make_unique<Canvas>(nullptr, canvas.Width(), canvas.Height());
            // Autour d'une île, la mer continue jusqu'aux bords de l'image.
            image->Fill({0, 0, canvas.Width(), canvas.Height()}, world.IsIsland() ? DeepWater : Color{30, 30, 30});
            DrawGround(*image, world, view, season);
            placement = placed;
            mapSize = size;
            version = ++lastVersion;
        } else if (current != cells) {
            // Seules les cases dont la couleur ou le feu a changé sont repeintes, par-dessus l'ancien fond.
            const int wide = read.right - read.left;
            for (int y = visible.top; y < visible.bottom; ++y) {
                for (int x = visible.left; x < visible.right; ++x) {
                    const std::size_t i = static_cast<std::size_t>(y - read.top) * wide + (x - read.left);
                    if (current[i] != cells[i]) DrawCell(*image, world, view, {x, y}, season);
                }
            }
            version = ++lastVersion;
        }
        cells.swap(current);
    }

    void GroundCache::Draw(Canvas& canvas, const World& world, const FlatView& view, const std::optional<Season> season) {
        Update(canvas, world, view, season);
        BitBlt(static_cast<HDC>(canvas.Context()), 0, 0, canvas.Width(), canvas.Height(),
               static_cast<HDC>(image->Context()), 0, 0, SRCCOPY);
    }

    std::uint64_t GroundCache::Version() const noexcept { return version; }

    const Canvas& GroundCache::Image() const noexcept { return *image; }

    void DrawFlatMap(Canvas& canvas, const SimulationSnapshot& simulation, const double progress,
                     const std::optional<Position> selected, const FlatView& view, GroundCache& ground,
                     GpuScene* gpu, WorkerPool* workers) {
        const World& world = simulation.world;
        const std::optional<Season> season = simulation.history.back().season;
        // Copie modifiable : les nouveau-nés sont rattachés au trajet de leur parent.
        std::vector<AnimalSnapshot> animals = simulation.animals;
        AttachNewbornsToParents(animals);
        const std::vector<FlatShape> shapes =
            BuildFlatShapes(animals, progress, view, {canvas.Width(), canvas.Height()}, workers);
        const HDC buffer = static_cast<HDC>(canvas.Context());

        // La carte graphique garde le fond ; elle le relit seulement quand il a changé, puis dessine les animaux.
        // En cas d'échec, GDI reprend.
        bool drawn = false;
        if (gpu && gpu->IsAvailable()) {
            ground.Update(canvas, world, view, season);
            drawn = (gpu->HasBackground(ground.Version(), canvas.Width(), canvas.Height())
                     || gpu->SetBackground(ground.Image().Context(), canvas.Width(), canvas.Height(), ground.Version()))
                    && gpu->DrawShapes(buffer, shapes, canvas.Width(), canvas.Height());
        }
        if (!drawn) {
            ground.Draw(canvas, world, view, season);
            DrawFlatShapes(canvas, shapes);
        }

        // Cadre autour de la case choisie, assez grand pour rester visible de loin.
        if (selected) {
            const double cellSize = view.CellSize();
            const int left = static_cast<int>(std::floor(view.ScreenX(selected->x)));
            const int top = static_cast<int>(std::floor(view.ScreenY(selected->y)));
            const int side = std::max(8, static_cast<int>(cellSize) - 1);
            RECT frame{left, top, left + side, top + side};
            const HBRUSH frameBrush = CreateSolidBrush(RGB(255, 255, 255));
            for (int thickness = 0; thickness < 3; ++thickness) {
                FrameRect(buffer, &frame, frameBrush);
                InflateRect(&frame, -1, -1);
            }
            DeleteObject(frameBrush);
        }
    }
}
