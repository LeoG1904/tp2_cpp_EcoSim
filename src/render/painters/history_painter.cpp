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
        const int width = canvas.Width();
        const int height = canvas.Height();
        canvas.Fill({0, 0, width, height}, Backdrop);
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

        // Les titres des colonnes, au-dessus de la première ligne.
        const UiRect first = HistoryRowRect(width, 0);
        canvas.SetFont(17, true);
        const int titleY = first.y - 24;
        canvas.Write(first.x + WhenX, titleY, "Date", WhiteText);
        canvas.Write(first.x + MapX, titleY, "Carte", WhiteText);
        canvas.Write(first.x + GenerationsX, titleY, "Générations", WhiteText);
        canvas.Write(first.x + WithX, titleY, "Avec workers", {110, 190, 255});
        canvas.Write(first.x + WithoutX, titleY, "Sans workers", {255, 170, 90});
        canvas.Write(first.x + VerdictX, titleY, "Conclusion", WhiteText);
        canvas.Write(first.x + OutcomeX, titleY, "Parties", WhiteText);

        canvas.SetFont(17);
        const std::size_t visible = static_cast<std::size_t>(HistoryVisibleRows(height));
        const std::size_t shown = std::min(visible, records.size() - std::min(records.size(), scroll));
        for (std::size_t row = 0; row < shown; ++row) {
            // La première ligne est le test le plus récent, à la fin de la liste.
            const BenchmarkRecord& record = records[records.size() - 1 - (scroll + row)];
            const UiRect area = HistoryRowRect(width, static_cast<int>(row));
            const bool hovered = pointer && area.Contains(pointer->x, pointer->y);
            canvas.Fill(area, hovered ? ActiveColor : RowColor);
            const HistoryRow text = DescribeRecord(record);
            const int y = area.y + 8;
            canvas.Write(area.x + WhenX, y, text.when, WhiteText);
            canvas.Write(area.x + MapX, y, text.map, WhiteText);
            canvas.Write(area.x + GenerationsX, y, text.generations, WhiteText);
            canvas.Write(area.x + WithX, y, text.with, WhiteText);
            canvas.Write(area.x + WithoutX, y, text.without, WhiteText);
            canvas.Write(area.x + VerdictX, y, text.verdict, HighlightColor);
            canvas.Write(area.x + OutcomeX, y, text.outcome, record.identical ? WhiteText : Color{240, 180, 90});
        }
        if (records.size() > visible) {
            const std::string hint = std::format("Molette : défiler   (tests {} à {} sur {})", scroll + 1, scroll + shown,
                                                 records.size());
            canvas.Write(20, height - 40, hint, Muted);
        }
    }
}
