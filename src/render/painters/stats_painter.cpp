/**
 * @file
 * @brief Dessin des graphiques.
 */
module;

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

module ecosim.render;

import std;
import ecosim.layout;
import ecosim.species;
import ecosim.species_style;

namespace {
    using ecosim::UiRect;
    using ecosim::Color;

    /// @brief Couleur de la courbe de l'herbe.
    constexpr Color VegetationColor{120, 200, 130};
    /// @brief Couleur du texte secondaire.
    constexpr Color MutedInk{160, 175, 195};
    /// @brief Fond d'un graphique.
    constexpr Color ChartColor{31, 37, 48};

    /// @brief Convertit une couleur du projet en couleur Windows, pour les traits et les points.
    COLORREF ToColorRef(const Color color) { return RGB(color.red, color.green, color.blue); }

    /// @brief Couleur d'une courbe : celle de l'espèce, ou celle de l'herbe.
    Color ColorOf(const std::optional<ecosim::AnimalKind> species) {
        return species ? ecosim::StyleOf(*species).color : VegetationColor;
    }

    /// @brief Nom d'une courbe dans la légende.
    std::string NameOf(const std::optional<ecosim::AnimalKind> species) {
        return species ? ecosim::SpeciesOf(*species).pluralName : std::string{"Total"};
    }

    /// @brief Position horizontale d'une génération dans la zone de tracé.
    int PointX(const UiRect plot, const std::size_t index, const std::size_t count) {
        if (count < 2) return plot.x;
        return plot.x + static_cast<int>(static_cast<long long>(index) * plot.width
                                         / static_cast<long long>(count - 1));
    }

    /// @brief Les bornes de l'axe vertical d'un graphique.
    struct Axis {
        /// @brief Valeur du bas.
        long long minimum;
        /// @brief Valeur du haut.
        long long maximum;
    };

    /// @brief Position verticale d'une valeur, le minimum de l'axe en bas et son maximum en haut.
    int PointY(const UiRect plot, const double value, const Axis axis) {
        return plot.y + plot.height - static_cast<int>((value - static_cast<double>(axis.minimum))
            / static_cast<double>(axis.maximum - axis.minimum) * plot.height);
    }

    /// @brief Trace une courbe, interrompue là où la valeur n'existe pas.
    void DrawCurve(const HDC dc, const UiRect plot, const ecosim::ChartSeries& series, const Axis axis) {
        const HPEN pen = CreatePen(PS_SOLID, 2, ToColorRef(ColorOf(series.species)));
        const HGDIOBJ previous = SelectObject(dc, pen);
        bool drawing = false;
        for (std::size_t i = 0; i < series.values.size(); ++i) {
            if (!series.values[i]) {
                drawing = false;
                continue;
            }
            const int x = PointX(plot, i, series.values.size());
            const int y = PointY(plot, *series.values[i], axis);
            if (drawing) LineTo(dc, x, y);
            else MoveToEx(dc, x, y, nullptr);
            drawing = true;
        }
        SelectObject(dc, previous);
        DeleteObject(pen);
    }

    /// @brief Dessine un point rond sur une courbe.
    void DrawPoint(const HDC dc, const int x, const int y, const Color color) {
        const HBRUSH brush = CreateSolidBrush(ToColorRef(color));
        const HGDIOBJ previousBrush = SelectObject(dc, brush);
        const HGDIOBJ previousPen = SelectObject(dc, GetStockObject(NULL_PEN));
        Ellipse(dc, x - 5, y - 5, x + 6, y + 6);
        SelectObject(dc, previousPen);
        SelectObject(dc, previousBrush);
        DeleteObject(brush);
    }

    /// @brief Colore le fond de la zone de tracé selon les saisons : une bande par saison. Sans saisons, rien n'est dessiné.
    /// @param canvas Image à compléter.
    /// @param plot Zone de tracé.
    /// @param history Mesures de toutes les générations.
    void DrawSeasonBands(ecosim::Canvas& canvas, const UiRect plot,
                         const std::span<const ecosim::PopulationSample> history) {
        for (std::size_t start = 0; start < history.size();) {
            std::size_t end = start + 1;
            while (end < history.size() && history[end].season == history[start].season) ++end;
            if (history[start].season) {
                const int left = PointX(plot, start, history.size());
                const int right = end < history.size() ? PointX(plot, end, history.size()) : plot.x + plot.width;
                canvas.Fill({left, plot.y, std::max(1, right - left), plot.height}, ecosim::SeasonBandColor(*history[start].season));
            }
            start = end;
        }
    }

    /// @brief Dessine un graphique complet : titre, légende, axes et courbes.
    /// @param canvas Image à compléter.
    /// @param panel Emplacement du graphique.
    /// @param history Mesures de toutes les générations.
    /// @param metric Statistique à tracer.
    /// @param selection Choix de l'utilisateur.
    /// @param shown Génération dont la légende donne les valeurs.
    /// @param hovered Vrai pour tracer le repère de survol.
    void DrawPanel(ecosim::Canvas& canvas, const UiRect panel,
                   const std::span<const ecosim::PopulationSample> history,
                   const ecosim::ChartMetric metric, const ecosim::ChartSelection& selection,
                   const std::size_t shown, const bool hovered) {
        const HDC buffer = static_cast<HDC>(canvas.Context());
        const UiRect plot = ecosim::ChartPlot(panel);
        const std::vector<ecosim::ChartSeries> series = ecosim::BuildSeries(history, metric, selection);
        // Un gène varie autour de sa valeur normale : un axe partant de zéro écraserait son évolution.
        const int span = ecosim::IsGeneMetric(metric) ? ecosim::GeneAxisSpan(series) : 0;
        const Axis axis = span > 0
            ? Axis{ecosim::Genes::Normal - span, ecosim::Genes::Normal + span}
            : Axis{0, ecosim::AxisMaximum(series)};
        canvas.Fill(panel, ChartColor);
        canvas.Write(panel.x + 12, panel.y + 6, ecosim::ChartTitle(metric, selection.cumulative),
                     ecosim::WhiteText);

        // Légende avec la valeur actuelle, ou celle de la génération survolée.
        const auto entry = [&](const ecosim::ChartSeries& one, const bool named) {
            const std::string value = ecosim::FormatValue(metric, one.values[shown]);
            return named ? std::format("{} : {}", NameOf(one.species), value) : value;
        };
        // Sur un graphique étroit, les noms sont omis : la couleur désigne l'espèce.
        int needed = 12;
        for (const ecosim::ChartSeries& one : series) needed += 17 + canvas.Measure(entry(one, true)).cx + 22;
        const bool named = needed - 22 <= panel.width;
        int legendX = panel.x + 12;
        for (const ecosim::ChartSeries& one : series) {
            canvas.Fill({legendX, panel.y + 35, 11, 11}, ColorOf(one.species));
            const std::string label = entry(one, named);
            canvas.Write(legendX + 17, panel.y + 30, label, MutedInk);
            legendX += 17 + canvas.Measure(label).cx + 22;
        }
        if (series.empty()) canvas.Write(legendX, panel.y + 30, "Aucune espèce à afficher", MutedInk);

        DrawSeasonBands(canvas, plot, history);

        for (int tick = 0; tick <= 4; ++tick) {
            const int y = plot.y + tick * plot.height / 4;
            canvas.Fill({plot.x, y, plot.width, 1}, {57, 66, 80});
            // Sur un petit graphique, une graduation sur deux évite les chevauchements.
            if (plot.height < 100 && tick % 2 != 0) continue;
            const std::string label =
                std::to_string(axis.minimum + (axis.maximum - axis.minimum) * (4 - tick) / 4);
            canvas.Write(plot.x - 8 - canvas.Measure(label).cx, y - 9, label, MutedInk);
        }
        const std::string first = std::to_string(history.front().generation);
        const std::string last = std::format("génération {}", history.back().generation);
        canvas.Write(plot.x, plot.y + plot.height + 5, first, MutedInk);
        canvas.Write(plot.x + plot.width - canvas.Measure(last).cx, plot.y + plot.height + 5, last,
                     MutedInk);

        for (const ecosim::ChartSeries& one : series) DrawCurve(buffer, plot, one, axis);
        if (hovered) {
            const int x = PointX(plot, shown, history.size());
            canvas.Fill({x, plot.y, 1, plot.height}, ecosim::HighlightColor);
        }
        for (const ecosim::ChartSeries& one : series) {
            if (!one.values[shown]) continue;
            DrawPoint(buffer, PointX(plot, shown, history.size()),
                      PointY(plot, *one.values[shown], axis), ColorOf(one.species));
        }
    }

    /// @brief Un bouton de la barre du haut, dans la police courante.
    void DrawBarButton(ecosim::Canvas& canvas, const UiRect area, const std::string_view label) {
        canvas.SideButton(area, label, 7);
    }

    /// @brief Case à cocher : pleine et de la couleur de la série quand elle est affichée.
    void DrawToggle(ecosim::Canvas& canvas, const UiRect area, const std::string_view label, const bool selected,
                    const Color color) {
        canvas.Fill(area, selected ? ecosim::ButtonColor : ChartColor);
        const UiRect box{area.x + 10, area.y + 10, 14, 14};
        canvas.Fill(box, selected ? color : MutedInk);
        if (!selected) canvas.Fill({box.x + 2, box.y + 2, 10, 10}, ChartColor);
        canvas.Write(area.x + 32, area.y + 7, label, selected ? ecosim::WhiteText : MutedInk);
    }

    /// @brief Le haut de l'écran : les boutons du temps, le titre, la génération, les effectifs et l'état de la lecture.
    /// @param canvas Image à compléter.
    /// @param simulation Photo de la simulation.
    /// @param playback État de la lecture.
    void DrawStatsHeader(ecosim::Canvas& canvas, const ecosim::SimulationSnapshot& simulation,
                         const ecosim::PlaybackState& playback) {
        const int windowWidth = canvas.Width();
        canvas.SetFont(20);
        DrawBarButton(canvas, ecosim::BackButton(), "Retour");
        DrawBarButton(canvas, ecosim::RestartButton(windowWidth), "Recommencer");
        if (!simulation.IsFinished()) {
            DrawBarButton(canvas, ecosim::PauseButton(windowWidth, true), playback.paused ? "Reprendre" : "Pause");
            if (playback.paused) DrawBarButton(canvas, ecosim::NextButton(windowWidth, true), "Génération +1");
        }
        canvas.SetFont(30, true);
        canvas.Write(155, 25, "Statistiques", ecosim::WhiteText);
        canvas.SetFont(20);
        std::string status;
        if (simulation.IsFinished()) status = "Fin de la simulation : plus aucun animal";
        else if (playback.paused) status = std::format("En pause   Vitesse x{}", playback.speed);
        else status = std::format("Vitesse x{}", playback.speed);
        std::string counts = std::format("Génération {}", simulation.generation);
        for (const ecosim::SpeciesInfo& species : ecosim::SpeciesCatalog()) {
            counts += std::format("    {} {}", species.pluralName, simulation.Count(species.kind));
        }
        canvas.Write(20, 78, std::format("{}    {}", counts, status), ecosim::WhiteText);
        // La légende des saisons a sa place à côté du titre : à la suite de l'état, elle passerait sous « Reprendre ».
        if (!simulation.history.empty() && simulation.history.back().season) {
            canvas.SetFont(17);
            canvas.Write(540, ecosim::BackButton().y + 8,
                         "Fond des courbes : vert printemps, jaune été, brun automne, bleu hiver", MutedInk);
        }
    }

    /// @brief Les cases à cocher des statistiques et des espèces, et les boutons du type de courbes.
    void DrawStatsChoices(ecosim::Canvas& canvas, const ecosim::ChartSelection& selection) {
        const int windowWidth = canvas.Width();
        canvas.SetFont(17);
        for (std::size_t i = 0; !selection.genes && i < ecosim::MetricCount; ++i) {
            DrawToggle(canvas, ecosim::MetricChip(windowWidth, static_cast<int>(i)), ecosim::MetricNames()[i],
                       selection.metrics[i], ecosim::HighlightColor);
        }
        for (const ecosim::SpeciesInfo& species : ecosim::SpeciesCatalog()) {
            DrawToggle(canvas, ecosim::SpeciesChip(static_cast<int>(species.kind)), species.pluralName,
                       !selection.hidden[species.kind], ColorOf(species.kind));
        }
        if (!selection.genes) {
            DrawBarButton(canvas, ecosim::CumulativeButton(),
                          selection.cumulative ? "Événements : total" : "Événements : par génération");
        } else {
            canvas.Write(20, 118, "Moyenne des gènes de chaque espèce : 100 % est la valeur normale.", MutedInk);
        }
        DrawBarButton(canvas, ecosim::GeneButton(), selection.genes ? "Populations" : "Gènes");
    }

    /// @brief La génération que la souris survole : la même sur tous les graphiques ; vide hors des graphiques.
    /// @param windowWidth Largeur de l'écran.
    /// @param windowHeight Hauteur de l'écran.
    /// @param count Nombre de graphiques affichés.
    /// @param generations Nombre de mesures de l'historique.
    /// @param pointer Position de la souris.
    std::optional<std::size_t> HoveredGeneration(const int windowWidth, const int windowHeight, const int count,
                                                 const std::size_t generations,
                                                 const std::optional<ecosim::PointerPosition> pointer) {
        std::optional<std::size_t> hovered;
        if (!pointer) return hovered;
        for (int i = 0; i < count; ++i) {
            const UiRect plot = ecosim::ChartPlot(ecosim::ChartPanel(windowWidth, windowHeight, i, count));
            if (plot.Contains(pointer->x, pointer->y)) {
                hovered = ecosim::IndexAt(pointer->x, plot.x, plot.width, generations);
            }
        }
        return hovered;
    }
}

namespace ecosim {
    void DrawStatsScreen(Canvas& canvas, const SimulationSnapshot& simulation, const PlaybackState& playback,
                         const ChartSelection& selection, const std::optional<PointerPosition> pointer) {
        const std::vector<PopulationSample>& history = simulation.history;
        const int windowWidth = canvas.Width();
        const int windowHeight = canvas.Height();
        canvas.Fill({0, 0, windowWidth, windowHeight}, {24, 29, 38});
        DrawStatsHeader(canvas, simulation, playback);
        DrawStatsChoices(canvas, selection);

        const std::vector<ChartMetric> visible = selection.VisibleMetrics();
        const int count = static_cast<int>(visible.size());
        if (count == 0) {
            const UiRect area = ChartArea(windowWidth, windowHeight);
            canvas.Write(area.x + 20, area.y + 40, "Aucune statistique sélectionnée : cochez-en une ci-dessus.",
                         MutedInk);
        }

        // La génération survolée est la même sur tous les graphiques.
        const std::optional<std::size_t> hovered =
            HoveredGeneration(windowWidth, windowHeight, count, history.size(), pointer);
        const std::size_t shown = hovered.value_or(history.size() - 1);
        if (hovered) {
            // À côté du titre : sur la ligne des boutons, le texte passerait sous « Gènes ».
            canvas.Write(320, BackButton().y + 8,
                         std::format("Valeurs à la génération {}", history[shown].generation), HighlightColor);
        }

        for (int i = 0; i < count; ++i) {
            DrawPanel(canvas, ChartPanel(windowWidth, windowHeight, i, count), history,
                      visible[static_cast<std::size_t>(i)], selection, shown, hovered.has_value());
        }
    }
}
