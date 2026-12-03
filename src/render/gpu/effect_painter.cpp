/**
 * @file
 * @brief Les animations dessinées avec Direct2D sur la surface GDI de l'image.
 */
module;

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d2d1.h>

module ecosim.effect_painter;

import std;

namespace {
    /// @brief Rend un objet Direct2D à Windows.
    struct Releaser {
        /// @brief Libère la référence tenue.
        void operator()(IUnknown* object) const { object->Release(); }
    };
    /// @brief Un objet Direct2D libéré automatiquement.
    template <std::derived_from<IUnknown> T>
    using Owned = std::unique_ptr<T, Releaser>;

    /// @brief Convertit une couleur du projet et une opacité en couleur Direct2D.
    D2D1_COLOR_F ToD2D(const ecosim::Color color, const double opacity) {
        return {color.red / 255.0f, color.green / 255.0f, color.blue / 255.0f, static_cast<float>(opacity)};
    }

    /// @brief Un point en coordonnées Direct2D.
    D2D1_POINT_2F At(const double x, const double y) {
        return {static_cast<float>(x), static_cast<float>(y)};
    }

    /// @brief Le plus petit rectangle de l'image qui contient toutes les formes.
    /// @param sprites Formes.
    /// @param width Largeur de l'image.
    /// @param height Hauteur de l'image.
    /// @return Le rectangle, vide si rien n'est visible.
    RECT Bounds(const std::span<const ecosim::EffectSprite> sprites, const int width, const int height) {
        double left = width, top = height, right = 0, bottom = 0;
        const auto add = [&](const double x, const double y, const double reachX, const double reachY) {
            left = std::min(left, x - reachX);
            top = std::min(top, y - reachY);
            right = std::max(right, x + reachX);
            bottom = std::max(bottom, y + reachY);
        };
        for (const ecosim::EffectSprite& sprite : sprites) {
            using Kind = ecosim::SpriteKind;
            const double edge = sprite.thickness + 2.0;
            if (sprite.kind == Kind::Wash) return {0, 0, width, height};
            if (sprite.kind == Kind::Path) {
                for (const ecosim::ScreenPoint point : sprite.points) add(point.x, point.y, edge, edge);
            } else if (sprite.kind == Kind::Line) {
                add(sprite.x, sprite.y, edge, edge);
                add(sprite.toX, sprite.toY, edge, edge);
            } else if (sprite.kind == Kind::Flame) {
                add(sprite.x, sprite.y - sprite.height / 2, sprite.width + std::abs(sprite.toX), sprite.height);
            } else {
                add(sprite.x, sprite.y, sprite.width + edge, sprite.height + edge);
            }
        }
        const auto inside = [](const double value, const int limit) {
            return static_cast<LONG>(std::clamp(value, 0.0, static_cast<double>(limit)));
        };
        return {inside(std::floor(left), width), inside(std::floor(top), height),
                inside(std::ceil(right), width), inside(std::ceil(bottom), height)};
    }
}

namespace ecosim {
    /// @brief Les objets Direct2D gardés d'une image à l'autre.
    struct EffectPainter::Resources {
        /// @brief Fabrique Direct2D.
        Owned<ID2D1Factory> factory;
        /// @brief Surface de dessin liée à l'image GDI ; recréée si Windows la perd.
        Owned<ID2D1DCRenderTarget> target;
        /// @brief Pinceau uni, dont la couleur change à chaque forme.
        Owned<ID2D1SolidColorBrush> solid;
        /// @brief Traits aux bouts et aux angles arrondis.
        Owned<ID2D1StrokeStyle> round;
        /// @brief Une flamme de largeur 1 et de hauteur 1, base à l'origine : chaque flamme l'étire et la penche.
        Owned<ID2D1PathGeometry> flame;
        /// @brief Un halo par couleur : opaque au centre, effacé au bord, de rayon 1.
        std::map<std::uint32_t, Owned<ID2D1RadialGradientBrush>> glows;

        /// @brief Crée la fabrique, le style de trait et la forme des flammes.
        bool CreateShared();
        /// @brief Crée la surface de dessin et son pinceau, s'ils manquent.
        bool CreateTarget();
        /// @brief Le halo d'une couleur, créé à sa première utilisation ; nul si Direct2D échoue.
        ID2D1RadialGradientBrush* GlowOf(Color color);
        /// @brief Dessine une forme.
        /// @param sprite Forme.
        /// @param origin Coin du rectangle traité, retiré des coordonnées.
        /// @param area Taille du rectangle traité.
        void Paint(const EffectSprite& sprite, D2D1_POINT_2F origin, D2D1_SIZE_F area);
        /// @brief Dessine une ligne brisée en un seul trait : sa transparence ne s'accumule pas aux angles.
        /// @param sprite Forme de type SpriteKind::Path.
        void PaintPath(const EffectSprite& sprite);
    };

    bool EffectPainter::Resources::CreateShared() {
        ID2D1Factory* made = nullptr;
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &made))) return false;
        factory.reset(made);
        ID2D1StrokeStyle* style = nullptr;
        const D2D1_STROKE_STYLE_PROPERTIES caps{D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_SOLID, 0.0f};
        if (FAILED(factory->CreateStrokeStyle(caps, nullptr, 0, &style))) return false;
        round.reset(style);

        ID2D1PathGeometry* geometry = nullptr;
        if (FAILED(factory->CreatePathGeometry(&geometry))) return false;
        flame.reset(geometry);
        ID2D1GeometrySink* opened = nullptr;
        if (FAILED(flame->Open(&opened))) return false;
        const Owned<ID2D1GeometrySink> sink{opened};
        // Une goutte pointe en haut : ronde en bas, effilée vers le sommet.
        sink->BeginFigure({0.0f, -1.0f}, D2D1_FIGURE_BEGIN_FILLED);
        sink->AddBezier({{0.08f, -0.66f}, {0.52f, -0.50f}, {0.50f, -0.22f}});
        sink->AddBezier({{0.48f, 0.08f}, {-0.48f, 0.08f}, {-0.50f, -0.22f}});
        sink->AddBezier({{-0.52f, -0.48f}, {-0.10f, -0.62f}, {0.0f, -1.0f}});
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        return SUCCEEDED(sink->Close());
    }

    bool EffectPainter::Resources::CreateTarget() {
        if (target) return true;
        const D2D1_RENDER_TARGET_PROPERTIES properties{
            D2D1_RENDER_TARGET_TYPE_DEFAULT, {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE},
            96.0f, 96.0f, D2D1_RENDER_TARGET_USAGE_NONE, D2D1_FEATURE_LEVEL_DEFAULT};
        ID2D1DCRenderTarget* made = nullptr;
        if (FAILED(factory->CreateDCRenderTarget(&properties, &made))) return false;
        Owned<ID2D1DCRenderTarget> created{made};
        ID2D1SolidColorBrush* brush = nullptr;
        if (FAILED(created->CreateSolidColorBrush(D2D1_COLOR_F{0.0f, 0.0f, 0.0f, 1.0f}, &brush))) return false;
        solid.reset(brush);
        // La surface n'est gardée qu'avec son pinceau : sinon les deux sont recréés à l'image suivante.
        target = std::move(created);
        return true;
    }

    ID2D1RadialGradientBrush* EffectPainter::Resources::GlowOf(const Color color) {
        const auto key = static_cast<std::uint32_t>(color.red << 16 | color.green << 8 | color.blue);
        if (const auto found = glows.find(key); found != glows.end()) return found->second.get();
        const std::array<D2D1_GRADIENT_STOP, 3> stops{{{0.0f, ToD2D(color, 1.0)}, {0.45f, ToD2D(color, 0.65)},
                                                       {1.0f, ToD2D(color, 0.0)}}};
        ID2D1GradientStopCollection* made = nullptr;
        if (FAILED(target->CreateGradientStopCollection(stops.data(), static_cast<UINT32>(stops.size()), &made))) {
            return nullptr;
        }
        const Owned<ID2D1GradientStopCollection> collection{made};
        ID2D1RadialGradientBrush* brush = nullptr;
        if (FAILED(target->CreateRadialGradientBrush({{0.0f, 0.0f}, {0.0f, 0.0f}, 1.0f, 1.0f}, collection.get(),
                                                     &brush))) {
            return nullptr;
        }
        return glows.emplace(key, Owned<ID2D1RadialGradientBrush>{brush}).first->second.get();
    }

    void EffectPainter::Resources::PaintPath(const EffectSprite& sprite) {
        if (sprite.points.size() < 2) return;
        ID2D1PathGeometry* made = nullptr;
        if (FAILED(factory->CreatePathGeometry(&made))) return;
        const Owned<ID2D1PathGeometry> geometry{made};
        ID2D1GeometrySink* opened = nullptr;
        if (FAILED(geometry->Open(&opened))) return;
        const Owned<ID2D1GeometrySink> sink{opened};
        sink->BeginFigure(At(sprite.points.front().x, sprite.points.front().y), D2D1_FIGURE_BEGIN_HOLLOW);
        for (const ScreenPoint point : sprite.points | std::views::drop(1)) sink->AddLine(At(point.x, point.y));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        if (SUCCEEDED(sink->Close())) {
            target->DrawGeometry(geometry.get(), solid.get(), static_cast<float>(sprite.thickness), round.get());
        }
    }

    void EffectPainter::Resources::Paint(const EffectSprite& sprite, const D2D1_POINT_2F origin,
                                         const D2D1_SIZE_F area) {
        const D2D1::Matrix3x2F shift = D2D1::Matrix3x2F::Translation(-origin.x, -origin.y);
        target->SetTransform(shift);
        solid->SetColor(ToD2D(sprite.color, sprite.opacity));
        const D2D1_ELLIPSE ellipse{At(sprite.x, sprite.y), static_cast<float>(sprite.width),
                                   static_cast<float>(sprite.height)};
        switch (sprite.kind) {
            case SpriteKind::Wash:
                target->SetTransform(D2D1::Matrix3x2F::Identity());
                target->FillRectangle({0.0f, 0.0f, area.width, area.height}, solid.get());
                break;
            case SpriteKind::Glow:
                if (ID2D1RadialGradientBrush* glow = GlowOf(sprite.color)) {
                    glow->SetCenter(ellipse.point);
                    glow->SetRadiusX(ellipse.radiusX);
                    glow->SetRadiusY(ellipse.radiusY);
                    glow->SetOpacity(static_cast<float>(sprite.opacity));
                    target->FillEllipse(ellipse, glow);
                }
                break;
            case SpriteKind::Disc: target->FillEllipse(ellipse, solid.get()); break;
            case SpriteKind::Ring:
                target->DrawEllipse(ellipse, solid.get(), static_cast<float>(sprite.thickness));
                break;
            case SpriteKind::Line:
                target->DrawLine(At(sprite.x, sprite.y), At(sprite.toX, sprite.toY), solid.get(),
                                 static_cast<float>(sprite.thickness), round.get());
                break;
            case SpriteKind::Path: PaintPath(sprite); break;
            case SpriteKind::Flame: {
                // La flamme de référence est étirée, penchée par sa pointe, puis posée sur sa base.
                const float width = static_cast<float>(sprite.width);
                const float height = static_cast<float>(sprite.height);
                const D2D1::Matrix3x2F place{width, 0.0f, -static_cast<float>(sprite.toX), height,
                                             static_cast<float>(sprite.x), static_cast<float>(sprite.y)};
                target->SetTransform(place * shift);
                target->FillGeometry(flame.get(), solid.get());
                break;
            }
        }
    }

    EffectPainter::EffectPainter() = default;
    EffectPainter::~EffectPainter() = default;

    bool EffectPainter::Draw(void* surface, const std::span<const EffectSprite> sprites, const int width,
                             const int height) {
        if (sprites.empty()) return true;
        if (!resources) {
            auto made = std::make_unique<Resources>();
            if (!made->CreateShared()) return false;
            resources = std::move(made);
        }
        const RECT area = Bounds(sprites, width, height);
        if (area.right <= area.left || area.bottom <= area.top) return true;
        if (!resources->CreateTarget() || FAILED(resources->target->BindDC(static_cast<HDC>(surface), &area))) {
            return false;
        }
        const D2D1_POINT_2F origin = At(area.left, area.top);
        const D2D1_SIZE_F size{static_cast<float>(area.right - area.left), static_cast<float>(area.bottom - area.top)};
        resources->target->BeginDraw();
        for (const EffectSprite& sprite : sprites) resources->Paint(sprite, origin, size);
        if (SUCCEEDED(resources->target->EndDraw())) return true;
        // La surface est perdue : elle sera recréée à l'image suivante, avec ses halos.
        resources->glows.clear();
        resources->solid.reset();
        resources->target.reset();
        return false;
    }
}
