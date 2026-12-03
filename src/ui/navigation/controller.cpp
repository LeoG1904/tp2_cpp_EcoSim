/**
 * @file
 * @brief Traitement des entrées de chaque écran.
 */
module ecosim.controller;

import std;
import ecosim.layout;
import ecosim.species;

namespace ecosim {
    UiController::UiController(const int width, const int height, const int cellSize,
                               const BenchmarkHistory* history)
        : width{width}, height{height}, mapWidth{std::max(MinMapSize, width / cellSize)},
          mapHeight{std::max(MinMapSize, height / cellSize)}, history{history}, camera{mapWidth, mapHeight},
          flat{mapWidth, mapHeight, {width, height}} {}

    const FlatView& UiController::Flat() const noexcept { return flat; }

    void UiController::PrepareViews(const SimulationSettings& settings) {
        if (settings.mapWidth == mapWidth && settings.mapHeight == mapHeight) return;
        mapWidth = settings.mapWidth;
        mapHeight = settings.mapHeight;
        camera = OrbitCamera{mapWidth, mapHeight};
        flat = FlatView{mapWidth, mapHeight, {width, height}};
    }

    bool UiController::IsExitDialogOpen() const noexcept { return exitDialogOpen; }
    bool UiController::IsShowingStats() const noexcept { return showingStats; }
    bool UiController::IsBenchmarking() const noexcept { return benchmarking; }
    int UiController::BenchmarkGenerations() const noexcept { return BenchmarkLengths[benchmarkLength]; }
    void UiController::ShowStats() { showingStats = true; }
    bool UiController::IsShowingHistory() const noexcept { return showingHistory; }
    std::optional<std::size_t> UiController::OpenedRecord() const noexcept { return openedRecord; }
    std::size_t UiController::HistoryScroll() const noexcept { return historyScroll; }
    const BenchmarkHistory* UiController::History() const noexcept { return history; }
    bool UiController::IsShowing3D() const noexcept { return showing3D; }
    const SettingEditor& UiController::Editor() const noexcept { return editor; }
    const ChartSelection& UiController::Charts() const noexcept { return charts; }
    const OrbitCamera& UiController::Camera() const noexcept { return camera; }
    std::optional<PointerPosition> UiController::Pointer() const noexcept { return pointer; }
    std::optional<Position> UiController::SelectedCell() const noexcept { return selectedCell; }
    std::optional<AnimalKind> UiController::PlacingKind() const noexcept {
        if (const auto* kind = tool ? std::get_if<AnimalKind>(&*tool) : nullptr) return *kind;
        return std::nullopt;
    }
    std::optional<GodPower> UiController::CastingPower() const noexcept {
        if (const auto* power = tool ? std::get_if<GodPower>(&*tool) : nullptr) return *power;
        return std::nullopt;
    }
    std::optional<PowerCast> UiController::Cast() const noexcept { return cast; }
    bool UiController::IsPowerMenuOpen() const noexcept { return powerMenuOpen; }
    std::optional<AnimalPlacement> UiController::Placement() const noexcept { return placement; }

    bool UiController::IsCellPanelOnLeft() const {
        if (!selectedCell) return false;
        if (!showing3D) return flat.ScreenX(selectedCell->x + 0.5) >= width / 2;
        const auto centre = camera.Project({selectedCell->x + 0.5, 0.0, selectedCell->y + 0.5},
                                           {width, height});
        return centre && centre->x >= width / 2;
    }

    UiAction UiController::Handle(const RawInput& input, const bool isHomeScreen, const bool paused,
                                  SimulationSettings& settings, const World* world) {
        pointer = input.pointer;
        placement.reset();
        cast.reset();
        // L'historique des tests prend toutes les entrées de l'accueil : ni saisie, ni réglage, et Échap le ferme.
        if (isHomeScreen && showingHistory) {
            HandleHistory(input);
            return UiAction::None;
        }
        if (isHomeScreen) Type(input.typed, settings);
        if (!isHomeScreen && !showingStats && !exitDialogOpen) MoveCamera(input);
        else dragOrigin.reset();

        if (input.escape) {
            // Échap referme d'abord le menu des pouvoirs.
            if (!isHomeScreen && powerMenuOpen) {
                powerMenuOpen = false;
                return UiAction::None;
            }
            // Quand un outil est tenu sur la carte, Échap le repose au lieu d'ouvrir la confirmation.
            if (!isHomeScreen && tool && !exitDialogOpen && !showingStats) {
                tool.reset();
                return UiAction::None;
            }
            if (!isHomeScreen) {
                exitDialogOpen = !exitDialogOpen;
                return exitDialogOpen ? UiAction::None : UiAction::CancelExit;
            }
            // Pendant une saisie, Échap annule au lieu de quitter.
            if (!editor.Field()) return UiAction::Quit;
            editor.Cancel();
            return UiAction::None;
        }
        // Pendant le test, la pause et la vitesse sont verrouillées.
        if (!isHomeScreen && !exitDialogOpen && !benchmarking) {
            if (input.space) return UiAction::TogglePause;
            if (input.tab) return UiAction::CycleSpeed;
            if (paused && (input.right || input.up)) return UiAction::NextGeneration;
        }
        if (!input.click) return UiAction::None;
        if (exitDialogOpen) return ClickExitDialog(*input.click);
        if (isHomeScreen) return ClickHome(*input.click, settings);
        return ClickSimulation(*input.click, paused, world);
    }

    void UiController::HandleHistory(const RawInput& input) {
        const std::size_t count = history ? history->Records().size() : 0;
        const auto rows = static_cast<std::size_t>(HistoryVisibleRows(height));
        const auto close = [this] {
            if (openedRecord) openedRecord.reset();
            else showingHistory = false;
        };
        if (input.escape) {
            close();
            return;
        }
        // La molette fait défiler la liste : vers l'avant, vers les tests plus récents.
        if (!openedRecord && input.wheel != 0) {
            const std::size_t furthest = count > rows ? count - rows : 0;
            const long long moved = static_cast<long long>(historyScroll) - input.wheel;
            historyScroll = static_cast<std::size_t>(std::clamp<long long>(moved, 0, static_cast<long long>(furthest)));
        }
        if (!input.click) return;
        if (BackButton().Contains(input.click->x, input.click->y)) {
            close();
            return;
        }
        if (openedRecord) return;
        // La première ligne est le test le plus récent, à la fin de la liste des bilans.
        const std::size_t shown = std::min(rows, count - std::min(count, historyScroll));
        for (std::size_t row = 0; row < shown; ++row) {
            if (HistoryRowRect(width, static_cast<int>(row)).Contains(input.click->x, input.click->y)) {
                openedRecord = count - 1 - (historyScroll + row);
                return;
            }
        }
    }

    void UiController::Type(const std::span<const KeyStroke> typed, SimulationSettings& settings) {
        for (const KeyStroke& key : typed) {
            const auto field = editor.Field();
            if (!field) return;
            switch (key.kind) {
                case KeyStroke::Kind::Digit: editor.Type(key.digit); break;
                case KeyStroke::Kind::Erase: editor.Erase(); break;
                case KeyStroke::Kind::Confirm: editor.Commit(settings); break;
                case KeyStroke::Kind::Next:
                    editor.Commit(settings);
                    editor.Begin((*field + 1) % SettingFields().size(), settings);
                    break;
            }
        }
    }

    void UiController::MoveCamera(const RawInput& input) {
        if (input.wheel != 0) {
            if (showing3D) camera.Zoom(input.wheel);
            else if (input.pointer) flat.Zoom(input.wheel, {input.pointer->x, input.pointer->y});
        }
        if (!input.rotating || !input.pointer) {
            dragOrigin.reset();
            return;
        }
        // La carte suit la souris : glisser vers le bas fait passer la caméra au-dessus.
        if (dragOrigin && showing3D) {
            constexpr double radiansPerPixel{0.006};
            camera.Rotate((dragOrigin->x - input.pointer->x) * radiansPerPixel,
                          (input.pointer->y - dragOrigin->y) * radiansPerPixel);
        } else if (dragOrigin) {
            flat.Pan(input.pointer->x - dragOrigin->x, input.pointer->y - dragOrigin->y);
        }
        dragOrigin = input.pointer;
    }

    UiAction UiController::ClickHome(const PointerPosition mouse, SimulationSettings& settings) {
        const auto& fields = SettingFields();
        std::array<int, SettingColumns> rows{};
        for (std::size_t i = 0; i < fields.size(); ++i) {
            const int column = static_cast<int>(fields[i].column);
            const int row = rows.at(fields[i].column)++;
            if (!ValueBox(width, height, column, row).Contains(mouse.x, mouse.y)) continue;
            if (editor.Field() != i) {
                editor.Commit(settings);
                editor.Begin(i, settings);
            }
            return UiAction::None;
        }
        // Un clic en dehors des cases valide la saisie en cours.
        editor.Commit(settings);
        for (std::size_t i = 0; i < Presets.size(); ++i) {
            if (PresetButton(width, height, static_cast<int>(i)).Contains(mouse.x, mouse.y)) {
                // Un préréglage décrit une partie : le choix des workers, lui, est conservé.
                const bool workers = settings.workersEnabled;
                settings = PresetSettings(Presets[i], settings.mapWidth, settings.mapHeight);
                settings.workersEnabled = workers;
                return UiAction::None;
            }
        }
        if (WorkersButton(width).Contains(mouse.x, mouse.y)) {
            settings.workersEnabled = !settings.workersEnabled;
            return UiAction::None;
        }
        if (IslandButton(width, height).Contains(mouse.x, mouse.y)) {
            settings.islandEnabled = !settings.islandEnabled;
            return UiAction::None;
        }
        if (BiomeButton(width, height).Contains(mouse.x, mouse.y)) {
            settings.biomesEnabled = !settings.biomesEnabled;
            return UiAction::None;
        }
        if (SeasonButton(width, height).Contains(mouse.x, mouse.y)) {
            // La durée suivante de la liste ; une valeur absente de la liste revient au début.
            const auto current = std::ranges::find(SeasonLengths, settings.seasonLength);
            const std::size_t next = current == SeasonLengths.end()
                ? 0 : static_cast<std::size_t>(current - SeasonLengths.begin() + 1) % SeasonLengths.size();
            settings.seasonLength = SeasonLengths[next];
            return UiAction::None;
        }
        if (BenchmarkLengthButton().Contains(mouse.x, mouse.y)) {
            benchmarkLength = (benchmarkLength + 1) % BenchmarkLengths.size();
            return UiAction::None;
        }
        if (history && HistoryButton().Contains(mouse.x, mouse.y)) {
            showingHistory = true;
            openedRecord.reset();
            historyScroll = 0;
            return UiAction::None;
        }
        if (BenchmarkButton().Contains(mouse.x, mouse.y)) {
            selectedCell.reset();
            tool.reset();
            PrepareViews(settings);
            benchmarking = true;
            showingStats = false;
            return UiAction::StartBenchmark;
        }
        if (StartButton(width, height).Contains(mouse.x, mouse.y)) {
            benchmarking = false;
            showingStats = false;
            selectedCell.reset();
            tool.reset();
            PrepareViews(settings);
            return UiAction::StartOrRestart;
        }
        return ResetButton(width, height).Contains(mouse.x, mouse.y)
            ? UiAction::ResetSettings : UiAction::None;
    }

    UiAction UiController::ClickExitDialog(const PointerPosition mouse) {
        if (ExitMenuButton(width, height).Contains(mouse.x, mouse.y)) {
            exitDialogOpen = false;
            showingStats = false;
            benchmarking = false;
            selectedCell.reset();
            tool.reset();
            return UiAction::ReturnHome;
        }
        if (ExitQuitButton(width, height).Contains(mouse.x, mouse.y)) return UiAction::Quit;
        if (ExitCancelButton(width, height).Contains(mouse.x, mouse.y)) {
            exitDialogOpen = false;
            return UiAction::CancelExit;
        }
        return UiAction::None;
    }

    // Les commandes du temps sont communes à la carte et aux statistiques.
    UiAction UiController::ClickSimulation(const PointerPosition mouse, const bool paused,
                                           const World* world) {
        if (benchmarking) return ClickBenchmark(mouse, world);
        // Tout clic referme le menu des pouvoirs ; ClickMap le rouvre ou y lit le choix.
        const bool menuWasOpen = std::exchange(powerMenuOpen, false);
        if (RestartButton(width).Contains(mouse.x, mouse.y)) {
            showingStats = false;
            selectedCell.reset();
            tool.reset();
            return UiAction::StartOrRestart;
        }
        if (PauseButton(width, showingStats).Contains(mouse.x, mouse.y)) return UiAction::TogglePause;
        if (paused && NextButton(width, showingStats).Contains(mouse.x, mouse.y)) {
            return UiAction::NextGeneration;
        }
        if (showingStats) ClickStats(mouse);
        else if (GraphButton(width).Contains(mouse.x, mouse.y)) showingStats = true;
        else return ClickMap(mouse, world, menuWasOpen);
        return UiAction::None;
    }

    UiAction UiController::ClickBenchmark(const PointerPosition mouse, const World* world) {
        if (RestartButton(width).Contains(mouse.x, mouse.y)) {
            showingStats = false;
            selectedCell.reset();
            return UiAction::StartBenchmark;
        }
        if (!showingStats) {
            if (!GraphButton(width).Contains(mouse.x, mouse.y)) return ClickMap(mouse, world, false);
            showingStats = true;
        } else if (BackButton().Contains(mouse.x, mouse.y)) {
            showingStats = false;
        } else if (BenchmarkMenuButton(width).Contains(mouse.x, mouse.y)) {
            showingStats = false;
            benchmarking = false;
            selectedCell.reset();
            return UiAction::ReturnHome;
        }
        return UiAction::None;
    }

    void UiController::ClickStats(const PointerPosition mouse) {
        if (BackButton().Contains(mouse.x, mouse.y)) showingStats = false;
        if (GeneButton().Contains(mouse.x, mouse.y)) charts.genes = !charts.genes;
        // La vue des gènes n'a ni cases à cocher ni cumul.
        for (std::size_t i = 0; !charts.genes && i < MetricCount; ++i) {
            if (MetricChip(width, static_cast<int>(i)).Contains(mouse.x, mouse.y)) {
                charts.metrics[i] = !charts.metrics[i];
            }
        }
        for (const SpeciesInfo& species : SpeciesCatalog()) {
            if (SpeciesChip(static_cast<int>(species.kind)).Contains(mouse.x, mouse.y)) {
                charts.hidden[species.kind] = !charts.hidden[species.kind];
            }
        }
        if (!charts.genes && CumulativeButton().Contains(mouse.x, mouse.y)) {
            charts.cumulative = !charts.cumulative;
        }
    }

    bool UiController::ClickPowerMenu(const PointerPosition mouse, const bool menuWasOpen) {
        if (PowerMenuButton(width).Contains(mouse.x, mouse.y)) {
            powerMenuOpen = !menuWasOpen;
            // Le menu déroulé passerait sous le panneau d'une case.
            selectedCell.reset();
            return true;
        }
        for (std::size_t i = 0; menuWasOpen && i < GodPowers.size(); ++i) {
            if (!PowerMenuItem(width, static_cast<int>(i)).Contains(mouse.x, mouse.y)) continue;
            ToggleTool(GodPowers[i]);
            return true;
        }
        return false;
    }

    bool UiController::ClickAddButton(const PointerPosition mouse) {
        for (const SpeciesInfo& species : SpeciesCatalog()) {
            if (!AddAnimalButton(width, static_cast<int>(species.kind)).Contains(mouse.x, mouse.y)) continue;
            ToggleTool(species.kind);
            return true;
        }
        return false;
    }

    void UiController::ToggleTool(const MapTool chosen) {
        // Un second choix du même outil le repose.
        if (tool == chosen) tool.reset();
        else tool = chosen;
        // Le panneau d'une case gênerait les clics sur la carte.
        selectedCell.reset();
    }

    UiAction UiController::UseTool(const Position cell, const World* world) {
        if (!world || !world->IsInside(cell)) return UiAction::None;
        if (const auto power = CastingPower()) {
            // La foudre peut tomber au bord de l'eau : toute case de la carte convient.
            cast = PowerCast{*power, cell};
            return UiAction::CastPower;
        }
        // Sur l'eau ou un obstacle, on ne place personne.
        if (!world->At(cell).IsAccessible()) return UiAction::None;
        placement = AnimalPlacement{*PlacingKind(), cell};
        return UiAction::AddAnimal;
    }

    UiAction UiController::ClickMap(const PointerPosition mouse, const World* world,
                                    const bool menuWasOpen) {
        // Pendant le test, le menu des pouvoirs et les boutons d'ajout sont absents : leur place montre la carte.
        if (!benchmarking && ClickPowerMenu(mouse, menuWasOpen)) return UiAction::None;
        if (ViewButton(width).Contains(mouse.x, mouse.y)) {
            showing3D = !showing3D;
            return UiAction::None;
        }
        if (RecenterButton(width).Contains(mouse.x, mouse.y)) {
            if (showing3D) camera.Reset();
            else flat.Reset();
            return UiAction::None;
        }
        if (selectedCell) {
            const UiRect panel = CellPanel(width, height, IsCellPanelOnLeft());
            if (panel.Contains(mouse.x, mouse.y)) {
                if (CellPanelClose(panel).Contains(mouse.x, mouse.y)) selectedCell.reset();
                return UiAction::None;
            }
        }
        if (!benchmarking && ClickAddButton(mouse)) return UiAction::None;
        // Un clic à côté du menu déroulé ne fait que le refermer.
        if (menuWasOpen) return UiAction::None;
        // Les bandes autour de la carte ne contiennent pas de case.
        const std::optional<Position> cell = showing3D
            ? camera.PickCell({mouse.x, mouse.y}, {width, height}, world)
            : flat.PickCell({mouse.x, mouse.y});
        if (!cell) return UiAction::None;
        if (tool) return UseTool(*cell, world);
        // Un second clic sur la case choisie ferme le panneau.
        if (selectedCell == cell) selectedCell.reset();
        else selectedCell = cell;
        return UiAction::None;
    }
}
