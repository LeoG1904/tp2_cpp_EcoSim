/**
 * @file
 * @brief Dessin du bilan du test des workers : tableau et courbes.
 */
module;

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

module ecosim.render;

import std;
import ecosim.layout;

namespace {
    using ecosim::Canvas;
    using ecosim::Color;
    using ecosim::UiRect;

    /// @brief Couleur de la partie jouée avec les workers.
    constexpr Color WithColor{110, 190, 255};
    /// @brief Couleur de la partie jouée sans workers.
    constexpr Color WithoutColor{255, 170, 90};
    /// @brief Couleur du nombre d'animaux.
    constexpr Color AnimalsColor{120, 200, 130};
    /// @brief Couleur du texte secondaire.
    constexpr Color Muted{160, 175, 195};
    /// @brief Fond d'une courbe et du tableau.
    constexpr Color Background{31, 37, 48};

    /// @brief Une courbe à tracer.
    struct Curve {
        /// @brief Nom dans la légende.
        std::string name;
        /// @brief Couleur du trait.
        Color color;
        /// @brief Une valeur par génération, à partir de la première.
        std::vector<double> values;
    };

    /// @brief La zone de tracé à l'intérieur d'un graphique.
    UiRect PlotOf(const UiRect panel) {
        return {panel.x + 70, panel.y + 34, panel.width - 88, panel.height - 60};
    }

    /// @brief Position horizontale d'une génération : l'axe couvre toute la durée du test, les courbes le remplissent au fur et à mesure.
    int PointX(const UiRect plot, const std::size_t index, const std::size_t length) {
        if (length < 2) return plot.x;
        return plot.x + static_cast<int>(static_cast<long long>(index) * plot.width
                                         / static_cast<long long>(length - 1));
    }

    /// @brief Position verticale d'une valeur, zéro en bas.
    int PointY(const UiRect plot, const double value, const double maximum) {
        return plot.y + plot.height - static_cast<int>(value / maximum * plot.height);
    }

    /// @brief Un haut d'axe rond, au moins égal à toutes les valeurs.
    double AxisTop(const std::span<const Curve> curves) {
        std::vector<ecosim::ChartSeries> series;
        for (const Curve& curve : curves) {
            series.push_back({std::nullopt, {curve.values.begin(), curve.values.end()}});
        }
        return static_cast<double>(ecosim::AxisMaximum(series));
    }

    /// @brief Dessine un graphique : titre, légende, axes et courbes.
    /// @param canvas Image à compléter.
    /// @param panel Emplacement.
    /// @param title Titre, unité comprise.
    /// @param curves Courbes à tracer.
    /// @param length Nombre de générations de l'axe horizontal.
    /// @param hovered Génération survolée, à partir de 0 ; vide pour montrer la dernière valeur de chaque courbe.
    /// @param decimals Nombre de décimales des valeurs de la légende.
    /// @param limit Valeur marquée d'un trait quand elle tient dans l'axe ; vide pour aucune.
    void DrawChart(Canvas& canvas, const UiRect panel, const std::string_view title, const std::span<const Curve> curves,
                   const std::size_t length, const std::optional<std::size_t> hovered, const int decimals,
                   const std::optional<double> limit = std::nullopt) {
        const HDC dc = static_cast<HDC>(canvas.Context());
        const UiRect plot = PlotOf(panel);
        const double maximum = AxisTop(curves);
        canvas.Fill(panel, Background);
        canvas.Write(panel.x + 12, panel.y + 6, title, ecosim::WhiteText);

        int legendX = panel.x + 12 + canvas.Measure(title).cx + 28;
        for (const Curve& curve : curves) {
            std::string value{"-"};
            const std::size_t shown = hovered.value_or(curve.values.empty() ? 0 : curve.values.size() - 1);
            if (shown < curve.values.size()) value = std::format("{:.{}f}", curve.values[shown], decimals);
            const std::string label = std::format("{} : {}", curve.name, value);
            canvas.Fill({legendX, panel.y + 11, 11, 11}, curve.color);
            canvas.Write(legendX + 17, panel.y + 6, label, Muted);
            legendX += 17 + canvas.Measure(label).cx + 22;
        }

        for (int tick = 0; tick <= 4; ++tick) {
            const int y = plot.y + tick * plot.height / 4;
            canvas.Fill({plot.x, y, plot.width, 1}, {57, 66, 80});
            // Sur un petit graphique, une graduation sur deux évite les chevauchements.
            if (plot.height < 100 && tick % 2 != 0) continue;
            const std::string label = std::format("{:.0f}", maximum * (4 - tick) / 4.0);
            canvas.Write(plot.x - 8 - canvas.Measure(label).cx, y - 9, label, Muted);
        }
        const std::string last = std::format("génération {}", length);
        canvas.Write(plot.x, plot.y + plot.height + 4, "1", Muted);
        canvas.Write(plot.x + plot.width - canvas.Measure(last).cx, plot.y + plot.height + 4, last, Muted);

        if (limit && *limit <= maximum) {
            const int y = PointY(plot, *limit, maximum);
            canvas.Fill({plot.x, y, plot.width, 2}, {200, 90, 90});
            const std::string label{"au-dessus, le x10 n'est plus tenu"};
            canvas.Write(plot.x + plot.width - canvas.Measure(label).cx, y - 20, label, {225, 130, 130});
        }

        for (const Curve& curve : curves) {
            const HPEN pen = CreatePen(PS_SOLID, 2, RGB(curve.color.red, curve.color.green, curve.color.blue));
            const HGDIOBJ previous = SelectObject(dc, pen);
            for (std::size_t i = 0; i < curve.values.size(); ++i) {
                const int x = PointX(plot, i, length);
                const int y = PointY(plot, curve.values[i], maximum);
                if (i == 0) MoveToEx(dc, x, y, nullptr);
                else LineTo(dc, x, y);
            }
            SelectObject(dc, previous);
            DeleteObject(pen);
        }
        if (hovered) canvas.Fill({PointX(plot, *hovered, length), plot.y, 1, plot.height}, ecosim::HighlightColor);
    }

    /// @brief Haut du tableau du bilan, en pixels.
    constexpr int TableTop{126};
    /// @brief Hauteur d'une ligne du tableau du bilan, en pixels.
    constexpr int RowHeight{20};

    /// @brief Le titre, l'avancement du test et, une fois fini, sa conclusion ; sinon la barre de progression.
    /// @param canvas Image à compléter.
    /// @param benchmark Test, en cours ou fini.
    /// @param generation Génération atteinte par la partie en cours.
    /// @param title Titre de l'écran.
    void DrawReportHeader(Canvas& canvas, const ecosim::Benchmark& benchmark, const int generation,
                          const std::string_view title) {
        using namespace ecosim;
        canvas.SetFont(30, true);
        canvas.Write(155, 22, title, WhiteText);
        canvas.SetFont(18);
        canvas.Write(20, 68, BenchmarkStatus(benchmark, generation), WhiteText);
        if (benchmark.phase == BenchmarkPhase::Finished) {
            canvas.SetFont(20, true);
            canvas.Write(20, 94, BenchmarkVerdict(benchmark), HighlightColor);
        } else {
            // La barre avance sur les deux parties.
            const int done = static_cast<int>(benchmark.with.size() + benchmark.without.size());
            const int total = 2 * benchmark.generations;
            canvas.Fill({20, 102, 620, 8}, ButtonColor);
            canvas.Fill({20, 102, static_cast<int>(620LL * std::min(done, total) / total), 8}, ConfirmColor);
        }
    }

    /// @brief Le tableau des mesures : une ligne par mesure, avec puis sans workers.
    void DrawReportTable(Canvas& canvas, const ecosim::Benchmark& benchmark) {
        using namespace ecosim;
        const std::vector<ReportLine> lines = ReportLines(benchmark);
        canvas.Fill({20, TableTop - 4, 620, RowHeight * (static_cast<int>(lines.size()) + 1) + 8}, Background);
        canvas.SetFont(17, true);
        canvas.Write(32, TableTop, "Mesure", WhiteText);
        canvas.Write(340, TableTop, "Avec workers", WithColor);
        canvas.Write(500, TableTop, "Sans workers", WithoutColor);
        canvas.SetFont(17);
        for (std::size_t i = 0; i < lines.size(); ++i) {
            const int y = TableTop + RowHeight * (static_cast<int>(i) + 1);
            canvas.Write(32, y, lines[i].label, Muted);
            canvas.Write(340, y, lines[i].with, WhiteText);
            canvas.Write(500, y, lines[i].without, WhiteText);
        }
    }

    /// @brief Les remarques qui expliquent comment lire les mesures, à droite du tableau.
    void DrawReportNotes(Canvas& canvas, const ecosim::Benchmark& benchmark) {
        const std::array<std::string, 5> notes{
            std::format("Même carte de {} × {} cases pour les deux parties.", benchmark.settings.mapWidth,
                        benchmark.settings.mapHeight),
            "Latence : temps de calcul d'une génération.",
            "Ni la copie envoyée à l'écran ni le dessin ne sont comptés.",
            "La première génération avec workers comprend leur création.",
            "Les temps varient d'un essai à l'autre."};
        for (std::size_t i = 0; i < notes.size(); ++i) {
            canvas.Write(664, TableTop + RowHeight * static_cast<int>(i), notes[i], Muted);
        }
    }

    /// @brief Les trois graphiques : latence, temps cumulé et nombre d'animaux.
    /// @param canvas Image à compléter.
    /// @param benchmark Test, en cours ou fini.
    /// @param pointer Position de la souris : la génération survolée est la même sur les trois graphiques.
    void DrawReportCharts(Canvas& canvas, const ecosim::Benchmark& benchmark,
                          const std::optional<ecosim::PointerPosition> pointer) {
        using namespace ecosim;
        const int width = canvas.Width();
        const int height = canvas.Height();
        const auto length = static_cast<std::size_t>(benchmark.generations);
        std::optional<std::size_t> hovered;
        for (int i = 0; pointer && i < 3; ++i) {
            const UiRect plot = PlotOf(BenchmarkChart(width, height, i));
            if (plot.Contains(pointer->x, pointer->y)) hovered = IndexAt(pointer->x, plot.x, plot.width, length);
        }
        const std::string at = hovered ? std::format("   (génération {})", *hovered + 1) : std::string{};

        const std::array<Curve, 2> latency{{{"avec", WithColor, Latencies(benchmark.with)},
                                            {"sans", WithoutColor, Latencies(benchmark.without)}}};
        DrawChart(canvas, BenchmarkChart(width, height, 0), "Latence par génération, en ms" + at, latency, length,
                  hovered, 1, BenchmarkBudgetMs);
        // Au-delà de 10 secondes, des millisecondes deviendraient illisibles.
        std::vector<double> with = CumulatedMs(benchmark.with);
        std::vector<double> without = CumulatedMs(benchmark.without);
        const bool seconds = (!with.empty() && with.back() >= 10000.0)
                             || (!without.empty() && without.back() >= 10000.0);
        if (seconds) {
            for (double& value : with) value /= 1000.0;
            for (double& value : without) value /= 1000.0;
        }
        const std::array<Curve, 2> cumulated{{{"avec", WithColor, std::move(with)},
                                              {"sans", WithoutColor, std::move(without)}}};
        DrawChart(canvas, BenchmarkChart(width, height, 1), seconds ? "Temps cumulé, en s" : "Temps cumulé, en ms",
                  cumulated, length, hovered, seconds ? 1 : 0);
        const std::array<Curve, 1> animals{
            {{"les deux parties", AnimalsColor, {benchmark.animals.begin(), benchmark.animals.end()}}}};
        DrawChart(canvas, BenchmarkChart(width, height, 2), "Animaux", animals, length, hovered, 0);
    }

    /// @brief Dessine tout le bilan d'un test, sauf le fond et les boutons : titre, avancement, conclusion, tableau et courbes.
    /// @param canvas Image à compléter, dont le fond et les boutons sont déjà dessinés.
    /// @param benchmark Test, en cours ou fini.
    /// @param generation Génération atteinte par la partie en cours.
    /// @param title Titre de l'écran.
    /// @param pointer Position de la souris, pour le survol des courbes.
    void DrawReport(Canvas& canvas, const ecosim::Benchmark& benchmark, const int generation, const std::string_view title,
                    const std::optional<ecosim::PointerPosition> pointer) {
        DrawReportHeader(canvas, benchmark, generation, title);
        DrawReportTable(canvas, benchmark);
        DrawReportNotes(canvas, benchmark);
        DrawReportCharts(canvas, benchmark, pointer);
    }
}

namespace ecosim {
    void DrawBenchmarkScreen(Canvas& canvas, const Benchmark& benchmark, const SimulationSnapshot& simulation,
                             const std::optional<PointerPosition> pointer) {
        canvas.Fill({0, 0, canvas.Width(), canvas.Height()}, {24, 29, 38});
        canvas.SetFont(20);
        canvas.SideButton(BackButton(), "Carte", 7);
        canvas.SideButton(RestartButton(canvas.Width()), "Relancer le test", 7);
        canvas.SideButton(BenchmarkMenuButton(canvas.Width()), "Menu", 7);
        DrawReport(canvas, benchmark, simulation.generation, "Comparaison avec et sans workers", pointer);
    }

    void DrawSavedBenchmark(Canvas& canvas, const Benchmark& benchmark, const std::string_view title,
                            const std::optional<PointerPosition> pointer) {
        canvas.Fill({0, 0, canvas.Width(), canvas.Height()}, {24, 29, 38});
        canvas.SetFont(20);
        canvas.SideButton(BackButton(), "Retour", 7);
        DrawReport(canvas, benchmark, benchmark.generations, title, pointer);
    }
}
