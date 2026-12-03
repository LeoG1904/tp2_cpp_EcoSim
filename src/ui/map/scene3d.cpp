/**
 * @file
 * @brief Construction du sol, des obstacles, de l'herbe et des animaux en 3D.
 */
module ecosim.scene3d;

import std;
import ecosim.animation;

namespace {
    using ecosim::Color;
    using ecosim::Face;
    using ecosim::FaceKind;
    using ecosim::Vec3;

    /// @brief Un bloc posé à plat, orientable autour de la verticale.
    struct Box {
        /// @brief Centre, sur l'axe des colonnes.
        double x;
        /// @brief Centre, sur l'axe des lignes.
        double z;
        /// @brief Demi-longueur dans la direction heading.
        double halfAlong;
        /// @brief Demi-largeur perpendiculaire à heading.
        double halfAcross;
        /// @brief Hauteur du dessous.
        double bottom;
        /// @brief Hauteur du dessus.
        double top;
        /// @brief Orientation, en radians.
        double heading;
        /// @brief Couleur du dessus ; les côtés sont assombris.
        Color color;
        /// @brief Ce que représente le bloc.
        FaceKind kind;
        /// @brief Espèce, si le bloc fait partie d'un animal.
        std::optional<ecosim::AnimalKind> species;
    };

    /// @brief Une touffe d'herbe à trois pointes, tournée vers la caméra.
    struct Tuft {
        /// @brief Sommets de la touffe dans l'espace.
        std::array<Vec3, ecosim::MaxFacePoints> corners;
        /// @brief Couleur de la touffe.
        Color color;
    };

    /// @brief Un élément posé au sol, trié par distance avant le dessin.
    struct Object {
        /// @brief Carré de la distance à la caméra.
        double distance;
        /// @brief Blocs d'un obstacle ou d'un animal.
        std::vector<Box> boxes;
        /// @brief Touffe d'herbe, le cas échéant.
        std::optional<Tuft> tuft{};
    };

    /// @brief Ce que partagent les fonctions qui ajoutent des polygones.
    struct Context {
        /// @brief Caméra utilisée pour la projection.
        const ecosim::OrbitCamera& camera;
        /// @brief La même caméra, figée pour l'image : ses axes ne sont calculés qu'une fois.
        ecosim::CameraFrame frame;
        /// @brief Position de la caméra.
        Vec3 eye;
        /// @brief Liste de polygones à remplir, dans l'ordre de dessin.
        std::vector<Face>& faces;
        /// @brief Axe des colonnes de la droite de l'image : la largeur d'une touffe d'herbe le suit.
        double rightX;
        /// @brief Axe des lignes de la droite de l'image.
        double rightZ;

        /// @brief Le même contexte, mais qui range ses polygones dans une autre liste : celle d'un paquet de travail.
        /// @param out Liste à remplir.
        Context Into(std::vector<Face>& out) const { return {camera, frame, eye, out, rightX, rightZ}; }
    };

    /// @brief Assombrit une couleur.
    /// @param light Part de lumière conservée, de 0 à 1.
    /// @param color Couleur de départ.
    Color Shade(const Color color, const double light) {
        return {static_cast<int>(color.red * light), static_cast<int>(color.green * light),
                static_cast<int>(color.blue * light)};
    }

    /// @brief Carré de la distance entre deux points ; suffit pour les comparer.
    double SquaredDistance(const Vec3 a, const Vec3 b) {
        const double x = a.x - b.x;
        const double y = a.y - b.y;
        const double z = a.z - b.z;
        return x * x + y * y + z * z;
    }

    /// @brief Projette un polygone et l'ajoute ; il est ignoré si un sommet passe derrière la caméra.
    /// @tparam Count Nombre de sommets.
    template <std::size_t Count>
    void AddFace(const Context& context, const std::array<Vec3, Count>& corners, const Color color,
                 const FaceKind kind, const std::optional<ecosim::AnimalKind> species = std::nullopt) {
        static_assert(Count <= ecosim::MaxFacePoints);
        Face face{{}, Count, color, kind, species};
        for (std::size_t i = 0; i < corners.size(); ++i) {
            const auto point = context.frame.Project(corners[i]);
            if (!point) return;
            face.points[i] = *point;
        }
        context.faces.push_back(face);
    }

    /// @brief Ajoute une dalle du sol.
    /// @param margin Retrait sur les bords, qui dessine le quadrillage.
    /// @param context Caméra, image et liste à remplir.
    /// @param x Bord de la case sur l'axe des colonnes.
    /// @param z Bord de la case sur l'axe des lignes.
    /// @param y Hauteur de la dalle.
    /// @param color Couleur de la dalle.
    /// @param kind Ce que représente la dalle.
    void AddTile(const Context& context, const double x, const double z, const double margin,
                 const double y, const Color color, const FaceKind kind) {
        const double left = x + margin;
        const double right = x + 1.0 - margin;
        const double back = z + margin;
        const double front = z + 1.0 - margin;
        AddFace(context, std::array<Vec3, 4>{{{left, y, back}, {right, y, back}, {right, y, front}, {left, y, front}}},
                color, kind);
    }

    /// @brief La hauteur du dessus d'une case.
    double TopOf(const ecosim::World& world, const ecosim::Position cell) {
        return ecosim::HeightOfLevel(world.At(cell).Elevation());
    }

    /// @brief La hauteur de ce qu'on voit d'une case : son sol, ou la surface de l'eau, un peu plus basse.
    double SurfaceOf(const ecosim::World& world, const ecosim::Position cell) {
        return TopOf(world, cell) - (world.At(cell).Ground() == ecosim::Terrain::Eau ? ecosim::WaterDrop : 0.0);
    }

    /// @brief Ajoute les flancs visibles d'une case : ceux qui dominent une voisine, ou le bord de la carte, du côté de la caméra.
    void AddCliffs(const Context& context, const ecosim::World& world, const ecosim::Position cell) {
        const double top = SurfaceOf(world, cell);
        if (top <= 0.0 && !world.IsCoast(cell)) return;
        const double x = cell.x;
        const double z = cell.y;
        /// @brief Un côté : la voisine d'en face, les deux bouts de son bord et sa part de lumière.
        struct Side {
            /// @brief Case voisine, qui peut être hors de la carte.
            ecosim::Position neighbor;
            /// @brief Premier bout du bord.
            std::pair<double, double> from;
            /// @brief Second bout du bord.
            std::pair<double, double> to;
            /// @brief Vrai si la caméra est de ce côté.
            bool faces;
            /// @brief Part de lumière.
            double light;
        };
        const std::array<Side, 4> sides{{
            {{cell.x - 1, cell.y}, {x, z}, {x, z + 1}, context.eye.x < x, 0.72},
            {{cell.x + 1, cell.y}, {x + 1, z}, {x + 1, z + 1}, context.eye.x > x + 1, 0.72},
            {{cell.x, cell.y - 1}, {x, z}, {x + 1, z}, context.eye.z < z, 0.92},
            {{cell.x, cell.y + 1}, {x, z + 1}, {x + 1, z + 1}, context.eye.z > z + 1, 0.92}}};
        for (const Side& side : sides) {
            if (!side.faces) continue;
            const double bottom = world.IsInside(side.neighbor) ? SurfaceOf(world, side.neighbor) : 0.0;
            if (bottom >= top) continue;
            // Les flancs des sommets sont rocheux, sans neige : elle ne tient pas sur une paroi.
            const int level = world.At(cell).Elevation();
            const Color earth = ecosim::SummitTint({112, 86, 56}, std::min(level, ecosim::SnowLevel - 1));
            const Color soil = Shade(ecosim::LevelTint(earth, level), side.light);
            AddFace(context, std::array<Vec3, 4>{{{side.from.first, bottom, side.from.second},
                                                  {side.to.first, bottom, side.to.second},
                                                  {side.to.first, top, side.to.second},
                                                  {side.from.first, top, side.from.second}}},
                    soil, FaceKind::Cliff);
        }
    }

    /// @brief Ajoute le dessus et les côtés d'un bloc tournés vers la caméra.
    void AddBox(const Context& context, const Box& box) {
        const double alongX = std::cos(box.heading);
        const double alongZ = std::sin(box.heading);
        const auto corner = [&](const double along, const double across, const double y) {
            return Vec3{box.x + alongX * along * box.halfAlong - alongZ * across * box.halfAcross, y,
                        box.z + alongZ * along * box.halfAlong + alongX * across * box.halfAcross};
        };
        if (context.eye.y > box.top) {
            AddFace(context, std::array<Vec3, 4>{{corner(-1, -1, box.top), corner(1, -1, box.top),
                                                  corner(1, 1, box.top), corner(-1, 1, box.top)}},
                    box.color, box.kind, box.species);
        }
        // Les quatre côtés : deux extrémités, puis les deux flancs.
        constexpr std::array<std::array<std::pair<double, double>, 2>, 4> sides{{
            {{{1, -1}, {1, 1}}}, {{{-1, 1}, {-1, -1}}}, {{{1, 1}, {-1, 1}}}, {{{-1, -1}, {1, -1}}}}};
        for (const auto& side : sides) {
            const Vec3 a = corner(side[0].first, side[0].second, box.bottom);
            const Vec3 b = corner(side[1].first, side[1].second, box.bottom);
            const double centreX = (a.x + b.x) / 2.0;
            const double centreZ = (a.z + b.z) / 2.0;
            const double outX = centreX - box.x;
            const double outZ = centreZ - box.z;
            if ((context.eye.x - centreX) * outX + (context.eye.z - centreZ) * outZ <= 0.0) continue;
            // La lumière dépend de l'orientation du côté.
            const double light = 0.56 + 0.16 * std::abs(outX) / std::hypot(outX, outZ);
            AddFace(context, std::array<Vec3, 4>{{a, b, {b.x, box.top, b.z}, {a.x, box.top, a.z}}},
                    Shade(box.color, light), box.kind, box.species);
        }
    }

    /// @brief Couleur du sol selon le terrain, l'herbe, le biome et la saison.
    Color GroundColor(const ecosim::Cell& cell, const std::optional<ecosim::Season> season) {
        switch (cell.Ground()) {
            case ecosim::Terrain::Eau: return ecosim::ShallowWater;
            case ecosim::Terrain::Obstacle: return ecosim::SummitTint({78, 78, 74}, cell.Elevation());
            case ecosim::Terrain::Prairie: break;
        }
        const double ratio = static_cast<double>(cell.Vegetation()) / ecosim::Cell::MaxVegetation;
        const Color grass{static_cast<int>(150 - ratio * 90), static_cast<int>(110 + ratio * 90), 70};
        const Color ground = ecosim::SeasonTint(ecosim::BiomeTint(grass, cell.Zone()), season);
        return ecosim::FireTint(ecosim::SummitTint(ground, cell.Elevation()), cell.IsBurning(), cell.IsScorched());
    }

    /// @brief Nombre pseudo-aléatoire stable, de 0 à 1 : l'herbe ne bouge pas d'une image à l'autre.
    double Noise(const int x, const int z, const int index) {
        std::uint32_t value = static_cast<std::uint32_t>(x) * 73856093u
                            ^ static_cast<std::uint32_t>(z) * 19349663u
                            ^ static_cast<std::uint32_t>(index) * 83492791u;
        value ^= value >> 13;
        value *= 1274126177u;
        value ^= value >> 16;
        return (value % 1000u) / 999.0;
    }

    /// @brief Écrit les touffes d'herbe d'une prairie, posées à la hauteur donnée, dans leurs places.
    /// @param context Caméra et image.
    /// @param slots Première des GrassTuftCount(vegetation) places réservées aux touffes.
    /// @param x Colonne de la case.
    /// @param z Ligne de la case.
    /// @param vegetation Quantité d'herbe de la case.
    /// @param ground Hauteur du sol.
    /// @param season Saison, qui colore l'herbe ; rien sans saisons.
    /// @param zone Biome de la case, qui colore aussi l'herbe.
    void AddGrass(const Context& context, Object* slots, const int x, const int z, const int vegetation,
                  const double ground, const std::optional<ecosim::Season> season, const ecosim::Biome zone) {
        // Places des touffes dans la case ; un petit décalage évite l'effet de quadrillage.
        constexpr std::array<std::pair<double, double>, ecosim::MaxGrassTufts> places{{
            {0.50, 0.50}, {0.24, 0.26}, {0.74, 0.72}, {0.73, 0.28}, {0.27, 0.74}}};
        // La largeur d'une touffe suit la droite de la caméra.
        const double rightX = context.rightX;
        const double rightZ = context.rightZ;
        const double height = ecosim::GrassHeight(vegetation);
        for (int i = 0; i < ecosim::GrassTuftCount(vegetation); ++i) {
            const double baseX = x + places[i].first + (Noise(x, z, i) - 0.5) * 0.12;
            const double baseZ = z + places[i].second + (Noise(z, x, i + 7) - 0.5) * 0.12;
            const double top = height * (0.75 + 0.25 * Noise(x, z, i + 13));
            const double lean = (Noise(x, z, i + 29) - 0.5) * 0.08;
            const auto corner = [&](const double side, const double y) {
                return Vec3{baseX + rightX * side, ground + y, baseZ + rightZ * side};
            };
            // Vert foncé : les touffes se détachent du sol, même sur une prairie bien verte.
            const int shade = static_cast<int>(Noise(x, z, i + 41) * 30.0);
            const Tuft tuft{{corner(-0.09, 0.0), corner(-0.11 + lean, top * 0.75),
                             corner(-0.03, top * 0.30), corner(lean, top),
                             corner(0.03, top * 0.30), corner(0.11 + lean, top * 0.65),
                             corner(0.09, 0.0)},
                            ecosim::SeasonTint(ecosim::BiomeTint({25 + shade / 2, 105 + shade, 35}, zone), season)};
            // La place garde la mémoire de ses blocs d'une image à l'autre.
            slots[i].distance = SquaredDistance(context.eye, {baseX, ground + top / 2, baseZ});
            slots[i].boxes.clear();
            slots[i].tuft = tuft;
        }
    }

    /// @brief Écrit l'arbre d'une case de forêt dans sa place : un tronc et deux étages de feuillage.
    /// @param context Caméra et image.
    /// @param slot Place réservée à l'arbre.
    /// @param x Colonne de la case.
    /// @param z Ligne de la case.
    /// @param ground Hauteur du sol.
    /// @param season Saison, qui colore le feuillage.
    /// @param scorched Vrai en feu ou sous les cendres : l'arbre est noirci.
    void AddTree(const Context& context, Object& slot, const int x, const int z, const double ground,
                 const std::optional<ecosim::Season> season, const bool scorched) {
        // Décalé dans sa case, toujours au même endroit : la forêt ne ressemble pas à un quadrillage.
        const double centerX = x + 0.28 + 0.44 * Noise(x, z, 3);
        const double centerZ = z + 0.28 + 0.44 * Noise(z, x, 11);
        const double size = 0.85 + 0.3 * Noise(x, z, 17);
        const auto part = [&](const double half, const double bottom, const double top, const Color color) {
            return Box{centerX, centerZ, half * size, half * size, ground + bottom * size, ground + top * size,
                       0.0, color, FaceKind::Tree, std::nullopt};
        };
        const Color leaves = scorched ? Color{48, 40, 34} : ecosim::LeafColor(season);
        slot.distance = SquaredDistance(context.eye, {centerX, ground + 0.3, centerZ});
        slot.boxes.assign({part(0.05, 0.0, 0.2, {108, 78, 50}), part(0.2, 0.2, 0.4, leaves),
                           part(0.11, 0.4, 0.62, leaves)});
        slot.tuft.reset();
    }

    /// @brief Le nombre d'objets que porte une case : son arbre, ses touffes d'herbe ou son rocher.
    std::size_t CarriedBy(const ecosim::Cell& cell) {
        if (cell.Ground() == ecosim::Terrain::Obstacle) return 1;
        if (cell.Ground() != ecosim::Terrain::Prairie) return 0;
        // En forêt, l'arbre remplace les touffes : l'herbe se lit à la couleur du sol.
        if (cell.Zone() == ecosim::Biome::Forest) return 1;
        return static_cast<std::size_t>(ecosim::GrassTuftCount(cell.Vegetation()));
    }

    /// @brief Distance autour de son centre, en cases, où un animal est supposé recouvrir le sol.
    constexpr double BodyReach{0.3};

    /// @brief La hauteur du sol sous un animal ; elle varie en douceur quand son trajet change de palier.
    double GroundUnder(const ecosim::World& world, const ecosim::Path& path, const double progress) {
        const double along = std::clamp(progress, 0.0, 1.0) * ecosim::TicksPerGeneration;
        const std::size_t step = std::min(static_cast<std::size_t>(along),
                                          static_cast<std::size_t>(ecosim::TicksPerGeneration - 1));
        const auto height = [&world](const ecosim::Point point) {
            const ecosim::Position cell = ecosim::CellAt(point);
            return world.IsInside(cell) ? TopOf(world, cell) : 0.0;
        };
        return std::lerp(height(path[step]), height(path[step + 1]), along - static_cast<double>(step));
    }

    /// @brief Les blocs d'un animal, posés par rapport à lui : en avant de son centre, et sur le côté.
    ///
    /// Tout suit son sens de marche, son âge et son gène de taille.
    struct ModelParts {
        /// @brief Reçoit les blocs.
        std::vector<Box>& boxes;
        /// @brief Espèce.
        ecosim::AnimalKind kind;
        /// @brief Centre, sur l'axe des colonnes.
        double x;
        /// @brief Centre, sur l'axe des lignes.
        double z;
        /// @brief Sens de la marche, en radians.
        double heading;
        /// @brief Échelle : l'âge et le gène de taille.
        double scale;

        /// @brief Ajoute un bloc.
        /// @param forward Position en avant du centre, avant l'échelle.
        /// @param side Position sur le côté, avant l'échelle.
        /// @param halfAlong Demi-longueur dans le sens de la marche.
        /// @param halfAcross Demi-largeur.
        /// @param bottom Hauteur du dessous.
        /// @param top Hauteur du dessus.
        /// @param color Couleur du dessus.
        void Add(const double forward, const double side, const double halfAlong, const double halfAcross,
                 const double bottom, const double top, const Color color) const {
            boxes.push_back({x + (std::cos(heading) * forward - std::sin(heading) * side) * scale,
                             z + (std::sin(heading) * forward + std::cos(heading) * side) * scale,
                             halfAlong * scale, halfAcross * scale, bottom * scale, top * scale, heading,
                             color, FaceKind::Animal, kind});
        }
    };

    /// @brief Les mesures du corps d'un animal, partagées par ses détails.
    struct BodyShape {
        /// @brief Rayon de la tête.
        double head;
        /// @brief Position de la tête, en avant du centre.
        double headAt;
        /// @brief Hauteur du dessus de la tête.
        double headTop;
    };

    /// @brief Ajoute les détails d'un jeune : taches, courtes oreilles ou queue courte.
    void AddYoungDetails(const ModelParts& model, const ecosim::SpeciesStyle& style, const ecosim::SexLook& look,
                         const BodyShape& body) {
        switch (model.kind) {
            case ecosim::AnimalKind::Deer:
                // Le faon a le dos taché de blanc.
                for (const auto& [forward, side] : {std::pair{-0.07, -0.04}, std::pair{-0.02, 0.045},
                                                    std::pair{0.05, -0.03}}) {
                    model.Add(forward, side, 0.022, 0.022, style.height, style.height + 0.012, look.accent);
                }
                break;
            case ecosim::AnimalKind::Rabbit:
                // Le lapereau n'a que de courtes oreilles.
                for (const double side : {-1.0, 1.0}) {
                    model.Add(body.headAt - 0.03, side * 0.036, 0.016, 0.022, body.headTop, body.headTop + 0.05,
                              look.accent);
                }
                break;
            case ecosim::AnimalKind::Wolf:
                // Le louveteau a deux petites oreilles rondes.
                for (const double side : {-1.0, 1.0}) {
                    model.Add(body.headAt - 0.02, side * 0.07, 0.025, 0.028, body.headTop, body.headTop + 0.06,
                              look.accent);
                }
                break;
            case ecosim::AnimalKind::Fox:
                // Le renardeau a une queue courte.
                model.Add(-style.length / 2.0 - 0.035, 0.0, 0.04, 0.032, 0.08, 0.15, look.body);
                break;
        }
    }

    /// @brief Ajoute les détails d'un adulte, selon son espèce et son sexe : bois, oreilles, crinière, museau ou queue.
    void AddAdultDetails(const ModelParts& model, const ecosim::SpeciesStyle& style, const ecosim::SexLook& look,
                         const BodyShape& body, const bool male) {
        switch (model.kind) {
            case ecosim::AnimalKind::Deer:
                // Le cerf porte des bois : une perche et une branche de chaque côté.
                if (!male) break;
                for (const double side : {-1.0, 1.0}) {
                    model.Add(body.headAt, side * 0.05, 0.014, 0.014, body.headTop, body.headTop + 0.17, look.accent);
                    model.Add(body.headAt, side * 0.095, 0.014, 0.045, body.headTop + 0.09, body.headTop + 0.12,
                              look.accent);
                }
                break;
            case ecosim::AnimalKind::Rabbit:
                // Les lapins ont de longues oreilles : bleues pour le mâle, roses pour la femelle.
                for (const double side : {-1.0, 1.0}) {
                    model.Add(body.headAt - 0.03, side * 0.032, 0.014, 0.018, body.headTop, body.headTop + 0.13,
                              look.accent);
                }
                break;
            case ecosim::AnimalKind::Wolf:
                // Le loup a une crinière sombre, la louve un museau clair.
                if (male) {
                    model.Add(body.headAt * 0.55, 0.0, 0.055, style.thickness * 0.68, style.height * 0.55,
                              style.height + 0.05, look.accent);
                } else {
                    model.Add(body.headAt + body.head, 0.0, 0.035, body.head * 0.6, style.height - body.head * 0.6,
                              style.height + body.head * 0.2, look.accent);
                }
                break;
            case ecosim::AnimalKind::Fox:
                // Les renards ont une longue queue ; celle du mâle a le bout blanc.
                model.Add(-style.length / 2.0 - 0.07, 0.0, 0.075, 0.032, 0.08, 0.15, look.body);
                if (male) model.Add(-style.length / 2.0 - 0.17, 0.0, 0.035, 0.034, 0.08, 0.155, look.accent);
                break;
        }
    }

    /// @brief Construit le modèle d'un animal, orienté dans le sens de sa marche, avec les détails de son sexe ou de son jeune âge.
    /// @param boxes Reçoit les blocs du modèle ; son contenu précédent est effacé, mais sa mémoire est réutilisée.
    /// @param kind Espèce.
    /// @param sex Sexe.
    /// @param age Âge, en générations.
    /// @param x Centre, sur l'axe des colonnes.
    /// @param z Centre, sur l'axe des lignes.
    /// @param heading Sens de la marche, en radians.
    /// @param build Gène de taille.
    /// @param sick Vrai s'il est malade : son pelage est verdi.
    void AnimalModel(std::vector<Box>& boxes, const ecosim::AnimalKind kind, const ecosim::Sex sex, const int age,
                     const double x, const double z, const double heading, const double build, const bool sick) {
        boxes.clear();
        const ecosim::SpeciesStyle& style = ecosim::StyleOf(kind);
        ecosim::SexLook look = ecosim::LookOf(kind, sex, age);
        if (sick) look.body = ecosim::SickTint(look.body);
        const bool young = ecosim::IsYoung(age);
        const ModelParts model{boxes, kind, x, z, heading, (young ? ecosim::YoungScale : 1.0) * build};
        // Un jeune a la tête grosse pour son corps.
        const double head = std::min(0.08, style.thickness / 2.0) * (young ? 1.25 : 1.0);
        const BodyShape body{head, style.length * 0.55, style.height + head * 1.25};
        model.Add(0.0, 0.0, style.length / 2.0, style.thickness / 2.0, 0.03, style.height, look.body);
        model.Add(body.headAt, 0.0, head, head, style.height - head, body.headTop, Shade(look.body, 0.88));
        if (young) AddYoungDetails(model, style, look, body);
        else AddAdultDetails(model, style, look, body, sex == ecosim::Sex::Male);
    }

    /// @brief Écart en colonnes plus lignes entre une case et la caméra : il sert à ranger les cases du plus loin au plus proche.
    double GridDistance(const Context& context, const ecosim::Position cell) {
        return std::abs(cell.x + 0.5 - context.eye.x) + std::abs(cell.y + 0.5 - context.eye.z);
    }

    /// @brief Ajoute une bande à plat le long d'un côté d'une case.
    /// @param context Caméra et liste à remplir.
    /// @param cell Case.
    /// @param side Côté : un pas vers la voisine.
    /// @param width Largeur de la bande, en cases.
    /// @param y Hauteur.
    /// @param color Couleur.
    /// @param kind Ce que représente la bande.
    void AddEdge(const Context& context, const ecosim::Position cell, const ecosim::Position side, const double width,
                 const double y, const Color color, const FaceKind kind) {
        double left = cell.x;
        double right = cell.x + 1.0;
        double back = cell.y;
        double front = cell.y + 1.0;
        if (side.x < 0) right = left + width;
        if (side.x > 0) left = right - width;
        if (side.y < 0) front = back + width;
        if (side.y > 0) back = front - width;
        AddFace(context, std::array<Vec3, 4>{{{left, y, back}, {right, y, back}, {right, y, front}, {left, y, front}}},
                color, kind);
    }

    /// @brief Les quatre côtés d'une case : le pas vers chaque voisine.
    constexpr std::array<ecosim::Position, 4> CellSides{{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}};

    /// @brief Ajoute le sable d'une case basse au bord de l'eau : une bande le long de chaque côté qui la touche.
    /// @param context Caméra et liste à remplir.
    /// @param world Carte.
    /// @param cell Case.
    /// @param season Saison, qui colore le sable.
    void AddBeach(const Context& context, const ecosim::World& world, const ecosim::Position cell,
                  const std::optional<ecosim::Season> season) {
        const ecosim::Cell& here = world.At(cell);
        if (!here.IsAccessible() || here.Elevation() > ecosim::BeachLevel || !world.IsCoast(cell)) return;
        const Color sand = ecosim::LevelTint(ecosim::SeasonTint(ecosim::BeachSand, season), here.Elevation());
        for (const ecosim::Position side : CellSides) {
            const ecosim::Position next{cell.x + side.x, cell.y + side.y};
            if (!world.IsInside(next) || world.At(next).Ground() != ecosim::Terrain::Eau) continue;
            AddEdge(context, cell, side, 0.34, TopOf(world, cell), sand, FaceKind::Beach);
        }
    }

    /// @brief Ajoute le cadre blanc d'une case d'eau choisie : quatre bandes, qui laissent voir l'eau.
    /// @param context Caméra et liste à remplir.
    /// @param world Carte.
    /// @param cell Case.
    void AddWaterFrame(const Context& context, const ecosim::World& world, const ecosim::Position cell) {
        for (const ecosim::Position side : CellSides) {
            AddEdge(context, cell, side, 0.12, SurfaceOf(world, cell), {255, 255, 255}, FaceKind::Selection);
        }
    }

    /// @brief Ajoute une case d'eau en hauteur, que le décor ne peut pas dessiner : ses flancs, puis sa nappe avec les mêmes rivages qu'un lac.
    /// @param context Caméra et liste à remplir.
    /// @param world Carte.
    /// @param cell Case.
    /// @param season Saison, qui colore l'eau.
    /// @param time Temps réel écoulé : il fait bouger l'écume.
    void AddHighWater(const Context& context, const ecosim::World& world, const ecosim::Position cell,
                      const std::optional<ecosim::Season> season, const double time) {
        AddCliffs(context, world, cell);
        const double y = SurfaceOf(world, cell);
        const ecosim::WaterLook look = ecosim::WaterLookOf(season);
        // Les terres autour de la case, coins compris, dont les rivages l'atteignent.
        std::array<ecosim::Position, 8> shore{};
        std::size_t count = 0;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const ecosim::Position next{cell.x + dx, cell.y + dy};
                if (world.IsInside(next) && world.IsCoast(next)) shore[count++] = next;
            }
        }
        AddTile(context, cell.x, cell.y, 0.0, y,
                count > 0 ? look.bands[0] : ecosim::MixColors(look.farSea, look.nearSea, 0.5), FaceKind::Water);
        const std::array<double, 4> bounds{static_cast<double>(cell.x), cell.x + 1.0,
                                           static_cast<double>(cell.y), cell.y + 1.0};
        for (std::size_t band = 1; band < look.bands.size(); ++band) {
            for (std::size_t i = 0; i < count; ++i) {
                ecosim::AddShoreDisc(context.faces, context.frame, world, shore[i], band, y, time, bounds,
                                     look.bands[band], FaceKind::Water);
            }
        }
    }

    /// @brief Ajoute le sol d'une case, ses flancs et, si elle est choisie, son cadre.
    /// @param context Caméra et liste à remplir.
    /// @param world Carte.
    /// @param position Case.
    /// @param selected Case choisie, le cas échéant.
    /// @param season Saison, qui colore les prairies ; rien sans saisons.
    /// @param time Temps réel écoulé : il fait bouger l'écume de l'eau en hauteur.
    void AddGround(const Context& context, const ecosim::World& world, const ecosim::Position position,
                   const std::optional<ecosim::Position> selected, const std::optional<ecosim::Season> season,
                   const double time) {
        const ecosim::Cell& cell = world.At(position);
        if (cell.Ground() == ecosim::Terrain::Eau) {
            // L'eau au plus bas est celle du décor : la case n'a pas de dalle.
            if (!ecosim::IsLowWater(cell)) AddHighWater(context, world, position, season, time);
            if (selected == position) AddWaterFrame(context, world, position);
            return;
        }
        const double ground = TopOf(world, position);
        const Color color = ecosim::LevelTint(GroundColor(cell, season), cell.Elevation());
        AddCliffs(context, world, position);
        if (selected == position) {
            AddTile(context, position.x, position.y, 0.0, ground, {255, 255, 255}, FaceKind::Selection);
            AddTile(context, position.x, position.y, 0.12, ground, color, FaceKind::Ground);
        } else {
            AddTile(context, position.x, position.y, 0.025, ground, color, FaceKind::Ground);
        }
        AddBeach(context, world, position, season);
        if (cell.Zone() == ecosim::Biome::Marsh) {
            // Une flaque au milieu de la case : le marais se reconnaît aussi en relief.
            AddTile(context, position.x, position.y, 0.3, ground,
                    ecosim::LevelTint(ecosim::SeasonTint({60, 116, 156}, season), cell.Elevation()), FaceKind::Puddle);
        }
    }

    /// @brief Ajoute les polygones d'un objet : ses blocs du plus loin au plus proche, puis sa touffe d'herbe.
    /// @param context Caméra et liste à remplir.
    /// @param object Objet ; ses blocs sont rangés sur place.
    void AddObject(const Context& context, Object& object) {
        std::ranges::stable_sort(object.boxes, std::greater{}, [&context](const Box& box) {
            return SquaredDistance(context.eye, {box.x, (box.bottom + box.top) / 2, box.z});
        });
        for (const Box& box : object.boxes) AddBox(context, box);
        if (object.tuft) AddFace(context, object.tuft->corners, object.tuft->color, FaceKind::Grass);
    }

    /// @brief Le rang d'une case dans le tableau des cases, rangées ligne par ligne.
    std::size_t IndexOf(const ecosim::World& world, const ecosim::Position cell) {
        return static_cast<std::size_t>(cell.y) * world.Width() + cell.x;
    }

    /// @brief Tout ce qu'une image de la scène lit sans le modifier : il est rempli une fois par Build et partagé par ses étapes.
    struct SceneInputs {
        /// @brief Carte.
        const ecosim::World& world;
        /// @brief Animaux à dessiner.
        std::span<const ecosim::AnimalSnapshot> animals;
        /// @brief Part écoulée de la génération, de 0 à 1.
        double progress;
        /// @brief Case choisie, le cas échéant.
        std::optional<ecosim::Position> selected;
        /// @brief Groupe de threads qui partage le travail ; nul pour tout faire sur le thread appelant.
        ecosim::WorkerPool* workers;
        /// @brief Saison, qui colore le sol et l'herbe ; rien sans saisons.
        std::optional<ecosim::Season> season;
        /// @brief Temps réel écoulé, en secondes.
        double time;
        /// @brief Caméra figée pour l'image : son contexte ne range aucun polygone, il sert à en créer pour chaque paquet.
        const Context& context;
    };

    /// @brief Un contour plat : un rond, éventuellement coupé à un rectangle.
    struct Outline {
        /// @brief Sommets ; seuls les count premiers servent. Un rond coupé par quatre droites en a 16 au plus.
        std::array<Vec3, 20> points{};
        /// @brief Nombre de sommets.
        std::size_t count{0};
    };

    /// @brief La partie d'un contour convexe située d'un côté d'une droite.
    /// @param outline Contour à couper.
    /// @param axis Coordonnée comparée : x ou z.
    /// @param limit Valeur de la droite.
    /// @param side 1 pour garder au-delà, -1 pour garder en deçà.
    Outline Clip(const Outline& outline, double Vec3::* axis, const double limit, const double side) {
        Outline kept;
        for (std::size_t i = 0; i < outline.count; ++i) {
            const Vec3 a = outline.points[i];
            const Vec3 b = outline.points[(i + 1) % outline.count];
            const double first = side * (a.*axis - limit);
            const double second = side * (b.*axis - limit);
            if (first >= 0.0) kept.points[kept.count++] = a;
            if ((first >= 0.0) != (second >= 0.0)) {
                const double part = first / (first - second);
                kept.points[kept.count++] = {std::lerp(a.x, b.x, part), a.y, std::lerp(a.z, b.z, part)};
            }
        }
        return kept;
    }
}

namespace ecosim {
    Color MixColors(const Color from, const Color to, const double part) {
        const auto channel = [part](const int a, const int b) {
            return static_cast<int>(std::lround(a + (b - a) * std::clamp(part, 0.0, 1.0)));
        };
        return {channel(from.red, to.red), channel(from.green, to.green), channel(from.blue, to.blue)};
    }

    double DecorNoise(const int index, const int salt) {
        std::uint32_t value = static_cast<std::uint32_t>(index) * 2654435761u + static_cast<std::uint32_t>(salt) * 40503u;
        value = (value ^ (value >> 15)) * 0x846CA68Bu;
        return (value ^ (value >> 16)) / 4294967296.0;
    }

    WaterLook WaterLookOf(const std::optional<Season> season) {
        const auto look = [](const Color farSea, const Color nearSea, const Color haze) {
            constexpr Color turquoise{96, 196, 190};
            return WaterLook{farSea, nearSea, haze,
                             {MixColors(nearSea, turquoise, 0.24), MixColors(nearSea, turquoise, 0.52),
                              MixColors(haze, {255, 255, 255}, 0.55)}};
        };
        const WaterLook fine = look({98, 160, 188}, {22, 66, 104}, {176, 212, 236});
        if (!season) return fine;
        switch (*season) {
            case Season::Spring: break;
            case Season::Summer: return look({80, 168, 190}, {14, 72, 112}, {188, 226, 244});
            case Season::Autumn: return look({140, 140, 158}, {38, 56, 90}, {238, 196, 152});
            case Season::Winter: return look({136, 160, 176}, {44, 66, 90}, {208, 218, 228});
        }
        return fine;
    }

    void AddShoreDisc(std::vector<Face>& faces, const CameraFrame& frame, const World& world, const Position land,
                      const std::size_t band, const double y, const double time,
                      const std::optional<std::array<double, 4>> bounds, const Color color, const FaceKind kind) {
        // Rayon moyen autour de la case et va-et-vient du bord, en cases, de la bande la plus large à l'écume.
        constexpr std::array<std::pair<double, double>, 3> sizes{{{1.8, 0.08}, {1.2, 0.06}, {0.76, 0.05}}};
        const int index = land.y * world.Width() + land.x;
        const int salt = 21 + static_cast<int>(band) * 10;
        const double phase = DecorNoise(index, salt) * 2.0 * std::numbers::pi;
        const double radius = sizes.at(band).first * (0.9 + 0.2 * DecorNoise(index, salt + 1))
                              + sizes.at(band).second * std::sin(time * 1.4 + phase);
        Outline disc;
        disc.count = 12;
        for (std::size_t i = 0; i < disc.count; ++i) {
            const double angle = static_cast<double>(i) * std::numbers::pi / 6.0;
            disc.points[i] = {land.x + 0.5 + radius * std::cos(angle), y, land.y + 0.5 + radius * std::sin(angle)};
        }
        if (bounds) {
            disc = Clip(disc, &Vec3::x, (*bounds)[0], 1.0);
            disc = Clip(disc, &Vec3::x, (*bounds)[1], -1.0);
            disc = Clip(disc, &Vec3::z, (*bounds)[2], 1.0);
            disc = Clip(disc, &Vec3::z, (*bounds)[3], -1.0);
        }
        std::array<ScreenPoint, 20> corners{};
        for (std::size_t i = 0; i < disc.count; ++i) {
            const auto point = frame.Project(disc.points[i]);
            if (!point) return;
            corners[i] = *point;
        }
        // En éventail : un polygone a MaxFacePoints sommets au plus.
        constexpr std::size_t most{MaxFacePoints - 1};
        for (std::size_t first = 1; first + 1 < disc.count; first += most - 1) {
            const std::size_t taken = std::min(most, disc.count - first);
            Face face{{}, taken + 1, color, kind, std::nullopt};
            face.points[0] = corners[0];
            for (std::size_t i = 0; i < taken; ++i) face.points[i + 1] = corners[first + i];
            faces.push_back(face);
        }
    }

    FaceTriangles Triangulate(const Face& face) {
        FaceTriangles result{};
        const std::size_t count = face.pointCount;
        if (count < 3) return result;
        const auto add = [&result](const std::size_t a, const std::size_t b, const std::size_t c) {
            result.corners[result.count++] = {static_cast<std::uint8_t>(a), static_cast<std::uint8_t>(b),
                                              static_cast<std::uint8_t>(c)};
        };
        // Produit vectoriel de (a, b) et (a, c) : son signe donne le sens du virage en a.
        const auto cross = [&face](const std::size_t a, const std::size_t b, const std::size_t c) {
            const ScreenPoint& p = face.points[a];
            const ScreenPoint& q = face.points[b];
            const ScreenPoint& r = face.points[c];
            return static_cast<std::int64_t>(q.x - p.x) * (r.y - p.y) - static_cast<std::int64_t>(q.y - p.y) * (r.x - p.x);
        };
        std::int64_t area = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const ScreenPoint& p = face.points[i];
            const ScreenPoint& q = face.points[(i + 1) % count];
            area += static_cast<std::int64_t>(p.x) * q.y - static_cast<std::int64_t>(q.x) * p.y;
        }
        const std::int64_t turn = area >= 0 ? 1 : -1;
        std::array<std::size_t, MaxFacePoints> rest{};
        std::iota(rest.begin(), rest.begin() + count, std::size_t{0});
        std::size_t left = count;
        while (left > 3) {
            bool clipped = false;
            for (std::size_t i = 0; i < left && !clipped; ++i) {
                const std::size_t before = rest[(i + left - 1) % left];
                const std::size_t tip = rest[i];
                const std::size_t after = rest[(i + 1) % left];
                // Une oreille est un sommet convexe dont le triangle ne contient aucun autre sommet.
                if (cross(before, tip, after) * turn <= 0) continue;
                bool empty = true;
                for (std::size_t j = 0; j < left && empty; ++j) {
                    const std::size_t other = rest[j];
                    if (other == before || other == tip || other == after) continue;
                    empty = !(cross(before, tip, other) * turn >= 0 && cross(tip, after, other) * turn >= 0
                              && cross(after, before, other) * turn >= 0);
                }
                if (!empty) continue;
                add(before, tip, after);
                std::copy(rest.begin() + static_cast<std::ptrdiff_t>(i) + 1, rest.begin() + left,
                          rest.begin() + static_cast<std::ptrdiff_t>(i));
                --left;
                clipped = true;
            }
            if (!clipped) {
                // Contour aplati ou croisé : on le couvre au mieux, en éventail.
                for (std::size_t i = 1; i + 1 < left; ++i) add(rest[0], rest[i], rest[i + 1]);
                return result;
            }
        }
        add(rest[0], rest[1], rest[2]);
        return result;
    }

    // En dessous de 5, la case est considérée comme rase.
    int GrassTuftCount(const int vegetation) {
        if (vegetation < 5) return 0;
        return std::min(MaxGrassTufts, 1 + vegetation / 22);
    }

    double GrassHeight(const int vegetation) {
        if (vegetation < 5) return 0.0;
        const double ratio = std::min(1.0, static_cast<double>(vegetation) / Cell::MaxVegetation);
        return 0.04 + ratio * (MaxGrassHeight - 0.04);
    }

    /// @brief Les tampons que SceneBuilder garde d'une image à l'autre, et les étapes qui les remplissent.
    ///
    /// Build enchaîne les étapes dans cet ordre : ArrangeCells, ModelAnimals, AssignPlaces, FillObjects, ProjectFlat ou ProjectRelief, puis GatherFaces. Chacune partage son travail entre les threads par paquets, et son résultat ne dépend pas de leur nombre.
    struct SceneBuilder::State {
        /// @brief Vrai si aucune case n'a de relief : le sol forme alors un seul groupe.
        bool flat{true};
        /// @brief Les cases dans l'ordre de dessin.
        std::vector<Position> order;
        /// @brief Pour chaque case (rangée ligne par ligne), le groupe où elle est dessinée.
        std::vector<std::size_t> groupOf;
        /// @brief Les objets de chaque groupe : ce que portent ses cases, puis ses animaux.
        std::vector<std::vector<Object>> content;
        /// @brief Les animaux modélisés, en attendant leur place dans un groupe ; ils échangent leur mémoire avec cette place.
        std::vector<Object> made;
        /// @brief Le groupe de chaque animal.
        std::vector<std::size_t> animalGroup;
        /// @brief Le nombre d'objets que porte chaque case, dans l'ordre des cases.
        std::vector<std::uint8_t> carried;
        /// @brief La place du premier objet de chaque case dans son groupe.
        std::vector<std::size_t> placeOf;
        /// @brief Le nombre d'objets de chaque groupe.
        std::vector<std::size_t> groupSize;
        /// @brief La place de chaque animal dans son groupe.
        std::vector<std::size_t> slotOf;
        /// @brief Le rang des objets d'un sol plat, du plus loin au plus proche.
        std::vector<std::size_t> ranked;
        /// @brief Les polygones produits par chaque paquet de travail.
        std::vector<std::vector<Face>> parts;
        /// @brief Les polygones de la dernière scène.
        std::vector<Face> faces;

        /// @brief Le groupe où est dessinée la case de ce rang : le seul groupe d'un sol plat, ou le sien avec du relief.
        /// @param rank Rang de la case dans l'ordre de dessin.
        [[nodiscard]] std::size_t GroupOfRank(const std::size_t rank) const { return flat ? std::size_t{0} : rank; }

        /// @brief Liste les cases, les range du plus loin au plus proche quand il y a du relief, et prépare les groupes.
        void ArrangeCells(const SceneInputs& in);
        /// @brief Modélise chaque animal en blocs et cherche son groupe : un animal ne dépend d'aucun autre.
        void ModelAnimals(const SceneInputs& in);
        /// @brief Donne à chaque objet sa place dans son groupe, avant de l'écrire, et dimensionne les groupes.
        void AssignPlaces(const SceneInputs& in);
        /// @brief Crée les touffes d'herbe et les rochers de chaque case, puis installe les animaux à leur place.
        void FillObjects(const SceneInputs& in);
        /// @brief Produit les polygones d'un sol plat : d'abord tous les sols, puis tous les volumes du plus loin au plus proche.
        void ProjectFlat(const SceneInputs& in);
        /// @brief Produit les polygones d'un sol en relief : chaque case, puis ce qu'elle porte, les groupes étant indépendants.
        void ProjectRelief(const SceneInputs& in);
        /// @brief Recopie les listes des paquets, l'une après l'autre dans l'ordre des paquets, dans la liste finale.
        void GatherFaces(const SceneInputs& in);
    };

    void SceneBuilder::State::ArrangeCells(const SceneInputs& in) {
        const World& world = in.world;
        order.clear();
        order.reserve(static_cast<std::size_t>(world.Width()) * static_cast<std::size_t>(world.Height()));
        flat = true;
        for (int z = 0; z < world.Height(); ++z) {
            for (int x = 0; x < world.Width(); ++x) {
                order.push_back({x, z});
                flat = flat && world.At(order.back()).Elevation() == 0;
            }
        }
        // Avec du relief, les cases sont rangées de la plus lointaine à la plus proche. Cet écart en
        // colonnes plus lignes garantit qu'une case n'en cache jamais une qui est dessinée après elle.
        if (!flat) {
            StableSortInPackets(in.workers, order, [&in](const Position a, const Position b) {
                return GridDistance(in.context, a) > GridDistance(in.context, b);
            });
        }
        // Un groupe réunit des sols dessinés ensemble, puis ce qu'ils portent. Un sol plat ne cache
        // jamais un volume : il forme un seul groupe. Avec du relief, chaque case a le sien.
        groupOf.assign(order.size(), 0);
        if (!flat) {
            for (std::size_t rank = 0; rank < order.size(); ++rank) groupOf[IndexOf(world, order[rank])] = rank;
        }
        content.resize(flat ? 1 : order.size());
    }

    void SceneBuilder::State::ModelAnimals(const SceneInputs& in) {
        const World& world = in.world;
        made.resize(in.animals.size());
        animalGroup.assign(in.animals.size(), 0);
        RunInPackets(in.workers, in.animals.size(), [&](const std::size_t first, const std::size_t last) {
            for (std::size_t i = first; i < last; ++i) {
                const AnimalSnapshot& animal = in.animals[i];
                Object& object = made[i];
                const Point point = PathPoint(animal.path, in.progress);
                const double ground = GroundUnder(world, animal.path, in.progress);
                AnimalModel(object.boxes, animal.kind, animal.sex, animal.age, point.x, point.y,
                            PathHeading(animal.path, in.progress), SizeScale(animal.genes), animal.sick);
                for (Box& box : object.boxes) {
                    box.bottom += ground;
                    box.top += ground;
                }
                // L'animal est dessiné avec la plus proche des cases qu'il recouvre sans qu'elle le domine :
                // le sol voisin ne le recouvre pas, mais une hauteur placée devant lui le cache.
                std::size_t group = 0;
                if (!flat && world.IsInside(CellAt(point))) {
                    const int level = world.At(CellAt(point)).Elevation();
                    for (const double dx : {-BodyReach, 0.0, BodyReach}) {
                        for (const double dz : {-BodyReach, 0.0, BodyReach}) {
                            const Position under = CellAt({point.x + dx, point.y + dz});
                            if (!world.IsInside(under) || world.At(under).Elevation() > level) continue;
                            group = std::max(group, groupOf[IndexOf(world, under)]);
                        }
                    }
                }
                animalGroup[i] = group;
                object.distance = SquaredDistance(in.context.eye, {point.x, ground + 0.15, point.y});
                object.tuft.reset();
            }
        });
    }

    void SceneBuilder::State::AssignPlaces(const SceneInputs& in) {
        // La place de chaque objet dans son groupe : d'abord ce que portent les cases, dans l'ordre des
        // cases, puis les animaux, dans l'ordre de la liste. Chacun a sa place avant d'être écrit : les
        // threads n'écrivent jamais au même endroit, et le résultat ne dépend pas de leur nombre.
        carried.resize(order.size());
        RunInPackets(in.workers, order.size(), [&](const std::size_t first, const std::size_t last) {
            for (std::size_t rank = first; rank < last; ++rank) {
                carried[rank] = static_cast<std::uint8_t>(CarriedBy(in.world.At(order[rank])));
            }
        });
        placeOf.resize(order.size());
        groupSize.assign(content.size(), 0);
        for (std::size_t rank = 0; rank < order.size(); ++rank) {
            placeOf[rank] = groupSize[GroupOfRank(rank)];
            groupSize[GroupOfRank(rank)] += carried[rank];
        }
        slotOf.resize(in.animals.size());
        for (std::size_t i = 0; i < in.animals.size(); ++i) slotOf[i] = groupSize[animalGroup[i]]++;
        if (flat) {
            content[0].resize(groupSize[0]);
        } else {
            RunInPackets(in.workers, content.size(), [&](const std::size_t first, const std::size_t last) {
                for (std::size_t group = first; group < last; ++group) content[group].resize(groupSize[group]);
            });
        }
    }

    void SceneBuilder::State::FillObjects(const SceneInputs& in) {
        const World& world = in.world;
        // Les touffes d'herbe et les rochers, case par case. Chaque place garde la mémoire de ses blocs
        // d'une image à l'autre.
        RunInPackets(in.workers, order.size(), [&](const std::size_t first, const std::size_t last) {
            for (std::size_t rank = first; rank < last; ++rank) {
                const Position position = order[rank];
                const Cell& cell = world.At(position);
                Object* slots = content[GroupOfRank(rank)].data() + placeOf[rank];
                const double ground = TopOf(world, position);
                if (cell.Ground() == Terrain::Prairie) {
                    if (cell.Zone() == Biome::Forest) {
                        AddTree(in.context, slots[0], position.x, position.y, ground, in.season,
                                cell.IsBurning() || cell.IsScorched());
                    } else {
                        AddGrass(in.context, slots, position.x, position.y, cell.Vegetation(), ground, in.season,
                                 cell.Zone());
                    }
                }
                if (cell.Ground() == Terrain::Obstacle) {
                    // La roche d'un sommet est nue ; au-dessus de SnowLevel, une calotte de neige la coiffe.
                    const bool snowy = cell.Elevation() >= SnowLevel;
                    const double top = ground + (snowy ? 0.42 : 0.55);
                    const Box rock{position.x + 0.5, position.y + 0.5, 0.4, 0.4, ground, top, 0.0,
                                   SummitTint({132, 132, 126}, std::min(cell.Elevation(), SnowLevel - 1)),
                                   FaceKind::Obstacle, std::nullopt};
                    slots[0].distance = SquaredDistance(in.context.eye, {rock.x, ground + 0.27, rock.z});
                    slots[0].boxes.assign(1, rock);
                    if (snowy) {
                        Box cap = rock;
                        cap.bottom = top;
                        cap.top = ground + 0.62;
                        cap.color = {238, 242, 250};
                        slots[0].boxes.push_back(cap);
                    }
                    slots[0].tuft.reset();
                }
            }
        });
        // Les animaux prennent leur place et lui laissent leur mémoire pour l'image suivante.
        RunInPackets(in.workers, in.animals.size(), [&](const std::size_t first, const std::size_t last) {
            for (std::size_t i = first; i < last; ++i) std::swap(content[animalGroup[i]][slotOf[i]], made[i]);
        });
    }

    void SceneBuilder::State::ProjectFlat(const SceneInputs& in) {
        // Chaque paquet remplit sa propre liste, puis les listes sont recopiées l'une après l'autre dans
        // l'ordre des paquets : le résultat est celui d'un seul thread.
        std::vector<Object>& objects = content[0];
        const PacketPlan groundPlan = PlanPackets(in.workers, order.size());
        const PacketPlan objectPlan = PlanPackets(in.workers, objects.size());
        const std::size_t groundParts = groundPlan.count;
        parts.resize(groundParts + objectPlan.count);
        RunInPackets(in.workers, order.size(), [&](const std::size_t first, const std::size_t last) {
            std::vector<Face>& out = parts[first / groundPlan.size];
            out.clear();
            out.reserve(last - first + 2);
            const Context local = in.context.Into(out);
            for (std::size_t rank = first; rank < last; ++rank) AddGround(local, in.world, order[rank], in.selected, in.season, in.time);
        });
        // Algorithme du peintre : les volumes proches recouvrent les volumes lointains.
        ranked.resize(objects.size());
        std::iota(ranked.begin(), ranked.end(), std::size_t{0});
        StableSortInPackets(in.workers, ranked, [&objects](const std::size_t a, const std::size_t b) {
            return objects[a].distance > objects[b].distance;
        });
        RunInPackets(in.workers, objects.size(), [&](const std::size_t first, const std::size_t last) {
            std::vector<Face>& out = parts[groundParts + first / objectPlan.size];
            out.clear();
            out.reserve((last - first) * 3);
            const Context local = in.context.Into(out);
            for (std::size_t k = first; k < last; ++k) AddObject(local, objects[ranked[k]]);
        });
    }

    void SceneBuilder::State::ProjectRelief(const SceneInputs& in) {
        const PacketPlan plan = PlanPackets(in.workers, content.size());
        parts.resize(plan.count);
        RunInPackets(in.workers, content.size(), [&](const std::size_t first, const std::size_t last) {
            std::vector<Face>& out = parts[first / plan.size];
            out.clear();
            out.reserve((last - first) * 8);
            const Context local = in.context.Into(out);
            // Rang des objets d'un groupe, du plus loin au plus proche : trier des rangs évite de déplacer les objets.
            std::vector<std::size_t> inGroup;
            for (std::size_t group = first; group < last; ++group) {
                AddGround(local, in.world, order[group], in.selected, in.season, in.time);
                std::vector<Object>& objects = content[group];
                inGroup.resize(objects.size());
                std::iota(inGroup.begin(), inGroup.end(), std::size_t{0});
                std::stable_sort(inGroup.begin(), inGroup.end(), [&objects](const std::size_t a, const std::size_t b) {
                    return objects[a].distance > objects[b].distance;
                });
                for (const std::size_t rank : inGroup) AddObject(local, objects[rank]);
            }
        });
    }

    void SceneBuilder::State::GatherFaces(const SceneInputs& in) {
        // La liste finale garde sa mémoire d'une image à l'autre : seule la fin change de taille.
        std::vector<std::size_t> starts(parts.size());
        std::size_t total = 0;
        for (std::size_t part = 0; part < parts.size(); ++part) {
            starts[part] = total;
            total += parts[part].size();
        }
        if (faces.capacity() < total) {
            std::vector<Face>{}.swap(faces);
            faces.reserve(total + total / 8);
        }
        faces.resize(total);
        const auto copy = [&](const std::size_t first, const std::size_t last) {
            for (std::size_t part = first; part < last; ++part) {
                std::copy(parts[part].begin(), parts[part].end(), faces.begin() + static_cast<std::ptrdiff_t>(starts[part]));
            }
        };
        if (in.workers && parts.size() > 1) {
            in.workers->Run(parts.size(), 1, copy);
        } else {
            copy(0, parts.size());
        }
    }

    SceneBuilder::SceneBuilder() : state{std::make_unique<State>()} {}

    SceneBuilder::~SceneBuilder() = default;

    std::vector<Face> SceneBuilder::TakeFaces() { return std::move(state->faces); }

    const std::vector<Face>& SceneBuilder::Build(const World& world, const std::span<const AnimalSnapshot> animals,
                                                 const double progress, const OrbitCamera& camera,
                                                 const Viewport viewport, const std::optional<Position> selected,
                                                 WorkerPool* workers, const std::optional<Season> season,
                                                 const double time) {
        State& s = *state;
        const Context context{camera, camera.Frame(viewport), camera.Position3d(), s.faces, std::cos(camera.Yaw()),
                              -std::sin(camera.Yaw())};
        const SceneInputs in{world, animals, progress, selected, workers, season, time, context};
        s.ArrangeCells(in);
        s.ModelAnimals(in);
        s.AssignPlaces(in);
        s.FillObjects(in);
        if (s.flat) s.ProjectFlat(in);
        else s.ProjectRelief(in);
        s.GatherFaces(in);
        return s.faces;
    }

    std::vector<Face> BuildScene(const World& world, const std::span<const AnimalSnapshot> animals,
                                 const double progress, const OrbitCamera& camera,
                                 const Viewport viewport, const std::optional<Position> selected,
                                 WorkerPool* workers, const std::optional<Season> season, const double time) {
        SceneBuilder builder;
        builder.Build(world, animals, progress, camera, viewport, selected, workers, season, time);
        return builder.TakeFaces();
    }
}
