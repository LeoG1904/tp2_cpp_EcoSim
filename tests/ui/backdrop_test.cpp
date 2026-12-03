#include <catch2/catch_all.hpp>

import std;
import ecosim.backdrop;

using namespace ecosim;

namespace {
    constexpr Viewport Screen{1280, 720};
    /// Une carte qui n'est pas une île.
    const World Plain{42, 26};

    std::size_t CountOf(const std::vector<Face>& faces, const FaceKind kind) {
        return static_cast<std::size_t>(std::ranges::count(faces, kind, &Face::kind));
    }

    /// Les polygones d'une nature, réduits à leurs sommets et à leur couleur, pour les comparer.
    std::vector<std::array<int, 17>> ShapesOf(const std::vector<Face>& faces, const FaceKind kind) {
        std::vector<std::array<int, 17>> shapes;
        for (const Face& face : faces) {
            if (face.kind != kind) continue;
            std::array<int, 17> shape{face.color.red, face.color.green, face.color.blue};
            for (std::size_t i = 0; i < face.pointCount; ++i) {
                shape[3 + 2 * i] = face.points[i].x;
                shape[4 + 2 * i] = face.points[i].y;
            }
            shapes.push_back(shape);
        }
        return shapes;
    }
}

TEST_CASE("Le decor couvre toute l'image, le ciel au-dessus de l'horizon et la mer en dessous", "[backdrop]") {
    OrbitCamera camera{42, 26};
    camera.Rotate(0.4, -1.0);
    const int horizon = HorizonLine(camera, 42, 26, Screen);
    REQUIRE(horizon > 0);
    REQUIRE(horizon <= static_cast<int>(std::lround(Screen.height * LowestHorizon)));

    const std::vector<Face> faces = BuildBackdrop(camera, Plain, Screen, 0.0);
    std::vector<int> covered(Screen.height, 0);
    for (const Face& face : faces) {
        if (face.kind != FaceKind::Sky && face.kind != FaceKind::Sea) continue;
        REQUIRE(face.points[0].x == 0);
        REQUIRE(face.points[1].x == Screen.width);
        for (int y = face.points[0].y; y < face.points[2].y; ++y) {
            ++covered[y];
            REQUIRE((face.kind == FaceKind::Sky) == (y < horizon));
        }
    }
    // Chaque ligne de pixels est peinte une fois : ni trou ni recouvrement.
    REQUIRE(std::ranges::all_of(covered, [](const int count) { return count == 1; }));
}

TEST_CASE("L'horizon reste derriere la carte quel que soit le point de vue", "[backdrop]") {
    OrbitCamera camera{42, 26};
    for (int turn = 0; turn < 8; ++turn) {
        for (const double pitch : {-2.0, 0.0, 2.0}) {
            OrbitCamera view = camera;
            view.Rotate(turn * 0.8, pitch);
            const int horizon = HorizonLine(view, 42, 26, Screen);
            for (const Vec3 corner : {Vec3{0.0, 0.0, 0.0}, Vec3{42.0, 0.0, 0.0}, Vec3{0.0, 0.0, 26.0}, Vec3{42.0, 0.0, 26.0}}) {
                const auto point = view.Project(corner, Screen);
                REQUIRE(point);
                REQUIRE(point->y > horizon);
            }
        }
    }
}

TEST_CASE("Vue de pres du dessus, il n'y a pas de ciel, seulement la mer", "[backdrop]") {
    OrbitCamera camera{42, 26};
    camera.Rotate(0.0, 2.0);
    camera.Zoom(20);
    const std::vector<Face> faces = BuildBackdrop(camera, Plain, Screen, 0.0);
    REQUIRE(CountOf(faces, FaceKind::Sky) == 0);
    REQUIRE(CountOf(faces, FaceKind::Cloud) == 0);
    REQUIRE(CountOf(faces, FaceKind::Sun) == 0);
    REQUIRE(CountOf(faces, FaceKind::Sea) > 0);
}

TEST_CASE("Une camera basse voit le ciel, des nuages, des vagues et l'ile", "[backdrop]") {
    OrbitCamera camera{42, 26};
    camera.Rotate(0.0, -2.0);
    const std::vector<Face> faces = BuildBackdrop(camera, Plain, Screen, 0.0);
    REQUIRE(CountOf(faces, FaceKind::Sky) > 0);
    REQUIRE(CountOf(faces, FaceKind::Cloud) > 0);
    REQUIRE(CountOf(faces, FaceKind::Wave) > 0);
    REQUIRE(CountOf(faces, FaceKind::Shore) > 0);
    // Le soleil se voit en tournant : face à lui, pas dos à lui.
    OrbitCamera facing = camera;
    facing.Rotate(0.46, 0.0);
    OrbitCamera away = camera;
    away.Rotate(0.46 + std::numbers::pi, 0.0);
    REQUIRE(CountOf(BuildBackdrop(facing, Plain, Screen, 0.0), FaceKind::Sun) > 0);
    REQUIRE(CountOf(BuildBackdrop(away, Plain, Screen, 0.0), FaceKind::Sun) == 0);
}

TEST_CASE("Avec le temps les nuages derivent et l'eau bouge, le ciel ne change pas", "[backdrop]") {
    OrbitCamera camera{42, 26};
    camera.Rotate(0.0, -2.0);
    const auto first = BuildBackdrop(camera, Plain, Screen, 3.0);
    const auto again = BuildBackdrop(camera, Plain, Screen, 3.0);
    const auto later = BuildBackdrop(camera, Plain, Screen, 8.0);
    for (const FaceKind kind : {FaceKind::Sky, FaceKind::Cloud, FaceKind::Wave, FaceKind::Shore}) {
        REQUIRE(ShapesOf(first, kind) == ShapesOf(again, kind));
    }
    REQUIRE(ShapesOf(first, FaceKind::Sky) == ShapesOf(later, FaceKind::Sky));
    REQUIRE(ShapesOf(first, FaceKind::Cloud) != ShapesOf(later, FaceKind::Cloud));
    REQUIRE(ShapesOf(first, FaceKind::Wave) != ShapesOf(later, FaceKind::Wave));
}

TEST_CASE("Chaque saison a ses couleurs, et la forme du decor reste la meme", "[backdrop]") {
    OrbitCamera camera{42, 26};
    camera.Rotate(0.0, -2.0);
    std::set<std::vector<std::array<int, 17>>> skies;
    const std::size_t count = BuildBackdrop(camera, Plain, Screen, 0.0).size();
    for (const Season season : Seasons) {
        const auto faces = BuildBackdrop(camera, Plain, Screen, 0.0, season);
        REQUIRE(faces.size() == count);
        skies.insert(ShapesOf(faces, FaceKind::Sky));
    }
    REQUIRE(skies.size() == Seasons.size());
}

TEST_CASE("Le socle suit la carte, le reste du decor ne grossit pas avec elle", "[backdrop]") {
    REQUIRE(SeaDepth(10, 10) < SeaDepth(100, 60));
    REQUIRE(SeaDepth(100000, 10) == SeaDepth(1000, 10));
    OrbitCamera small{42, 26};
    OrbitCamera large{1000, 1000};
    const auto few = BuildBackdrop(small, Plain, Screen, 0.0);
    const auto many = BuildBackdrop(large, World{1000, 1000}, Screen, 0.0);
    // Dégradés, soleil, nuages et vagues : au plus quelque 1 500 polygones.
    const auto apartFromShore = [](const std::vector<Face>& faces) {
        return faces.size() - CountOf(faces, FaceKind::Shore);
    };
    REQUIRE(apartFromShore(few) < 1500);
    REQUIRE(apartFromShore(many) < 1500);
    // Sur un côté d'un millier de cases, le socle reste de quelques polygones par case de bord.
    REQUIRE(CountOf(many, FaceKind::Shore) < 20000);
}
