/**
 * @file
 * @brief Les formes de chaque animation : foudre, météore, pluie, manne et feu de la carte.
 */
module ecosim.effects;

import std;

namespace {
    using ecosim::Color;
    using ecosim::EffectSpot;
    using ecosim::EffectSprite;
    using ecosim::PowerEffect;
    using ecosim::ScreenPoint;
    using ecosim::SpriteKind;
    /// @brief La liste des formes d'une image, dans l'ordre de dessin.
    using Sprites = std::vector<EffectSprite>;

    /// @brief Une passe d'un effet dessiné en plusieurs couches, de la plus large à la plus fine.
    struct Layer {
        /// @brief Taille de la couche : multiplie l'épaisseur d'un trait ou les dimensions d'une flamme.
        double scale;
        /// @brief Couleur.
        Color color;
        /// @brief Opacité, de 0 à 1.
        double opacity;
    };

    /// @brief Un tour complet, en radians.
    constexpr double Turn{2.0 * std::numbers::pi};

    /// @brief Un nombre entre 0 et 1, toujours le même pour une graine et un rang : le détail d'une particule sans le garder en mémoire.
    double Noise(const std::uint32_t seed, const std::uint32_t index) {
        std::uint32_t value = seed * 0x9E3779B9u + index * 0x85EBCA6Bu + 0x6D2B79F5u;
        value = (value ^ (value >> 16)) * 0x7FEB352Du;
        value = (value ^ (value >> 15)) * 0x846CA68Bu;
        return (value ^ (value >> 16)) / 4294967296.0;
    }

    /// @brief La graine des détails d'une animation.
    std::uint32_t SeedOf(const PowerEffect& effect) {
        return effect.number * 7919u + static_cast<std::uint32_t>(effect.cell.x * 313 + effect.cell.y);
    }

    /// @brief Ramène une valeur entre 0 et 1.
    double Unit(const double value) { return std::clamp(value, 0.0, 1.0); }

    /// @brief 0 avant le début, puis monte jusqu'à 1 ; redescend vers 0 à l'approche de la fin.
    /// @param time Instant.
    /// @param rise Durée de l'apparition.
    /// @param end Moment où tout a disparu.
    /// @param fall Durée de la disparition.
    double FadeInOut(const double time, const double rise, const double end, const double fall) {
        return Unit(time / rise) * Unit((end - time) / fall);
    }

    /// @brief Un halo, aplati ou non.
    void Glow(Sprites& out, const double x, const double y, const double width, const double height,
              const Color color, const double opacity) {
        out.push_back({.kind = SpriteKind::Glow, .color = color, .opacity = opacity, .x = x, .y = y,
                       .width = width, .height = height});
    }

    /// @brief Un rond plein.
    void Disc(Sprites& out, const double x, const double y, const double radius, const Color color,
              const double opacity) {
        out.push_back({.kind = SpriteKind::Disc, .color = color, .opacity = opacity, .x = x, .y = y,
                       .width = radius, .height = radius});
    }

    /// @brief Une onde au sol.
    void Ring(Sprites& out, const double x, const double y, const double width, const double height,
              const double thickness, const Color color, const double opacity) {
        out.push_back({.kind = SpriteKind::Ring, .color = color, .opacity = opacity, .x = x, .y = y,
                       .width = width, .height = height, .thickness = thickness});
    }

    /// @brief Un segment.
    void Line(Sprites& out, const double x, const double y, const double toX, const double toY,
              const double thickness, const Color color, const double opacity) {
        out.push_back({.kind = SpriteKind::Line, .color = color, .opacity = opacity, .x = x, .y = y,
                       .toX = toX, .toY = toY, .thickness = thickness});
    }

    // ------------------------------------------------------------------ la foudre

    /// @brief Une ligne brisée entre deux points : chaque segment est coupé en son milieu, décalé de côté, de moins en moins loin.
    /// @param from Départ.
    /// @param to Arrivée.
    /// @param spread Décalage maximal de la première brisure, en pixels.
    /// @param breaks Nombre de brisures successives.
    /// @param seed Graine du tracé.
    std::vector<ScreenPoint> Zigzag(const ScreenPoint from, const ScreenPoint to, double spread, const int breaks,
                                    const std::uint32_t seed) {
        std::vector<ScreenPoint> points{from, to};
        std::uint32_t index = 0;
        for (int level = 0; level < breaks; ++level) {
            std::vector<ScreenPoint> finer{points.front()};
            for (std::size_t i = 1; i < points.size(); ++i) {
                const int x = (points[i - 1].x + points[i].x) / 2
                              + static_cast<int>((2.0 * Noise(seed, index++) - 1.0) * spread);
                finer.push_back({x, (points[i - 1].y + points[i].y) / 2});
                finer.push_back(points[i]);
            }
            points = std::move(finer);
            spread /= 2.0;
        }
        return points;
    }

    /// @brief Le trait principal de l'éclair puis ses trois branches, tronqués à la part déjà descendue.
    std::vector<std::vector<ScreenPoint>> Bolt(const PowerEffect& effect, const ScreenPoint ground) {
        // Le tracé change une fois, en cours de route.
        const std::uint32_t seed = SeedOf(effect) * 2u + (effect.age < 0.32 ? 0u : 1u);
        const int top = std::min(-20, ground.y - 420);
        const int length = ground.y - top;
        const ScreenPoint sky{ground.x + static_cast<int>((Noise(seed, 900) - 0.5) * length * 0.36), top};
        std::vector<ScreenPoint> trunk = Zigzag(sky, ground, length * 0.09, 6, seed);

        const double descended = Unit(effect.age / ecosim::ImpactTimeOf(ecosim::GodPower::Lightning));
        const auto last = static_cast<std::size_t>(descended * static_cast<double>(trunk.size() - 1));
        std::vector<std::vector<ScreenPoint>> paths{{}};
        // Les branches partent aux 3/8, 5/8 et 3/4 du trait, une fois qu'il y est arrivé.
        for (std::uint32_t i = 0; i < 3; ++i) {
            const std::size_t start = std::array<std::size_t, 3>{3, 5, 6}[i] * (trunk.size() - 1) / 8;
            if (start >= last) continue;
            const double side = Noise(seed, 910 + i) < 0.5 ? -1.0 : 1.0;
            const double reach = length * (0.09 + 0.09 * Noise(seed, 920 + i));
            const ScreenPoint end{trunk[start].x + static_cast<int>(side * reach),
                                  trunk[start].y + static_cast<int>(reach * 0.8)};
            paths.push_back(Zigzag(trunk[start], end, reach * 0.18, 4, seed + 31u * (i + 1)));
        }
        trunk.resize(std::max<std::size_t>(2, last + 1));
        paths.front() = std::move(trunk);
        return paths;
    }

    /// @brief Le trait de l'éclair : un halo bleu autour d'un cœur blanc.
    void AddBolt(Sprites& out, const PowerEffect& effect, const ScreenPoint ground) {
        if (effect.age >= 0.55) return;
        const double fade = Unit((0.55 - effect.age) / 0.15);
        const double core = effect.age < 0.32 ? 3.5 : 2.0;
        const std::vector<std::vector<ScreenPoint>> paths = Bolt(effect, ground);
        for (const Layer layer : {Layer{7.0, {90, 120, 255}, 0.22}, Layer{3.2, {150, 180, 255}, 0.55},
                                  Layer{1.0, {255, 255, 255}, 1.0}}) {
            for (std::size_t i = 0; i < paths.size(); ++i) {
                // Les branches sont deux fois plus fines que le trait principal.
                out.push_back({.kind = SpriteKind::Path, .color = layer.color, .opacity = layer.opacity * fade,
                               .thickness = core * layer.scale * (i == 0 ? 1.0 : 0.5), .points = paths[i]});
            }
        }
    }

    /// @brief Des étincelles qui jaillissent d'un point et retombent.
    /// @param out Formes complétées.
    /// @param seed Graine des directions.
    /// @param from Point de départ.
    /// @param since Temps depuis le jaillissement, en secondes.
    /// @param life Durée d'une étincelle.
    /// @param count Nombre d'étincelles.
    /// @param speed Vitesse maximale, en pixels par seconde.
    /// @param color Couleur.
    void AddSparks(Sprites& out, const std::uint32_t seed, const ScreenPoint from, const double since,
                   const double life, const std::uint32_t count, const double speed, const Color color) {
        if (since < 0.0 || since >= life) return;
        for (std::uint32_t i = 0; i < count; ++i) {
            const double angle = Turn * Noise(seed, 100 + i);
            const double velocity = speed * (0.35 + 0.65 * Noise(seed, 200 + i));
            const auto at = [&](const double time) {
                return std::pair{from.x + std::cos(angle) * velocity * time,
                                 from.y + (std::sin(angle) * 0.55 - 0.65) * velocity * time
                                     + 1.3 * speed * time * time};
            };
            const auto [x, y] = at(since);
            const auto [tailX, tailY] = at(std::max(0.0, since - 0.05));
            Line(out, tailX, tailY, x, y, 2.0, color, 1.0 - since / life);
        }
    }

    /// @brief La foudre : le trait descend, un éclat blanchit la carte, puis une onde et des étincelles.
    void AddLightning(Sprites& out, const PowerEffect& effect, const EffectSpot& spot) {
        const double since = effect.age - ecosim::ImpactTimeOf(effect.power);
        const double radius = ecosim::RadiusOf(effect.power) * spot.cell;
        if (since >= 0.0) {
            // Un seul éclat par éclair, sans clignotement.
            if (since < 0.22) out.push_back({.kind = SpriteKind::Wash, .color = {225, 235, 255},
                                             .opacity = 0.42 * (1.0 - since / 0.22)});
            const double spent = Unit(since / (ecosim::DurationOf(effect.power) - ecosim::ImpactTimeOf(effect.power)));
            const double wave = radius * (0.3 + 1.1 * spent);
            Glow(out, spot.ground.x, spot.ground.y, radius * 1.7, radius * 1.7 * spot.flattening, {180, 205, 255},
                 0.85 * (1.0 - spent));
            Ring(out, spot.ground.x, spot.ground.y, wave, wave * spot.flattening, 1.0 + 5.0 * (1.0 - spent),
                 {255, 246, 190}, 1.0 - spent);
        }
        AddBolt(out, effect, spot.ground);
        if (since >= 0.0) AddSparks(out, SeedOf(effect), spot.ground, since, 0.5, 18, 5.0 * spot.cell + 90.0,
                                    {255, 236, 150});
    }

    // ------------------------------------------------------------------ l'incendie

    /// @brief Le météore qui tombe en biais, suivi de sa traînée.
    void AddMeteor(Sprites& out, const PowerEffect& effect, const EffectSpot& spot) {
        const double fall = effect.age / ecosim::ImpactTimeOf(effect.power);
        const double size = std::clamp(spot.cell * 0.55, 9.0, 34.0);
        const auto at = [&](const double progress) {
            // Il accélère en tombant.
            const double left = 1.0 - Unit(progress * progress);
            return std::pair{spot.ground.x - 280.0 * left, spot.ground.y - 520.0 * left};
        };
        for (int i = 16; i >= 1; --i) {
            const double back = fall - i * 0.028;
            if (back < 0.0) continue;
            const auto [x, y] = at(back);
            const double tail = 1.0 - i / 17.0;
            const double jitter = (Noise(SeedOf(effect), static_cast<std::uint32_t>(i)) - 0.5) * size;
            Glow(out, x + jitter, y, size * (0.5 + 1.3 * tail), size * (0.5 + 1.3 * tail),
                 {255, static_cast<int>(60 + 130 * tail), 20}, 0.25 + 0.55 * tail);
        }
        const auto [x, y] = at(fall);
        Glow(out, x, y, size * 3.0, size * 3.0, {255, 150, 40}, 0.9);
        Disc(out, x, y, size * 0.75, {255, 190, 60}, 1.0);
        Disc(out, x, y, size * 0.42, {255, 245, 190}, 1.0);
    }

    /// @brief L'explosion du météore : éclat chaud, boule de feu, onde, étincelles et fumée.
    void AddBlast(Sprites& out, const PowerEffect& effect, const EffectSpot& spot, const double since) {
        const double length = ecosim::DurationOf(effect.power) - ecosim::ImpactTimeOf(effect.power);
        const double spent = Unit(since / length);
        const double radius = ecosim::RadiusOf(effect.power) * spot.cell;
        const double x = spot.ground.x;
        const double y = spot.ground.y;
        if (since < 0.25) out.push_back({.kind = SpriteKind::Wash, .color = {255, 150, 60},
                                         .opacity = 0.22 * (1.0 - since / 0.25)});
        const double ball = radius * (0.6 + 1.6 * std::sqrt(spent));
        Glow(out, x, y, ball * 1.4, ball * 1.4 * spot.flattening, {255, 90, 20}, 0.9 * (1.0 - spent));
        const double heat = std::max(0.0, 1.0 - since / 0.5);
        Glow(out, x, y - radius * 0.35, ball * 1.1, ball, {255, 190, 50}, heat);
        Disc(out, x, y - radius * 0.35, radius * 0.55 * (0.5 + since), {255, 226, 110}, 0.9 * heat * heat);
        Disc(out, x, y - radius * 0.35, radius * 0.3 * (0.5 + since), {255, 252, 225}, heat * heat);
        Ring(out, x, y, ball * 1.2, ball * 1.2 * spot.flattening, 1.0 + 6.0 * (1.0 - spent), {255, 180, 90},
             0.8 * (1.0 - spent));
        const std::uint32_t seed = SeedOf(effect);
        for (std::uint32_t i = 0; i < 10; ++i) {
            const double side = (Noise(seed, 300 + i) - 0.5) * 1.8 * radius * (0.5 + spent);
            const double rise = spent * radius * (0.8 + 2.0 * Noise(seed, 320 + i));
            const double puff = radius * (0.35 + 0.75 * spent) * (0.7 + 0.6 * Noise(seed, 340 + i));
            // La fumée ne vient qu'après la boule de feu.
            Glow(out, x + side, y - radius * 0.5 - rise, puff, puff, {62, 54, 52},
                 0.7 * FadeInOut(since - 0.18, 0.25, length - 0.18, length * 0.45));
        }
        AddSparks(out, seed, spot.ground, since, 0.85, 36, 6.0 * spot.cell + 130.0, {255, 150, 40});
    }

    // ------------------------------------------------------------------ la pluie

    /// @brief Un point au hasard dans la zone ronde d'un pouvoir, vue sur le sol.
    std::pair<double, double> InZone(const std::uint32_t seed, const std::uint32_t index, const EffectSpot& spot,
                                     const double radius) {
        const double angle = Turn * Noise(seed, index);
        const double distance = radius * std::sqrt(Noise(seed, index + 5000));
        return {spot.ground.x + std::cos(angle) * distance,
                spot.ground.y + std::sin(angle) * distance * spot.flattening};
    }

    /// @brief Le nuage de pluie : des boules qui se rassemblent puis se dissipent, sombres dessous et claires dessus.
    void AddCloud(Sprites& out, const PowerEffect& effect, const double x, const double y, const double radius) {
        const double presence = FadeInOut(effect.age, 0.4, ecosim::DurationOf(effect.power), 0.6);
        const double gather = 1.0 + 0.6 * (1.0 - Unit(effect.age / 0.5));
        const std::uint32_t seed = SeedOf(effect);
        // Une boule du nuage : sa place le long du nuage, de -1 à 1, et sa taille, plus grande au milieu.
        const auto puff = [&](const std::uint32_t i, const double lift, const double shrink, const Color color,
                              const double opacity) {
            const double along = (static_cast<double>(i) + Noise(seed, 400 + i)) / 4.5 - 1.0;
            const double side = along * radius * gather + 5.0 * std::sin(effect.age * 2 + i);
            const double size = radius * (0.44 - 0.2 * std::abs(along)) * shrink;
            const double up = (Noise(seed, 430 + i) - 0.5) * 0.18 * radius - lift * radius;
            Disc(out, x + side, y + up, size * 0.78, color, 0.8 * opacity * presence);
            Glow(out, x + side, y + up, size * 1.35, size * 1.2, color, opacity * presence);
        };
        for (std::uint32_t i = 0; i < 9; ++i) puff(i, 0.0, 1.0, {78, 88, 112}, 0.75);
        for (std::uint32_t i = 1; i < 8; ++i) puff(i, 0.14, 0.85, {128, 138, 160}, 0.7);
        for (std::uint32_t i = 2; i < 7; ++i) puff(i, 0.27, 0.62, {188, 197, 214}, 0.65);
    }

    /// @brief La pluie : un nuage, des gouttes en biais et les ronds qu'elles laissent.
    void AddRain(Sprites& out, const PowerEffect& effect, const EffectSpot& spot) {
        const double radius = ecosim::RadiusOf(effect.power) * spot.cell;
        const double height = std::max(150.0, radius * 1.5);
        const double presence = FadeInOut(effect.age, 0.5, ecosim::DurationOf(effect.power), 0.5);
        const std::uint32_t seed = SeedOf(effect);
        // L'ombre du nuage sur le sol.
        Glow(out, spot.ground.x, spot.ground.y, radius * 1.35, radius * 1.35 * spot.flattening, {18, 40, 105},
             0.6 * presence);
        for (std::uint32_t i = 0; i < 220; ++i) {
            const auto [x, y] = InZone(seed, i, spot, radius);
            // Chaque goutte a son heure ; les premières touchent le sol au moment où la pluie agit.
            const double fallen = (effect.age - 0.3 - 1.4 * Noise(seed, 1000 + i)) / 0.4;
            if (fallen >= 0.0 && fallen < 1.0) {
                const double dropY = y - height * (1.0 - fallen);
                const double slant = 26.0 * (1.0 - fallen);
                // Un trait sombre sous un trait clair : la goutte se voit sur l'herbe comme sur le sable.
                Line(out, x - slant - 4.0, dropY - 20.0, x - slant, dropY, 3.8, {30, 80, 190}, 0.55);
                Line(out, x - slant - 4.0, dropY - 20.0, x - slant, dropY, 1.8, {205, 232, 255}, 1.0);
            } else if (fallen >= 1.0 && fallen < 1.9) {
                const double spread = (fallen - 1.0) / 0.9;
                const double ripple = 2.0 + spread * std::max(6.0, spot.cell * 0.35);
                Ring(out, x, y, ripple, ripple * 0.5, 1.8, {225, 242, 255}, 1.0 - spread);
            }
        }
        AddCloud(out, effect, spot.ground.x - 26.0, spot.ground.y - height, radius);
    }

    // ------------------------------------------------------------------ la manne

    /// @brief Une petite étoile à quatre branches.
    void AddSparkle(Sprites& out, const double x, const double y, const double size, const double opacity) {
        Glow(out, x, y, size * 1.6, size * 1.6, {255, 214, 90}, 0.6 * opacity);
        Line(out, x - size, y, x + size, y, 1.4, {255, 250, 210}, opacity);
        Line(out, x, y - size, x, y + size, 1.4, {255, 250, 210}, opacity);
    }

    /// @brief La colonne de lumière qui descend du ciel.
    void AddBeam(Sprites& out, const EffectSpot& spot, const double radius, const double age, const double presence) {
        const double reached = Unit(age / 0.35);
        const double top = -40.0;
        const double bottom = top + (spot.ground.y - top) * reached;
        const double wide = radius * (0.9 + 0.06 * std::sin(age * 9.0));
        Line(out, spot.ground.x, top, spot.ground.x, bottom, wide * 1.5, {255, 215, 100}, 0.13 * presence);
        Line(out, spot.ground.x, top, spot.ground.x, bottom, wide * 0.8, {255, 232, 150}, 0.18 * presence);
        Line(out, spot.ground.x, top, spot.ground.x, bottom, wide * 0.25, {255, 250, 215}, 0.35 * presence);
    }

    /// @brief La manne : une lumière dorée, des grains qui tombent en se balançant et des étoiles.
    void AddManna(Sprites& out, const PowerEffect& effect, const EffectSpot& spot) {
        const double length = ecosim::DurationOf(effect.power);
        const double radius = ecosim::RadiusOf(effect.power) * spot.cell;
        const double presence = FadeInOut(effect.age, 0.35, length, 0.6);
        const std::uint32_t seed = SeedOf(effect);
        Glow(out, spot.ground.x, spot.ground.y, radius * 1.35, radius * 1.35 * spot.flattening, {255, 205, 60},
             0.6 * presence);
        AddBeam(out, spot, radius, effect.age, presence);
        const double since = effect.age - ecosim::ImpactTimeOf(effect.power);
        if (since >= 0.0 && since < 0.9) {
            const double wave = radius * (0.2 + since);
            Ring(out, spot.ground.x, spot.ground.y, wave, wave * spot.flattening, 3.0, {255, 232, 130},
                 1.0 - since / 0.9);
        }
        for (std::uint32_t i = 0; i < 90; ++i) {
            const auto [x, y] = InZone(seed, i, spot, radius);
            const double fallen = (effect.age - 0.7 * Noise(seed, 1100 + i)) / 0.9;
            if (fallen < 0.0) continue;
            const double down = Unit(fallen);
            const double sway = 9.0 * std::sin(effect.age * 4.0 + i) * (1.0 - down);
            const double grainY = y - (1.0 - down) * std::max(170.0, radius * 1.4);
            Glow(out, x + sway, grainY, 8.0, 8.0, {255, 200, 50}, 0.7 * presence);
            Disc(out, x + sway, grainY, 2.4, {255, 244, 180}, presence);
        }
        for (std::uint32_t i = 0; i < 26; ++i) {
            const auto [x, y] = InZone(seed, 700 + i, spot, radius);
            const double twinkle = std::sin(effect.age * 7.0 + Turn * Noise(seed, 1200 + i));
            if (twinkle <= 0.0) continue;
            AddSparkle(out, x, y - 60.0 * Noise(seed, 1300 + i), 3.0 + 6.0 * twinkle, twinkle * presence);
        }
    }

    // ------------------------------------------------------------------ le feu de la carte

    /// @brief Une case à animer : son emplacement et la graine de ses détails.
    struct Site {
        /// @brief Emplacement à l'écran.
        EffectSpot spot;
        /// @brief Graine, tirée de la case : ses flammes ne ressemblent pas à celles des voisines.
        std::uint32_t seed;
    };

    /// @brief Les trois flammes d'une case, qui dansent chacune à son rythme.
    void AddFlames(Sprites& out, const Site& site, const double time) {
        const double cell = site.spot.cell;
        const double depth = cell * site.spot.flattening;
        for (std::uint32_t i = 0; i < 3; ++i) {
            const double phase = Turn * Noise(site.seed, i);
            const double x = site.spot.ground.x + (static_cast<double>(i) - 1.0) * cell * 0.28;
            const double y = site.spot.ground.y + depth * (0.12 + 0.3 * Noise(site.seed, 10 + i) - 0.1);
            const double flicker = 1.0 + 0.22 * std::sin(time * 9.0 + phase) + 0.12 * std::sin(time * 17.0 + 2 * phase);
            const double tall = cell * (i == 1 ? 1.05 : 0.7) * flicker;
            const double wide = cell * (i == 1 ? 0.52 : 0.38);
            const double sway = cell * 0.14 * std::sin(time * 5.0 + phase);
            for (const Layer layer : {Layer{1.0, {232, 70, 14}, 0.92}, Layer{0.66, {255, 158, 28}, 0.95},
                                      Layer{0.34, {255, 232, 120}, 1.0}}) {
                out.push_back({.kind = SpriteKind::Flame, .color = layer.color, .opacity = layer.opacity, .x = x,
                               .y = y, .width = wide * layer.scale, .height = tall * layer.scale,
                               .toX = sway * layer.scale});
            }
        }
    }

    /// @brief Les étincelles qui montent d'une case en feu et sa fumée.
    void AddEmbers(Sprites& out, const Site& site, const double time) {
        const double cell = site.spot.cell;
        const double x = site.spot.ground.x;
        const double y = site.spot.ground.y;
        const double rising = std::fmod(time * 0.45 + Noise(site.seed, 20), 1.0);
        const double puff = cell * (0.35 + 0.6 * rising);
        Glow(out, x + cell * 0.5 * std::sin(time + site.seed), y - cell * (0.9 + 2.4 * rising), puff, puff,
             {72, 64, 60}, 0.5 * std::sin(std::numbers::pi * rising));
        for (std::uint32_t i = 0; i < 2; ++i) {
            const double life = std::fmod(time * (0.8 + 0.5 * Noise(site.seed, 30 + i)) + Noise(site.seed, 40 + i), 1.0);
            const double side = (Noise(site.seed, 50 + i) - 0.5) * cell + cell * 0.18 * std::sin(time * 6 + i);
            Disc(out, x + side, y - cell * 2.2 * life, std::max(0.8, cell * 0.055), {255, 200, 80}, 1.0 - life);
        }
    }

    /// @brief Les cases en feu ou en cendres visibles, de la plus lointaine à la plus proche.
    /// @param world Carte.
    /// @param view Vue 2D.
    /// @param camera Point de vue en 3D ; nul en 2D.
    /// @param viewport Taille de l'image.
    /// @return Les cases en feu, puis une case en cendres sur quatre, qui fume encore.
    std::pair<std::vector<Site>, std::vector<Site>> BurnSites(const ecosim::World& world, const ecosim::FlatView& view,
                                                              const ecosim::OrbitCamera* camera,
                                                              const ecosim::Viewport viewport) {
        std::pair<std::vector<Site>, std::vector<Site>> sites;
        const ecosim::CellRange range = camera ? ecosim::CellRange{0, 0, world.Width(), world.Height()}
                                               : view.VisibleCells();
        for (int y = range.top; y < range.bottom; ++y) {
            for (int x = range.left; x < range.right; ++x) {
                const ecosim::Position position{x, y};
                const ecosim::Cell& cell = world.At(position);
                const auto seed = static_cast<std::uint32_t>(y * world.Width() + x);
                const bool smoking = cell.IsScorched() && Noise(seed, 60) < 0.25;
                if (!cell.IsBurning() && !smoking) continue;
                const std::optional<EffectSpot> spot = camera
                    ? ecosim::SpotInScene(*camera, world, position, viewport)
                    : std::optional{ecosim::SpotOnMap(view, position)};
                if (spot) (cell.IsBurning() ? sites.first : sites.second).push_back({*spot, seed});
            }
        }
        // En 3D, la caméra peut avoir tourné : les plus hautes à l'écran sont les plus lointaines.
        if (camera) std::ranges::stable_sort(sites.first, {}, [](const Site& site) { return site.spot.ground.y; });
        return sites;
    }

    /// @brief Anime le feu de la carte : lueurs au sol d'abord, puis flammes, étincelles et fumées.
    void AddBurning(Sprites& out, const std::pair<std::vector<Site>, std::vector<Site>>& sites, const double time) {
        const auto& [fires, ashes] = sites;
        // Une case sur stride : 1 tant que les feux ne dépassent pas la limite.
        const std::size_t stride = std::max<std::size_t>(
            1, (fires.size() + ecosim::MaxAnimatedFires - 1) / ecosim::MaxAnimatedFires);
        const bool detailed = fires.size() <= ecosim::MaxDetailedFires;
        for (std::size_t i = 0; i < fires.size(); i += stride) {
            const Site& site = fires[i];
            const double pulse = 0.38 + 0.1 * std::sin(time * 7.0 + site.seed);
            Glow(out, site.spot.ground.x, site.spot.ground.y, site.spot.cell * 1.15,
                 site.spot.cell * 1.15 * site.spot.flattening, {255, 120, 28}, pulse);
        }
        for (std::size_t i = 0; i < fires.size(); i += stride) {
            AddFlames(out, fires[i], time);
            if (detailed) AddEmbers(out, fires[i], time);
        }
        for (std::size_t i = 0; i < std::min(ashes.size(), ecosim::MaxDetailedFires); ++i) {
            const Site& site = ashes[i];
            const double rising = std::fmod(time * 0.22 + Noise(site.seed, 61), 1.0);
            const double puff = site.spot.cell * (0.2 + 0.4 * rising);
            Glow(out, site.spot.ground.x + site.spot.cell * 0.2 * std::sin(time + site.seed),
                 site.spot.ground.y - site.spot.cell * 1.6 * rising, puff, puff, {150, 144, 138},
                 0.35 * std::sin(std::numbers::pi * rising));
        }
    }
}

namespace ecosim {
    void AgeEffects(std::vector<PowerEffect>& effects, const double seconds) {
        const double step = std::clamp(seconds, 0.0, MaxEffectStep);
        for (PowerEffect& effect : effects) effect.age += step;
        std::erase_if(effects, [](const PowerEffect& effect) { return effect.age >= DurationOf(effect.power); });
    }

    EffectSpot SpotOnMap(const FlatView& view, const Position cell) {
        const Point center = CenterOf(cell);
        return {{static_cast<int>(view.ScreenX(center.x)), static_cast<int>(view.ScreenY(center.y))},
                view.CellSize(), 1.0};
    }

    std::optional<EffectSpot> SpotInScene(const OrbitCamera& camera, const World& world, const Position cell,
                                          const Viewport viewport) {
        if (!world.IsInside(cell)) return std::nullopt;
        const Point center = CenterOf(cell);
        const double height = world.At(cell).Elevation() * LevelHeight;
        const std::optional<ScreenPoint> ground = camera.Project({center.x, height, center.y}, viewport);
        if (!ground) return std::nullopt;
        // La taille d'une case dépend de sa distance : elle est mesurée en travers du regard.
        const double side = std::cos(camera.Yaw()) / 2.0;
        const double across = std::sin(camera.Yaw()) / 2.0;
        const auto left = camera.Project({center.x - side, height, center.y + across}, viewport);
        const auto right = camera.Project({center.x + side, height, center.y - across}, viewport);
        const double size = left && right ? std::hypot(right->x - left->x, right->y - left->y) : 1.0;
        return EffectSpot{*ground, size, std::sin(camera.Pitch())};
    }

    void AddPowerSprites(std::vector<EffectSprite>& sprites, const PowerEffect& effect, const EffectSpot& spot) {
        switch (effect.power) {
            case GodPower::Lightning: AddLightning(sprites, effect, spot); break;
            case GodPower::Fire: {
                const double since = effect.age - ImpactTimeOf(effect.power);
                if (since < 0.0) AddMeteor(sprites, effect, spot);
                else AddBlast(sprites, effect, spot, since);
                break;
            }
            case GodPower::Rain: AddRain(sprites, effect, spot); break;
            case GodPower::Manna: AddManna(sprites, effect, spot); break;
        }
    }

    std::vector<EffectSprite> BuildEffects(const World& world, const std::span<const PowerEffect> effects,
                                           const double time, const FlatView& view, const OrbitCamera* camera,
                                           const Viewport viewport) {
        std::vector<EffectSprite> sprites;
        AddBurning(sprites, BurnSites(world, view, camera, viewport), time);
        double washed = 0.0;
        for (const PowerEffect& effect : effects) {
            const std::optional<EffectSpot> spot = camera ? SpotInScene(*camera, world, effect.cell, viewport)
                                                          : std::optional{SpotOnMap(view, effect.cell)};
            if (!spot) continue;
            const std::size_t first = sprites.size();
            AddPowerSprites(sprites, effect, *spot);
            // Les voiles ne s'additionnent pas : des lancers rapprochés n'éblouissent pas davantage.
            for (std::size_t i = first; i < sprites.size(); ++i) {
                if (sprites[i].kind != SpriteKind::Wash) continue;
                const double wanted = sprites[i].opacity;
                sprites[i].opacity = std::max(0.0, wanted - washed);
                washed = std::max(washed, wanted);
            }
        }
        return sprites;
    }
}
