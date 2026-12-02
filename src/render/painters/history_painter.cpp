/**
 * @file
 * @brief Dessin de l'historique des tests des workers : la liste des tests faits.
 */
module ecosim.render;

import std;
import ecosim.layout;

namespace {
    /// @brief Fond de l'écran.
    constexpr ecosim::Color Backdrop{24, 29, 38};
    /// @brief Couleur du texte secondaire.
    constexpr ecosim::Color Muted{160, 175, 195};
    /// @brief Fond d'une ligne de la liste.
    constexpr ecosim::Color RowColor{31, 37, 48};

    /// @brief Colonnes de la liste : abscisse du texte, par rapport au bord gauche d'une ligne.
    constexpr int WhenX{12};
    /// @brief Abscisse de la taille de la carte.
    constexpr int MapX{190};
    /// @brief Abscisse du nombre de générations.
    constexpr int GenerationsX{320};
    /// @brief Abscisse du temps avec les workers.
    constexpr int WithX{460};
    /// @brief Abscisse du temps sans les workers.
    constexpr int WithoutX{600};
    /// @brief Abscisse de la conclusion.
    constexpr int VerdictX{740};
    /// @brief Abscisse de l'état des deux parties (identiques ou non).
    constexpr int OutcomeX{960};

    /// @brief Les titres des colonnes, au-dessus de la première ligne.
    void DrawColumnTitles(ecosim::Canvas& canvas) {
        const ecosim::UiRect first = ecosim::HistoryRowRect(canvas.Width(), 0);
        canvas.SetFont(17, true);
        const int titleY = first.y - 24;
        canvas.Write(first.x + WhenX, titleY, "Date", ecosim::WhiteText);
        canvas.Write(first.x + MapX, titleY, "Carte", ecosim::WhiteText);
        canvas.Write(first.x + GenerationsX, titleY, "Générations", ecosim::WhiteText);
        canvas.Write(first.x + WithX, titleY, "Avec workers", {110, 190, 255});
        canvas.Write(first.x + WithoutX, titleY, "Sans workers", {255, 170, 90});
        canvas.Write(first.x + VerdictX, titleY, "Conclusion", ecosim::WhiteText);
        canvas.Write(first.x + OutcomeX, titleY, "Parties", ecosim::WhiteText);
    }

    /// @brief Les lignes de la liste, la plus récente en premier, et l'indication de défilement.
    /// @param canvas Image à compléter.
    /// @param records Les bilans, du plus ancien au plus récent.
    /// @param scroll Nombre de tests récents que la liste a fait défiler.
    /// @param pointer Position de la souris, pour surligner la ligne survolée.
    void DrawRows(ecosim::Canvas& canvas, const std::vector<ecosim::BenchmarkRecord>& records, const std::size_t scroll,
                  const std::optional<ecosim::PointerPosition> pointer) {
        const int width = canvas.Width();
        const int height = canvas.Height();
        canvas.SetFont(17);
        const std::size_t visible = static_cast<std::size_t>(ecosim::HistoryVisibleRows(height));
        const std::size_t shown = std::min(visible, records.size() - std::min(records.size(), scroll));
        for (std::size_t row = 0; row < shown; ++row) {
            // La première ligne est le test le plus récent, à la fin de la liste.
            const ecosim::BenchmarkRecord& record = records[records.size() - 1 - (scroll + row)];
            const ecosim::UiRect area = ecosim::HistoryRowRect(width, static_cast<int>(row));
            const bool hovered = pointer && area.Contains(pointer->x, pointer->y);
            canvas.Fill(area, hovered ? ecosim::ActiveColor : RowColor);
            const ecosim::HistoryRow text = ecosim::DescribeRecord(record);
            const int y = area.y + 8;
            canvas.Write(area.x + WhenX, y, text.when, ecosim::WhiteText);
            canvas.Write(area.x + MapX, y, text.map, ecosim::WhiteText);
            canvas.Write(area.x + GenerationsX, y, text.generations, ecosim::WhiteText);
            canvas.Write(area.x + WithX, y, text.with, ecosim::WhiteText);
            canvas.Write(area.x + WithoutX, y, text.without, ecosim::WhiteText);
            canvas.Write(area.x + VerdictX, y, text.verdict, ecosim::HighlightColor);
            canvas.Write(area.x + OutcomeX, y, text.outcome,
                         record.identical ? ecosim::WhiteText : ecosim::Color{240, 180, 90});
        }
        if (records.size() > visible) {
            const std::string hint = std::format("Molette : défiler   (tests {} à {} sur {})", scroll + 1, scroll + shown,
                                                 records.size());
            canvas.Write(20, height - 40, hint, Muted);
        }
    }
}

namespace ecosim {
    void DrawHistoryScreen(Canvas& canvas, const BenchmarkHistory& history, const std::optional<std::size_t> opened,
                           const std::size_t scroll, const std::optional<PointerPosition> pointer) {
        const std::vector<BenchmarkRecord>& records = history.Records();
        if (opened && *opened < records.size()) {
            const BenchmarkRecord& record = records[*opened];
            DrawSavedBenchmark(canvas, ToBenchmark(record), "Test du " + FormatWhen(record.when), pointer);
            return;
        }
        canvas.Fill({0, 0, canvas.Width(), canvas.Height()}, Backdrop);
        canvas.SetFont(20);
        canvas.SideButton(BackButton(), "Retour", 7);
        canvas.SetFont(30, true);
        canvas.Write(155, 22, "Historique des tests", WhiteText);
        canvas.SetFont(18);
        if (records.empty()) {
            canvas.Write(20, 78, "Aucun test pour le moment.", WhiteText);
            canvas.Write(20, 106, "Lancez « Comparer les workers » depuis l'accueil : son bilan sera gardé ici, d'un lancement à l'autre.",
                         Muted);
            return;
        }
        canvas.Write(20, 70, std::format("{} tests gardés, les {} plus récents au plus. Cliquez sur un test pour revoir son bilan.",
                                         records.size(), MaxHistoryRecords),
                     Muted);
        DrawColumnTitles(canvas);
        DrawRows(canvas, records, scroll, pointer);
    }
}
