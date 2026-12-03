/**
 * @file
 * @brief Construction du décor de la vue 3D.
 */
module ecosim.backdrop;

import std;

namespace {
    using ecosim::Color;
    using ecosim::Face;
    using ecosim::FaceKind;
    using ecosim::ScreenPoint;
    using ecosim::Vec3;

    /// @brief Les couleurs du décor pour un moment de l'année.
    struct Palette {
        /// @brief Haut du ciel.
        Color zenith;
        /// @brief Ciel à l'horizon.
        Color haze;
        /// @brief Soleil.
        Color sun;
        /// @brief Nuages.
        Color cloud;
        /// @brief Mer près de l'horizon.
        Color farSea;
        /// @brief Mer au bas de l'image.
        Color nearSea;
    };

    /// @brief Nombre de bandes du dégradé du ciel.
    constexpr int SkyBands{24};
    /// @brief Nombre de bandes du dégradé de la mer.
    constexpr int SeaBands{32};
    /// @brief Nombre de vagues sur le plus grand côté du carré de mer qui les porte.
    constexpr int WaveRows{34};
    /// @brief Terre du socle, la même que celle des flancs du relief.
    constexpr Color Earth{112, 86, 56};
    /// @brief Roche du bas du socle.
    constexpr Color Rock{96, 88, 82};
    /// @brief Fond sombre sous les cases, visible dans leur quadrillage.
    constexpr Color Grid{22, 30, 42};

    /// @brief Les couleurs d'une saison ; sans saisons, celles d'un beau jour. Celles de l'eau viennent de ecosim::WaterLookOf.
    Palette PaletteOf(const std::optional<ecosim::Season> season) {
        const ecosim::WaterLook water = ecosim::WaterLookOf(season);
        const auto palette = [&water](const Color zenith, const Color sun, const Color cloud) {
            return Palette{zenith, water.haze, sun, cloud, water.farSea, water.nearSea};
        };
        const Palette fine = palette({58, 112, 180}, {255, 232, 150}, {246, 249, 252});
        if (!season) return fine;
        switch (*season) {
            case ecosim::Season::Spring: break;
            case ecosim::Season::Summer: return palette({34, 104, 196}, {255, 222, 96}, {255, 255, 255});
            case ecosim::Season::Autumn: return palette({82, 100, 152}, {255, 170, 84}, {248, 226, 206});
            case ecosim::Season::Winter: return palette({104, 128, 160}, {244, 244, 230}, {232, 236, 242});
        }
        return fine;
    }

    /// @brief Ajoute un rectangle aligné sur l'écran.
    void AddBand(std::vector<Face>& faces, const int left, const int top, const int right, const int bottom,
                 const Color color, const FaceKind kind) {
        faces.push_back({{{{left, top}, {right, top}, {right, bottom}, {left, bottom}}}, 4, color, kind, std::nullopt});
    }

    /// @brief Ajoute un dégradé vertical en bandes qui se suivent sans trou.
    /// @param faces Liste complétée.
    /// @param width Largeur de l'image.
    /// @param top Ordonnée du haut.
    /// @param bottom Ordonnée du bas ; rien n'est ajouté si elle n'est pas sous le haut.
    /// @param upper Couleur du haut.
    /// @param lower Couleur du bas.
    /// @param bands Nombre de bandes au plus.
    /// @param kind Ce que représentent les bandes.
    void AddGradient(std::vector<Face>& faces, const int width, const int top, const int bottom, const Color upper,
                     const Color lower, const int bands, const FaceKind kind) {
        const int height = bottom - top;
        const int count = std::min(bands, height);
        for (int i = 0; i < count; ++i) {
            AddBand(faces, 0, top + height * i / count, width, top + height * (i + 1) / count,
                    ecosim::MixColors(upper, lower, count > 1 ? static_cast<double>(i) / (count - 1) : 0.0), kind);
        }
    }

    /// @brief Ajoute une ellipse de douze côtés, en deux polygones. Son bas peut être aplati.
    /// @param faces Liste complétée.
    /// @param x Abscisse du centre.
    /// @param y Ordonnée du centre.
    /// @param rx Demi-largeur.
    /// @param ry Demi-hauteur au-dessus du centre.
    /// @param below Demi-hauteur sous le centre.
    /// @param color Couleur.
    /// @param kind Ce que représente l'ellipse.
    void AddEllipse(std::vector<Face>& faces, const double x, const double y, const double rx, const double ry,
                    const double below, const Color color, const FaceKind kind) {
        for (int half = 0; half < 2; ++half) {
            Face face{{}, 7, color, kind, std::nullopt};
            for (int i = 0; i <= 6; ++i) {
                const double angle = (half * 6 + i) * std::numbers::pi / 6.0;
                const double up = std::sin(angle);
                face.points[static_cast<std::size_t>(i)] = {
                    static_cast<int>(std::lround(x + rx * std::cos(angle))),
                    static_cast<int>(std::lround(y - (up >= 0.0 ? ry : below) * up))};
            }
            faces.push_back(face);
        }
    }

    /// @brief Ajoute un quadrilatère de l'espace ; rien si un de ses sommets est derrière la caméra.
    void AddQuad(std::vector<Face>& faces, const ecosim::CameraFrame& frame, const std::array<Vec3, 4>& corners,
                 const Color color, const FaceKind kind) {
        Face face{{}, 4, color, kind, std::nullopt};
        for (std::size_t i = 0; i < corners.size(); ++i) {
            const auto point = frame.Project(corners[i]);
            if (!point) return;
            face.points[i] = *point;
        }
        faces.push_back(face);
    }

    /// @brief Où se voit, d'un bord à l'autre de l'image, un objet lointain placé dans une direction.
    /// @param azimuth Direction de l'objet autour de la carte, en radians.
    /// @param yaw Angle de la caméra.
    /// @param width Largeur de l'image.
    /// @return Son abscisse : le milieu de l'image quand la caméra lui fait face, hors de l'image quand elle lui tourne le dos.
    double ScreenAcross(const double azimuth, const double yaw, const int width) {
        return width * (0.5 + std::remainder(azimuth - yaw, 2.0 * std::numbers::pi) / 1.6);
    }

    /// @brief Ajoute le soleil et ses deux halos, dans le ciel.
    void AddSun(std::vector<Face>& faces, const Palette& colors, const double yaw, const ecosim::Viewport viewport,
                const int horizon) {
        const double radius = std::min(viewport.height * 0.032, horizon * 0.24);
        if (radius < 3.0) return;
        const double x = ScreenAcross(0.46, yaw, viewport.width);
        const double y = horizon * 0.5;
        if (x < -radius * 3.0 || x > viewport.width + radius * 3.0) return;
        const Color sky = ecosim::MixColors(colors.zenith, colors.haze, 0.5);
        for (const auto& [size, strength] : {std::pair{1.9, 0.16}, std::pair{1.4, 0.34}, std::pair{1.0, 1.0}}) {
            const double r = std::min(radius * size, y);
            AddEllipse(faces, x, y, r, r, std::min(r, horizon - y), ecosim::MixColors(sky, colors.sun, strength), FaceKind::Sun);
        }
    }

    /// @brief Ajoute les nuages : des bouffées au dessous plat, ombrées, qui dérivent lentement autour de la carte.
    void AddClouds(std::vector<Face>& faces, const Palette& colors, const double yaw, const double time,
                   const ecosim::Viewport viewport, const int horizon) {
        if (horizon < 24) return;
        for (int cloud = 0; cloud < ecosim::CloudCount; ++cloud) {
            const double azimuth = (cloud + ecosim::DecorNoise(cloud, 1) * 0.6) * 2.0 * std::numbers::pi / ecosim::CloudCount
                                   + time * (0.008 + ecosim::DecorNoise(cloud, 2) * 0.008);
            const double x = ScreenAcross(azimuth, yaw, viewport.width);
            const double size = std::min(viewport.height * (0.022 + ecosim::DecorNoise(cloud, 3) * 0.022), horizon * 0.22);
            if (x < -size * 4.0 || x > viewport.width + size * 4.0) continue;
            // Le dessous du nuage reste au-dessus de l'horizon.
            const double base = horizon * (0.34 + ecosim::DecorNoise(cloud, 4) * 0.56);
            const double room = base / (size * 1.25);
            const double scale = size * std::min(1.0, room);
            const Color sky = ecosim::MixColors(colors.zenith, colors.haze, base / horizon);
            const Color shade = ecosim::MixColors(sky, colors.cloud, 0.55);
            const Color light = ecosim::MixColors(sky, colors.cloud, 0.92);
            // Quatre bouffées : leur place et leur taille, en parts de la taille du nuage.
            constexpr std::array<std::array<double, 3>, 4> Puffs{{
                {-1.35, 0.35, 0.62}, {-0.45, 0.62, 1.0}, {0.55, 0.52, 0.86}, {1.45, 0.3, 0.55}}};
            for (const auto& [across, lift, radius] : Puffs) {
                AddEllipse(faces, x + across * scale, base - lift * scale * 0.5, radius * scale * 1.1,
                           radius * scale * 0.72, radius * scale * 0.34, shade, FaceKind::Cloud);
            }
            for (const auto& [across, lift, radius] : Puffs) {
                AddEllipse(faces, x + across * scale, base - lift * scale * 0.5 - scale * 0.16, radius * scale * 0.94,
                           radius * scale * 0.62, radius * scale * 0.2, light, FaceKind::Cloud);
            }
        }
    }

    /// @brief Ajoute les vagues : de petits traits clairs posés sur la mer, autour de l'île, qui dansent avec le temps.
    void AddWaves(std::vector<Face>& faces, const Palette& colors, const ecosim::CameraFrame& frame, const double yaw,
                  const ecosim::World& world, const ecosim::Viewport viewport, const int horizon,
                  const double sea, const double time) {
        const int mapWidth = world.Width();
        const int mapHeight = world.Height();
        const bool island = world.IsIsland();
        const double size = std::max(mapWidth, mapHeight);
        const double spacing = size * 4.0 / WaveRows;
        // Les traits suivent la droite de l'image : ils restent horizontaux quand la caméra tourne.
        const double alongX = std::cos(yaw);
        const double alongZ = -std::sin(yaw);
        for (int row = 0; row < WaveRows; ++row) {
            for (int column = 0; column < WaveRows; ++column) {
                const int index = row * WaveRows + column;
                const double phase = ecosim::DecorNoise(index, 7) * 2.0 * std::numbers::pi;
                const double x = mapWidth / 2.0 - size * 2.0 + (column + ecosim::DecorNoise(index, 5)) * spacing;
                const double z = mapHeight / 2.0 - size * 2.0 + (row + ecosim::DecorNoise(index, 6)) * spacing
                                 + std::sin(time * 0.6 + phase) * spacing * 0.08;
                // Sous la carte, la mer ne se voit pas ; sur une île, seulement sous la terre.
                if (island) {
                    const ecosim::Position cell = ecosim::CellAt({x, z});
                    if (world.IsInside(cell) && !ecosim::IsLowWater(world.At(cell))) continue;
                } else if (x > -1.0 && x < mapWidth + 1.0 && z > -1.0 && z < mapHeight + 1.0) {
                    continue;
                }
                const double swell = 0.5 + 0.5 * std::sin(time * 1.3 + phase);
                const double half = spacing * (0.06 + 0.16 * swell);
                const double thick = spacing * 0.028;
                const auto centre = frame.Project({x, sea, z});
                if (!centre || centre->y <= horizon + 2 || centre->y > viewport.height
                    || centre->x < 0 || centre->x > viewport.width) {
                    continue;
                }
                const double depth = static_cast<double>(centre->y - horizon) / std::max(1, viewport.height - horizon);
                const Color water = ecosim::MixColors(colors.farSea, colors.nearSea, depth);
                AddQuad(faces, frame,
                        {{{x - alongX * half, sea, z - alongZ * half},
                          {x + alongZ * thick, sea, z - alongX * thick},
                          {x + alongX * half, sea, z + alongZ * half},
                          {x - alongZ * thick, sea, z + alongX * thick}}},
                        ecosim::MixColors(water, colors.haze, 0.18 + 0.28 * swell), FaceKind::Wave);
            }
        }
    }

    /// @brief Un côté de l'île.
    struct Shore {
        /// @brief Point de départ du côté.
        double x;
        /// @brief Point de départ du côté, sur l'axe des lignes.
        double z;
        /// @brief Pas d'une case le long du côté, sur l'axe des colonnes.
        double stepX;
        /// @brief Pas d'une case le long du côté, sur l'axe des lignes.
        double stepZ;
        /// @brief Direction du large, sur l'axe des colonnes.
        double outX;
        /// @brief Direction du large, sur l'axe des lignes.
        double outZ;
        /// @brief Nombre de cases du côté.
        int cells;
        /// @brief Vrai si la caméra voit sa paroi.
        bool faces;
        /// @brief Part de lumière, comme les flancs du relief.
        double light;
    };

    /// @brief Ajoute autour de l'île une bande de mer d'une couleur, au bord du large irrégulier et mouvant.
    /// @param faces Liste complétée.
    /// @param frame Caméra figée.
    /// @param shores Les quatre côtés de l'île.
    /// @param width Largeur moyenne de la bande, en cases.
    /// @param sea Hauteur de la mer.
    /// @param time Temps réel écoulé : il fait aller et venir le bord.
    /// @param salt Distingue le dessin d'une bande de celui d'une autre.
    /// @param color Couleur.
    void AddRing(std::vector<Face>& faces, const ecosim::CameraFrame& frame, const std::array<Shore, 4>& shores,
                 const double width, const double sea, const double time, const int salt, const Color color) {
        int side = 0;
        for (const Shore& shore : shores) {
            // La largeur en un point du bord : deux morceaux voisins la partagent, la bande n'a pas de trou.
            const auto widthAt = [&](const int i) {
                const int index = side * 100003 + i;
                const double phase = ecosim::DecorNoise(index, salt) * 2.0 * std::numbers::pi;
                return width * (0.74 + 0.4 * ecosim::DecorNoise(index, salt + 1) + 0.12 * std::sin(time * 1.4 + phase));
            };
            for (int i = 0; i < shore.cells; ++i) {
                const double x = shore.x + shore.stepX * i;
                const double z = shore.z + shore.stepZ * i;
                const double endX = x + shore.stepX;
                const double endZ = z + shore.stepZ;
                const double first = widthAt(i);
                const double last = widthAt(i + 1);
                // Aux deux bouts du côté, la bande déborde pour fermer le coin.
                const double before = i == 0 ? first : 0.0;
                const double after = i == shore.cells - 1 ? last : 0.0;
                AddQuad(faces, frame,
                        {{{x, sea, z},
                          {endX, sea, endZ},
                          {endX + shore.stepX * after + shore.outX * last, sea, endZ + shore.stepZ * after + shore.outZ * last},
                          {x - shore.stepX * before + shore.outX * first, sea, z - shore.stepZ * before + shore.outZ * first}}},
                        color, FaceKind::Shore);
            }
            ++side;
        }
    }

    /// @brief Ajoute le fond sombre sous les cases qui ont une dalle : il se voit dans leur quadrillage. Rien sous la mer et les lacs.
    ///
    /// La carte est couverte par blocs : un seul grand polygone disparaîtrait dès qu'un coin passe derrière la caméra. Un bloc qui contient de l'eau est découpé ligne par ligne autour d'elle.
    void AddPlate(std::vector<Face>& faces, const ecosim::CameraFrame& frame, const ecosim::World& world) {
        const int block = std::max(4, std::max(world.Width(), world.Height()) / 32);
        const auto quad = [&](const int left, const int back, const int right, const int front) {
            const double x = left;
            const double z = back;
            const double endX = right;
            const double endZ = front;
            AddQuad(faces, frame, {{{x, 0.0, z}, {endX, 0.0, z}, {endX, 0.0, endZ}, {x, 0.0, endZ}}}, Grid, FaceKind::Shore);
        };
        const auto wet = [&world](const int x, const int z) { return ecosim::IsLowWater(world.At({x, z})); };
        for (int back = 0; back < world.Height(); back += block) {
            for (int left = 0; left < world.Width(); left += block) {
                const int right = std::min(left + block, world.Width());
                const int front = std::min(back + block, world.Height());
                bool whole = true;
                for (int z = back; z < front && whole; ++z) {
                    for (int x = left; x < right && whole; ++x) whole = !wet(x, z);
                }
                if (whole) {
                    quad(left, back, right, front);
                    continue;
                }
                for (int z = back; z < front; ++z) {
                    for (int x = left; x < right;) {
                        if (wet(x, z)) {
                            ++x;
                            continue;
                        }
                        int end = x + 1;
                        while (end < right && !wet(end, z)) ++end;
                        quad(x, z, end, z + 1);
                        x = end;
                    }
                }
            }
        }
    }

    /// @brief Ajoute la surface des lacs d'une carte posée sur un socle, de la couleur de la mer vue au même endroit de l'image.
    void AddLakes(std::vector<Face>& faces, const Palette& colors, const ecosim::CameraFrame& frame,
                  const ecosim::World& world, const ecosim::Viewport viewport, const int horizon) {
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) {
                if (!ecosim::IsLowWater(world.At({x, y}))) continue;
                const auto centre = frame.Project({x + 0.5, -ecosim::WaterDrop, y + 0.5});
                if (!centre) continue;
                const double depth = static_cast<double>(centre->y - horizon) / std::max(1, viewport.height - horizon);
                const double left = x;
                const double back = y;
                AddQuad(faces, frame,
                        {{{left, -ecosim::WaterDrop, back}, {left + 1.0, -ecosim::WaterDrop, back},
                          {left + 1.0, -ecosim::WaterDrop, back + 1.0}, {left, -ecosim::WaterDrop, back + 1.0}}},
                        ecosim::MixColors(colors.farSea, colors.nearSea, depth), FaceKind::Shore);
            }
        }
    }

    /// @brief Ajoute les rivages de la mer et des lacs : autour de chaque case de terre qui les touche, des hauts-fonds de plus en plus clairs puis l'écume.
    ///
    /// Les ronds de cases voisines se recouvrent : leur contour dessine une rive arrondie, qui suit celle de la carte. Ils sont dessinés avant les dalles, qui cachent ce qui passe sous la terre.
    /// @param faces Liste complétée.
    /// @param look Couleurs de l'eau de la saison.
    /// @param frame Caméra figée.
    /// @param world Carte.
    /// @param time Temps réel écoulé : il fait aller et venir les bords.
    void AddShores(std::vector<Face>& faces, const ecosim::WaterLook& look, const ecosim::CameraFrame& frame,
                   const ecosim::World& world, const double time) {
        std::vector<ecosim::Position> shore;
        for (int y = 0; y < world.Height(); ++y) {
            for (int x = 0; x < world.Width(); ++x) {
                if (!world.IsCoast({x, y})) continue;
                const std::vector<ecosim::Position> around = world.Neighbors({x, y});
                if (std::ranges::any_of(around, [&world](const ecosim::Position next) {
                        return ecosim::IsLowWater(world.At(next));
                    })) {
                    shore.push_back({x, y});
                }
            }
        }
        // Autour d'une île, le large continue hors de la carte ; sur un socle, rien ne dépasse de ses bords.
        std::optional<std::array<double, 4>> bounds;
        if (!world.IsIsland()) bounds = {0.0, static_cast<double>(world.Width()), 0.0, static_cast<double>(world.Height())};
        for (std::size_t band = 0; band < look.bands.size(); ++band) {
            for (const ecosim::Position cell : shore) {
                ecosim::AddShoreDisc(faces, frame, world, cell, band, -ecosim::WaterDrop, time, bounds,
                                     look.bands[band], FaceKind::Shore);
            }
        }
    }

    /// @brief Ajoute le socle d'une carte qui n'est pas une île : hauts-fonds et écume sur la mer, puis parois de terre et de roche.
    void AddSocle(std::vector<Face>& faces, const Palette& colors, const ecosim::CameraFrame& frame, const Vec3 eye,
                  const ecosim::World& world, const double sea, const double time) {
        const int mapWidth = world.Width();
        const int mapHeight = world.Height();
        const double w = mapWidth;
        const double h = mapHeight;
        const std::array<Shore, 4> shores{{
            {0.0, 0.0, 0.0, 1.0, -1.0, 0.0, mapHeight, eye.x < 0.0, 0.72},
            {w, 0.0, 0.0, 1.0, 1.0, 0.0, mapHeight, eye.x > w, 0.72},
            {0.0, 0.0, 1.0, 0.0, 0.0, -1.0, mapWidth, eye.z < 0.0, 0.92},
            {0.0, h, 1.0, 0.0, 0.0, 1.0, mapWidth, eye.z > h, 0.92}}};
        const double depth = -sea;
        // Du large vers la côte : deux hauts-fonds de plus en plus clairs, puis un liseré d'écume.
        constexpr Color turquoise{96, 196, 190};
        AddRing(faces, frame, shores, depth * 1.35, sea, time * 0.4, 21, ecosim::MixColors(colors.nearSea, turquoise, 0.24));
        AddRing(faces, frame, shores, depth * 0.7, sea, time * 0.7, 31, ecosim::MixColors(colors.nearSea, turquoise, 0.5));
        AddRing(faces, frame, shores, depth * 0.17, sea, time, 41, ecosim::MixColors(colors.haze, {255, 255, 255}, 0.5));
        const auto shaded = [](const Color color, const double light) {
            return Color{static_cast<int>(color.red * light), static_cast<int>(color.green * light),
                         static_cast<int>(color.blue * light)};
        };
        int index = 0;
        for (const Shore& shore : shores) {
            if (!shore.faces) continue;
            for (int i = 0; i < shore.cells; ++i, ++index) {
                const double x = shore.x + shore.stepX * i;
                const double z = shore.z + shore.stepZ * i;
                const double endX = x + shore.stepX;
                const double endZ = z + shore.stepZ;
                // La limite entre la terre et la roche monte et descend d'une case à l'autre.
                const double left = sea * (0.3 + 0.28 * ecosim::DecorNoise(index, 11));
                const double right = sea * (0.3 + 0.28 * ecosim::DecorNoise(index + 1, 11));
                const double light = shore.light * (0.92 + 0.12 * ecosim::DecorNoise(index, 12));
                // Au bord d'un lac, la paroi s'arrête à sa surface.
                const ecosim::Position inside = ecosim::CellAt({x + shore.stepX * 0.5 - shore.outX * 0.5,
                                                                z + shore.stepZ * 0.5 - shore.outZ * 0.5});
                const double top = ecosim::IsLowWater(world.At(inside)) ? -ecosim::WaterDrop : 0.0;
                AddQuad(faces, frame, {{{x, left, z}, {endX, right, endZ}, {endX, top, endZ}, {x, top, z}}},
                        shaded(Earth, light), FaceKind::Shore);
                AddQuad(faces, frame, {{{x, sea, z}, {endX, sea, endZ}, {endX, right, endZ}, {x, left, z}}},
                        shaded(Rock, light), FaceKind::Shore);
            }
        }
    }
}

namespace ecosim {
    double SeaDepth(const int mapWidth, const int mapHeight) {
        return std::clamp(std::max(mapWidth, mapHeight) * 0.035, 0.6, 8.0);
    }

    int HorizonLine(const OrbitCamera& camera, const int mapWidth, const int mapHeight, const Viewport viewport) {
        const CameraFrame frame = camera.Frame(viewport);
        double highest = viewport.height * LowestHorizon + viewport.height * 0.05;
        for (const double x : {0.0, static_cast<double>(mapWidth)}) {
            for (const double z : {0.0, static_cast<double>(mapHeight)}) {
                if (const auto corner = frame.Project({x, 0.0, z})) {
                    highest = std::min(highest, static_cast<double>(corner->y));
                }
            }
        }
        return static_cast<int>(std::lround(highest - viewport.height * 0.05));
    }

    std::vector<Face> BuildBackdrop(const OrbitCamera& camera, const World& world, const Viewport viewport,
                                    const double time, const std::optional<Season> season) {
        const int mapWidth = world.Width();
        const int mapHeight = world.Height();
        std::vector<Face> faces;
        if (viewport.width <= 0 || viewport.height <= 0) return faces;
        const Palette colors = PaletteOf(season);
        const int horizon = std::clamp(HorizonLine(camera, mapWidth, mapHeight, viewport), 0, viewport.height);
        AddGradient(faces, viewport.width, 0, horizon, colors.zenith, colors.haze, SkyBands, FaceKind::Sky);
        AddSun(faces, colors, camera.Yaw(), viewport, horizon);
        AddClouds(faces, colors, camera.Yaw(), time, viewport, horizon);
        AddGradient(faces, viewport.width, horizon, viewport.height, colors.farSea, colors.nearSea, SeaBands,
                    FaceKind::Sea);
        const CameraFrame frame = camera.Frame(viewport);
        const double sea = world.IsIsland() ? -WaterDrop : -SeaDepth(mapWidth, mapHeight);
        AddWaves(faces, colors, frame, camera.Yaw(), world, viewport, horizon, sea, time);
        // Sur une île, la mer est déjà là ; sur un socle, il faut la surface de ses lacs.
        if (!world.IsIsland()) {
            AddSocle(faces, colors, frame, camera.Position3d(), world, sea, time);
            AddLakes(faces, colors, frame, world, viewport, horizon);
        }
        AddShores(faces, WaterLookOf(season), frame, world, time);
        AddPlate(faces, frame, world);
        return faces;
    }
}
