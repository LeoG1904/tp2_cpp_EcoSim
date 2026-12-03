/**
 * @file
 * @brief Calculs de projection et de sélection en 3D.
 */
module ecosim.camera;

import std;

namespace {
    /// @brief Champ de vision vertical, en radians (environ 45 degrés).
    constexpr double FieldOfView{0.78};
    /// @brief Profondeur minimale : un point plus proche n'est pas projeté.
    constexpr double NearPlane{0.2};

    /// @brief Différence de deux vecteurs.
    ecosim::Vec3 Minus(const ecosim::Vec3 a, const ecosim::Vec3 b) {
        return {a.x - b.x, a.y - b.y, a.z - b.z};
    }

    /// @brief Produit scalaire.
    double Dot(const ecosim::Vec3 a, const ecosim::Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

    /// @brief Produit vectoriel.
    ecosim::Vec3 Cross(const ecosim::Vec3 a, const ecosim::Vec3 b) {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }

    /// @brief Le même vecteur ramené à la longueur 1.
    ecosim::Vec3 Normalize(const ecosim::Vec3 v) {
        const double length = std::sqrt(Dot(v, v));
        return {v.x / length, v.y / length, v.z / length};
    }
}

namespace ecosim {
    OrbitCamera::OrbitCamera(const int mapWidth, const int mapHeight)
        : mapWidth{mapWidth}, mapHeight{mapHeight} {
        Reset();
    }

    void OrbitCamera::Reset() {
        yaw = 0.0;
        pitch = 0.95;
        distance = std::max(mapWidth, mapHeight) * 0.96;
    }

    void OrbitCamera::Rotate(const double yawDelta, const double pitchDelta) {
        yaw = std::remainder(yaw + yawDelta, 2.0 * std::numbers::pi);
        pitch = std::clamp(pitch + pitchDelta, MinPitch, MaxPitch);
    }

    void OrbitCamera::Zoom(const int notches) {
        const double size = std::max(mapWidth, mapHeight);
        distance = std::clamp(distance * std::pow(0.88, notches), std::max(4.0, size * 0.2), size * 2.5);
    }

    double OrbitCamera::Yaw() const noexcept { return yaw; }
    double OrbitCamera::Pitch() const noexcept { return pitch; }
    double OrbitCamera::Distance() const noexcept { return distance; }

    Vec3 OrbitCamera::Position3d() const {
        const double flat = distance * std::cos(pitch);
        // Zoomée à fond et penchée, la caméra reste au-dessus des plus hauts sommets.
        const double height = std::max(distance * std::sin(pitch), HeightOfLevel(Cell::MaxElevation) + 0.4);
        return {mapWidth / 2.0 + flat * std::sin(yaw), height,
                mapHeight / 2.0 + flat * std::cos(yaw)};
    }

    OrbitCamera::Basis OrbitCamera::Axes() const {
        const Vec3 target{mapWidth / 2.0, 0.0, mapHeight / 2.0};
        const Vec3 forward = Normalize(Minus(target, Position3d()));
        const Vec3 right = Normalize(Cross(forward, {0.0, 1.0, 0.0}));
        return {forward, right, Cross(right, forward)};
    }

    double OrbitCamera::FocalLength(const Viewport viewport) {
        return viewport.height / 2.0 / std::tan(FieldOfView / 2.0);
    }

    CameraFrame::CameraFrame(const Vec3 eye, const Vec3 forward, const Vec3 right, const Vec3 up,
                             const double focal, const Viewport viewport)
        : eye{eye}, forward{forward}, right{right}, up{up}, focal{focal}, viewport{viewport} {}

    std::optional<ScreenPoint> CameraFrame::Project(const Vec3 point) const {
        const Vec3 relative = Minus(point, eye);
        const double depth = Dot(relative, forward);
        if (depth < NearPlane) return std::nullopt;
        const double scale = focal / depth;
        return ScreenPoint{
            static_cast<int>(std::lround(viewport.width / 2.0 + Dot(relative, right) * scale)),
            static_cast<int>(std::lround(viewport.height / 2.0 - Dot(relative, up) * scale))};
    }

    CameraFrame OrbitCamera::Frame(const Viewport viewport) const {
        const Basis axes = Axes();
        return {Position3d(), axes.forward, axes.right, axes.up, FocalLength(viewport), viewport};
    }

    std::optional<ScreenPoint> OrbitCamera::Project(const Vec3 point, const Viewport viewport) const {
        return Frame(viewport).Project(point);
    }

    std::optional<Position> OrbitCamera::PickCell(const ScreenPoint screen, const Viewport viewport,
                                                  const World* world) const {
        // Rayon partant de la caméra, qui descend de palier en palier jusqu'au sol.
        const Basis axes = Axes();
        const double focal = FocalLength(viewport);
        const double across = (screen.x - viewport.width / 2.0) / focal;
        const double above = (viewport.height / 2.0 - screen.y) / focal;
        const Vec3 ray{axes.forward.x + axes.right.x * across + axes.up.x * above,
                       axes.forward.y + axes.right.y * across + axes.up.y * above,
                       axes.forward.z + axes.right.z * across + axes.up.z * above};
        if (ray.y >= 0.0) return std::nullopt;
        const Vec3 eye = Position3d();
        const int highest = static_cast<int>(std::lround(HeightOfLevel(Cell::MaxElevation) / LevelHeight));
        for (int step = world ? highest : 0; step >= 0; --step) {
            const double height = step * LevelHeight;
            const double travel = (height - eye.y) / ray.y;
            if (travel < 0.0) continue;
            const double x = eye.x + ray.x * travel;
            const double z = eye.z + ray.z * travel;
            if (x < 0.0 || z < 0.0 || x >= mapWidth || z >= mapHeight) continue;
            const Position cell{static_cast<int>(x), static_cast<int>(z)};
            // Le rayon est arrivé à cette hauteur dans une case au moins aussi haute : il la touche.
            // La marge absorbe les arrondis entre deux hauteurs égales.
            if (!world || step == 0 || HeightOfLevel(world->At(cell).Elevation()) >= height - 1e-9) return cell;
        }
        return std::nullopt;
    }
}
