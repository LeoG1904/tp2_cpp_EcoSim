/**
 * @file
 * @brief Dessin de l'accueil.
 */
module ecosim.render;

import std;
import ecosim.layout;

namespace ecosim {
    namespace {
        /// @brief Le fond quadrillé, qui rappelle la carte.
        /// @param canvas Image à compléter.
        /// @param cellSize Pas du quadrillage, en pixels.
        void DrawBackdrop(Canvas& canvas, const int cellSize) {
            const int windowWidth = canvas.Width();
            const int windowHeight = canvas.Height();
            canvas.Fill({0, 0, windowWidth, windowHeight}, {19, 28, 34});
            constexpr Color gridColor{30, 42, 46};
            for (int x = 0; x < windowWidth; x += cellSize) canvas.Fill({x, 0, 1, windowHeight}, gridColor);
            for (int y = 0; y < windowHeight; y += cellSize) canvas.Fill({0, y, windowWidth, 1}, gridColor);
        }

        /// @brief Le nom du jeu et sa phrase d'accueil.
        void DrawTitle(Canvas& canvas) {
            const int centerX = canvas.Width() / 2;
            const int top = SettingsTop(canvas.Height());
            canvas.SetFont(56, true);
            canvas.WriteCentered(centerX, top - 150, "EcoSim", LightText);
            canvas.SetFont(18);
            canvas.WriteCentered(centerX, top - 82, "Réglez votre écosystème, puis démarrez la simulation", SoftText);
        }

        /// @brief Le fond et le titre de chaque colonne de réglages : le terrain, sur toute la hauteur, puis une par
        /// espèce, plus courte.
        void DrawColumnPanels(Canvas& canvas) {
            const int windowWidth = canvas.Width();
            const int top = SettingsTop(canvas.Height());
            const int columnWidth = SettingColumnWidth(windowWidth);
            canvas.SetFont(24, true);
            for (int column = 0; column < SettingColumns; ++column) {
                const int x = SettingColumnX(windowWidth, column);
                const int rows = column == 0 ? SettingRows : SpeciesSettingRows;
                canvas.Fill({x + 5, top - 48, columnWidth - 10, rows * SettingRowHeight + 48}, PanelColor);
                canvas.WriteCentered(x + columnWidth / 2, top - 40, ColumnTitle(static_cast<std::size_t>(column)),
                                     ColumnColor(static_cast<std::size_t>(column)));
            }
        }

        /// @brief L'encadré des saisons : une carte par saison, avec ses effets, qu'elles soient activées ou non.
        /// @param canvas Image à compléter.
        /// @param seasonLength Nombre de générations d'une saison.
        void DrawSeasonPanel(Canvas& canvas, const int seasonLength) {
            const int windowWidth = canvas.Width();
            const UiRect panel = SeasonPanel(windowWidth, canvas.Height());
            const int columnWidth = SettingColumnWidth(windowWidth);
            canvas.Fill(panel, PanelColor);
            canvas.SetFont(24, true);
            canvas.WriteCentered(panel.x + panel.width / 2, panel.y + 6, "Saisons", LightText);
            canvas.SetFont(16);
            canvas.WriteCentered(panel.x + panel.width / 2, panel.y + 40, SeasonSummary(seasonLength), SoftText);
            int column = 1;
            for (const Season season : Seasons) {
                const UiRect card{SettingColumnX(windowWidth, column++) + 13, panel.y + 66, columnWidth - 26,
                                  panel.height - 74};
                const int centerX = card.x + card.width / 2;
                canvas.Fill(card, SeasonBandColor(season));
                canvas.SetFont(20, true);
                canvas.WriteCentered(centerX, card.y + 8, SeasonName(season), LightText);
                canvas.SetFont(16);
                canvas.WriteCentered(centerX, card.y + 40, SeasonGrowthLabel(season), LightText);
                canvas.WriteCentered(centerX, card.y + 64, SeasonBirthLabel(season), LightText);
            }
        }

        /// @brief Chaque réglage : son nom et sa case de saisie, surlignée quand elle est en cours de saisie.
        /// @param canvas Image à compléter.
        /// @param current Réglages à afficher.
        /// @param editor Saisie en cours.
        void DrawSettingFields(Canvas& canvas, const SimulationSettings& current, const SettingEditor& editor) {
            const int windowWidth = canvas.Width();
            const int windowHeight = canvas.Height();
            canvas.SetFont(18);
            std::array<int, SettingColumns> rows{};
            const auto& fields = SettingFields();
            for (std::size_t i = 0; i < fields.size(); ++i) {
                const SettingField& field = fields[i];
                const int column = static_cast<int>(field.column);
                const int row = rows.at(field.column)++;
                const UiRect box = ValueBox(windowWidth, windowHeight, column, row);
                canvas.Write(SettingColumnX(windowWidth, column) + 16, box.y + 6, field.label, LightText);

                const bool editing = editor.Field() == i;
                if (editing) {
                    canvas.Fill({box.x - 2, box.y - 2, box.width + 4, box.height + 4}, HighlightColor);
                }
                // Fond bleu : la valeur entière est sélectionnée ; trait : saisie en cours.
                std::string value = editing ? editor.Text() : std::to_string(field.read(current));
                if (editing && !editor.IsSelected()) value += "|";
                canvas.Button(box, value, editing && editor.IsSelected() ? ActiveColor : ButtonColor);
            }
        }

        /// @brief Les préréglages, et la description de celui qui est actif.
        void DrawPresets(Canvas& canvas, const SimulationSettings& current) {
            const int windowWidth = canvas.Width();
            const int windowHeight = canvas.Height();
            // Le préréglage reste surligné tant qu'aucune valeur n'a été modifiée.
            std::string description = "Préréglages : choisissez un scénario, puis ajustez-le si besoin.";
            for (std::size_t i = 0; i < Presets.size(); ++i) {
                const bool active = SameScenario(current, PresetSettings(Presets[i], current.mapWidth, current.mapHeight));
                if (active) description = PresetDescription(Presets[i]);
                canvas.Button(PresetButton(windowWidth, windowHeight, static_cast<int>(i)), PresetName(Presets[i]),
                              active ? ActiveColor : ButtonColor);
            }
            const UiRect firstPreset = PresetButton(windowWidth, windowHeight, 0);
            canvas.WriteCentered(windowWidth / 2, firstPreset.y + firstPreset.height + 10, description, SoftText);
        }

        /// @brief Les boutons des workers, des saisons, du test et de son historique, dans les coins du haut.
        void DrawTestButtons(Canvas& canvas, const SimulationSettings& current, const int benchmarkGenerations,
                             const std::size_t savedTests) {
            const bool workers = current.workersEnabled;
            const UiRect workersButton = WorkersButton(canvas.Width());
            canvas.Button(workersButton, workers ? "Workers : activés" : "Workers : désactivés",
                          workers ? ActiveColor : ButtonColor);
            canvas.WriteCentered(workersButton.x + workersButton.width / 2, workersButton.y + workersButton.height + 6,
                                 "Pour comparer, la carte est reprise", SoftText);
            canvas.Button(SeasonButton(canvas.Width()), SeasonButtonLabel(current.seasonLength),
                          current.seasonLength > 0 ? ActiveColor : ButtonColor);
            canvas.Button(BenchmarkButton(), "Comparer les workers", ConfirmColor);
            canvas.Button(BenchmarkLengthButton(), std::format("Test de {} générations", benchmarkGenerations),
                          ButtonColor);
            canvas.Button(HistoryButton(), std::format("Historique des tests ({})", savedTests), ButtonColor);
        }

        /// @brief Les boutons du bas, l'aide de la saisie et l'avertissement éventuel.
        /// @param canvas Image à compléter.
        /// @param current Réglages affichés.
        /// @param editor Saisie en cours.
        /// @param notice Message à signaler ; vide sinon.
        void DrawFooter(Canvas& canvas, const SimulationSettings& current, const SettingEditor& editor,
                        const std::string_view notice) {
            const int windowWidth = canvas.Width();
            const int windowHeight = canvas.Height();
            const int centerX = windowWidth / 2;
            canvas.SetFont(24, true);
            canvas.Button(ResetButton(windowWidth, windowHeight), "Valeurs par défaut", ButtonColor);
            canvas.Button(StartButton(windowWidth, windowHeight), "Démarrer", ConfirmColor);
            canvas.SetFont(18);
            std::string help = "Cliquez sur une valeur pour la modifier   •   Échap : quitter";
            if (const auto active = editor.Field()) {
                const SettingField& field = SettingFields()[*active];
                help = std::format("De {} à {}   •   Entrée : valider   •   Tab : case suivante   •   Échap : annuler",
                                   field.minimum, field.maximum);
            }
            canvas.WriteCentered(centerX, windowHeight - 37, help, SoftText);
            // Un échec de création passe avant l'avertissement de lenteur.
            const std::string alert = notice.empty() ? MapWarning(current) : std::string{notice};
            if (!alert.empty()) canvas.WriteCentered(centerX, windowHeight - 64, alert, {240, 180, 90});
        }
    }

    void DrawHomeScreen(Canvas& canvas, const SimulationSettings& current, const SettingEditor& editor,
                        const int cellSize, const std::string_view notice, const int benchmarkGenerations,
                        const std::size_t savedTests) {
        DrawBackdrop(canvas, cellSize);
        DrawTitle(canvas);
        DrawColumnPanels(canvas);
        DrawSeasonPanel(canvas, current.seasonLength);
        DrawSettingFields(canvas, current, editor);
        DrawPresets(canvas, current);
        DrawTestButtons(canvas, current, benchmarkGenerations, savedTests);
        DrawFooter(canvas, current, editor, notice);
    }
}
