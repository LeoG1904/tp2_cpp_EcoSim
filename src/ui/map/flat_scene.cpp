/**
 * @file
 * @brief Construction des disques et des traits des animaux en 2D.
 */
module ecosim.flat_scene;

import std;
import ecosim.animation;

namespace {
    /// @brief Rayon, en pixels, à partir duquel les détails d'un animal sont dessinés.
    constexpr double SmallestDetailedRadius{3.0};

    /// @brief Nombre d'animaux à partir duquel les workers aident : en dessous, réveiller des threads coûte plus que les formes.
    ///
    /// Une forme se calcule en environ 50 ns : jusqu'à quelques milliers d'animaux, un seul thread a fini avant que les workers soient réveillés.
    constexpr std::size_t MinAnimalsForWorkers{8192};

    /// @brief Un point de l'écran, en pixels.
    struct IntPoint {
        /// @brief Abscisse.
        int x;
        /// @brief Ordonnée.
        int y;
    };

    /// @brief Place des disques et des traits par rapport à un animal, en unités de son rayon.
    struct AnimalBrush {
        /// @brief Liste de formes à compléter.
        std::vector<ecosim::FlatShape>& shapes;
        /// @brief Centre de l'animal, en pixels.
        double x;
        /// @brief Centre de l'animal, en pixels.
        double y;
        /// @brief Rayon du corps, en pixels.
        double radius;
        /// @brief Direction de la marche, en radians.
        double heading;

        /// @brief Le point situé en avant du centre et sur le côté.
        IntPoint At(const double forward, const double side) const {
            return {static_cast<int>(std::lround(x + (std::cos(heading) * forward - std::sin(heading) * side) * radius)),
                    static_cast<int>(std::lround(y + (std::sin(heading) * forward + std::cos(heading) * side) * radius))};
        }

        /// @brief Ajoute un disque.
        void Disc(const double forward, const double side, const double size, const ecosim::Color color) const {
            const IntPoint center = At(forward, side);
            const int half = std::max(1, static_cast<int>(std::lround(size * radius)));
            shapes.push_back({ecosim::ShapeKind::Disc, center.x, center.y, 0, 0, half, color});
        }

        /// @brief Ajoute un trait épais aux bouts ronds, dont l'épaisseur suit la taille de l'animal.
        void Stroke(const double width, const ecosim::Color color, const IntPoint from, const IntPoint to) const {
            const int thickness = std::max(1, static_cast<int>(std::lround(width * radius)));
            shapes.push_back({ecosim::ShapeKind::Stroke, from.x, from.y, to.x, to.y, thickness, color});
        }
    };

    /// @brief Les détails des jeunes : taches du faon, oreilles courtes du lapereau et du louveteau.
    void AddYoungDetails(const AnimalBrush& brush, const ecosim::AnimalKind kind, const ecosim::SexLook& look) {
        if (kind == ecosim::AnimalKind::Deer) {
            brush.Disc(-0.45, -0.4, 0.2, look.accent);
            brush.Disc(-0.5, 0.35, 0.2, look.accent);
            brush.Disc(0.05, 0.0, 0.2, look.accent);
        } else if (kind == ecosim::AnimalKind::Rabbit) {
            for (const double side : {-1.0, 1.0}) {
                brush.Stroke(0.5, look.accent, brush.At(0.75, side * 0.45), brush.At(0.35, side * 0.95));
            }
        } else if (kind == ecosim::AnimalKind::Wolf) {
            brush.Disc(0.7, -0.75, 0.33, look.accent);
            brush.Disc(0.7, 0.75, 0.33, look.accent);
        }
    }

    /// @brief L'aspect d'un animal : celui de son sexe et de son âge, le corps verdi s'il est malade.
    ecosim::SexLook LookFor(const ecosim::AnimalSnapshot& animal) {
        ecosim::SexLook look = ecosim::LookOf(animal.kind, animal.sex, animal.age);
        if (animal.sick) look.body = ecosim::SickTint(look.body);
        return look;
    }

    /// @brief Ajoute les formes d'un animal : corps, tête et, s'il est assez grand, les détails de son âge ou de son sexe.
    void AddAnimal(const AnimalBrush& brush, const ecosim::AnimalSnapshot& animal) {
        const ecosim::AnimalKind kind = animal.kind;
        const ecosim::Sex sex = animal.sex;
        const int age = animal.age;
        const ecosim::SexLook look = LookFor(animal);
        const bool young = ecosim::IsYoung(age);
        const bool male = sex == ecosim::Sex::Male;
        const bool detailed = brush.radius >= SmallestDetailedRadius;
        const ecosim::Color headColor{look.body.red * 7 / 10, look.body.green * 7 / 10, look.body.blue * 7 / 10};
        // La queue passe sous le corps.
        if (detailed && kind == ecosim::AnimalKind::Fox) {
            // La queue d'un renardeau est courte.
            brush.Stroke(0.55, look.body, brush.At(-0.7, 0.0), brush.At(young ? -1.3 : -1.75, 0.0));
            if (male && !young) brush.Disc(-1.8, 0.0, 0.34, look.accent);
        }
        brush.Disc(0.0, 0.0, 1.0, look.body);
        if (detailed && kind == ecosim::AnimalKind::Wolf && male && !young) brush.Disc(0.45, 0.0, 0.8, look.accent);
        // Un jeune a la tête grosse pour son corps.
        brush.Disc(0.85, 0.0, young ? 0.72 : 0.55, headColor);
        if (!detailed) return;
        if (young) {
            AddYoungDetails(brush, kind, look);
            return;
        }

        if (kind == ecosim::AnimalKind::Wolf && !male) brush.Disc(1.25, 0.0, 0.3, look.accent);
        if (kind == ecosim::AnimalKind::Rabbit) {
            // Deux longues oreilles couchées vers l'arrière.
            for (const double side : {-1.0, 1.0}) {
                brush.Stroke(0.42, look.accent, brush.At(0.65, side * 0.35), brush.At(-1.05, side * 0.95));
            }
        }
        if (kind == ecosim::AnimalKind::Deer && male) {
            // Des bois à deux pointes de chaque côté de la tête.
            for (const double side : {-1.0, 1.0}) {
                brush.Stroke(0.24, look.accent, brush.At(0.9, side * 0.3), brush.At(1.45, side * 1.15));
                brush.Stroke(0.24, look.accent, brush.At(1.15, side * 0.7), brush.At(1.85, side * 0.6));
            }
        }
    }
}

namespace ecosim {
    std::vector<FlatShape> BuildFlatShapes(const std::span<const AnimalSnapshot> animals, const double progress,
                                           const FlatView& view, const Viewport screen, WorkerPool* pool) {
        WorkerPool* const workers = animals.size() >= MinAnimalsForWorkers ? pool : nullptr;
        // Chaque animal est dessiné là où il se trouve. L'ordre des espèces garde les chasseurs au-dessus.
        const double cellSize = view.CellSize();
        const std::vector<SpeciesInfo>& catalog = SpeciesCatalog();
        // Chaque paquet d'animaux range ses formes à part, espèce par espèce ; elles sont réunies ensuite
        // dans l'ordre : le résultat est celui d'un seul thread.
        const PacketPlan plan = PlanPackets(workers, animals.size());
        std::vector<std::vector<std::vector<FlatShape>>> parts(plan.count,
                                                               std::vector<std::vector<FlatShape>>(catalog.size()));
        RunInPackets(workers, animals.size(), [&](const std::size_t first, const std::size_t last) {
            std::vector<std::vector<FlatShape>>& mine = parts[first / plan.size];
            for (std::size_t i = first; i < last; ++i) {
                const AnimalSnapshot& animal = animals[i];
                const auto species = std::ranges::find(catalog, animal.kind, &SpeciesInfo::kind);
                if (species == catalog.end()) continue;
                std::vector<FlatShape>& shapes = mine[static_cast<std::size_t>(species - catalog.begin())];
                const Point point = PathPoint(animal.path, progress);
                const double x = view.ScreenX(point.x);
                const double y = view.ScreenY(point.y);
                if (x < -cellSize || y < -cellSize || x > screen.width + cellSize || y > screen.height + cellSize) {
                    continue;
                }
                // Le disque d'un adulte a la taille du corps utilisée par les collisions.
                const double radius = cellSize * species->bodyRadius * (IsYoung(animal.age) ? YoungScale : 1.0)
                                    * SizeScale(animal.genes);
                // Vu de très loin, un animal reste un point de deux pixels.
                if (radius < 1.5) {
                    shapes.push_back({ShapeKind::Dot, static_cast<int>(x), static_cast<int>(y), 0, 0, 2,
                                      LookFor(animal).body});
                    continue;
                }
                AddAnimal({shapes, x, y, radius, PathHeading(animal.path, progress)}, animal);
            }
        });
        std::size_t total = 0;
        for (const auto& packet : parts) {
            for (const std::vector<FlatShape>& species : packet) total += species.size();
        }
        std::vector<FlatShape> shapes;
        shapes.reserve(total);
        for (std::size_t species = 0; species < catalog.size(); ++species) {
            for (const auto& packet : parts) shapes.insert(shapes.end(), packet[species].begin(), packet[species].end());
        }
        return shapes;
    }
}
