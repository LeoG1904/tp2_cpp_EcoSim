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

        /// @brief Une carte d'un encadré : un nom, puis ses effets, un par ligne.
        /// @param canvas Image à compléter.
        /// @param card Emplacement de la carte.
        /// @param background Couleur du fond.
        /// @param title Nom de la saison ou du biome.
        /// @param lines Effets à lister.
        void DrawEffectCard(Canvas& canvas, const UiRect card, const Color background, const std::string_view title,
                            const std::span<const std::string> lines) {
            const int centerX = card.x + card.width / 2;
            canvas.Fill(card, background);
            canvas.SetFont(18, true);
            canvas.WriteCentered(centerX, card.y + 8, title, LightText);
            canvas.SetFont(15);
            int y = card.y + 38;
            for (const std::string& line : lines) {
                canvas.WriteCentered(centerX, y, line, LightText);
                y += 23;
            }
        }

        /// @brief Le rectangle d'une carte, parmi count cartes alignées sous le bouton et la phrase d'un encadré.
        UiRect CardArea(const UiRect panel, const int index, const int count) {
            constexpr int gap{8};
            const int cardWidth = (panel.width - gap * (count + 1)) / count;
            return {panel.x + gap + index * (cardWidth + gap), panel.y + 68, cardWidth, panel.height - 76};
        }

        /// @brief La couleur du fond de la carte d'un biome.
        Color BiomeCardColor(const Biome biome) {
            if (biome == Biome::Forest) return {32, 60, 42};
            return biome == Biome::Desert ? Color{74, 63, 40} : Color{34, 60, 62};
        }

        /// @brief Les encadrés des saisons et des biomes : leur bouton, puis une carte par saison ou par biome.
        void DrawNaturePanels(Canvas& canvas, const SimulationSettings& current) {
            const int windowWidth = canvas.Width();
            const int windowHeight = canvas.Height();
            const UiRect seasons = SeasonPanel(windowWidth, windowHeight);
            const UiRect biomes = BiomePanel(windowWidth, windowHeight);
            canvas.Fill(seasons, PanelColor);
            canvas.Fill(biomes, PanelColor);
            canvas.SetFont(18);
            canvas.Button(SeasonButton(windowWidth, windowHeight), SeasonButtonLabel(current.seasonLength),
                          current.seasonLength > 0 ? ActiveColor : ButtonColor);
            canvas.Button(BiomeButton(windowWidth, windowHeight), BiomeButtonLabel(current.biomesEnabled),
                          current.biomesEnabled ? ActiveColor : ButtonColor);
            canvas.SetFont(15);
            canvas.WriteCentered(seasons.x + seasons.width / 2, seasons.y + 46, SeasonSummary(current.seasonLength),
                                 SoftText);
            canvas.WriteCentered(biomes.x + biomes.width / 2, biomes.y + 46, BiomeSummary(current.biomesEnabled),
                                 SoftText);
            int index = 0;
            for (const Season season : Seasons) {
                const std::array<std::string, 2> lines{SeasonGrowthLabel(season), SeasonBirthLabel(season)};
                DrawEffectCard(canvas, CardArea(seasons, index++, static_cast<int>(Seasons.size())),
                               SeasonBandColor(season), SeasonName(season), lines);
            }
            index = 0;
            for (const Biome biome : SpecialBiomes) {
                DrawEffectCard(canvas, CardArea(biomes, index++, static_cast<int>(SpecialBiomes.size())),
                               BiomeCardColor(biome), BiomeName(biome), BiomeLabels(biome));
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

        /// @brief Les préréglages, et la description de celui qui est actif ; à leur gauche, le bouton de l'île.
        void DrawPresets(Canvas& canvas, const SimulationSettings& current) {
            const int windowWidth = canvas.Width();
            const int windowHeight = canvas.Height();
            canvas.Button(IslandButton(windowWidth, windowHeight), IslandButtonLabel(current.islandEnabled),
                          current.islandEnabled ? ActiveColor : ButtonColor);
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

        /// @brief Les boutons des workers, du test et de son historique, dans les coins du haut.
        void DrawTestButtons(Canvas& canvas, const SimulationSettings& current, const int benchmarkGenerations,
                             const std::size_t savedTests) {
            const bool workers = current.workersEnabled;
            const UiRect workersButton = WorkersButton(canvas.Width());
            canvas.Button(workersButton, workers ? "Workers : activés" : "Workers : désactivés",
                          workers ? ActiveColor : ButtonColor);
            canvas.WriteCentered(workersButton.x + workersButton.width / 2, workersButton.y + workersButton.height + 6,
                                 "Pour comparer, la carte est reprise", SoftText);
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
        DrawNaturePanels(canvas, current);
        DrawSettingFields(canvas, current, editor);
        DrawPresets(canvas, current);
        DrawTestButtons(canvas, current, benchmarkGenerations, savedTests);
        DrawFooter(canvas, current, editor, notice);
    }
}
