/**
 * @file
 * @brief La position des éléments, partagée par le dessin et la détection des clics.
 */
export module ecosim.layout;

import std;
export import ecosim.chart;
import ecosim.species;

export namespace ecosim {
    /// @brief Un rectangle de l'écran, en pixels.
    /// @ingroup interface
    struct UiRect {
        /// @brief Bord gauche.
        int x;
        /// @brief Bord haut.
        int y;
        /// @brief Largeur.
        int width;
        /// @brief Hauteur.
        int height;

        /// @brief Vrai si le point est dans le rectangle.
        [[nodiscard]] bool Contains(const int px, const int py) const {
            return px >= x && px < x + width && py >= y && py < y + height;
        }
    };

    /// @brief Bouton « Courbes ».
    [[nodiscard]] UiRect GraphButton(const int windowWidth) { return {windowWidth - 230, 54, 210, 36}; }
    /// @brief Bouton « Recommencer ».
    [[nodiscard]] UiRect RestartButton(const int windowWidth) { return {windowWidth - 230, 8, 210, 36}; }
    /// @brief Bouton « Retour » des graphiques.
    [[nodiscard]] UiRect BackButton() { return {20, 20, 110, 36}; }
    /// @brief Bouton de changement de vue 2D ou 3D.
    [[nodiscard]] UiRect ViewButton(const int width) { return {width - 230, 192, 210, 36}; }
    /// @brief Bouton « Recentrer » de la carte, en 2D comme en 3D.
    [[nodiscard]] UiRect RecenterButton(const int width) { return {width - 230, 238, 210, 36}; }
    /// @brief Bouton d'ajout d'un animal, un par espèce : deux par ligne sous « Recentrer ».
    ///
    /// Ils tiennent au-dessus du panneau d'une case sur un écran de 720 pixels de haut.
    [[nodiscard]] UiRect AddAnimalButton(const int width, const int index) {
        return {width - 230 + index % 2 * 108, 292 + index / 2 * 46, 102, 36};
    }
    /// @brief Bouton qui ouvre le menu des pouvoirs divins, à gauche des boutons d'ajout.
    ///
    /// Placé sous eux, il passerait sous le panneau d'une case sur un écran de 720 pixels de haut.
    [[nodiscard]] UiRect PowerMenuButton(const int width) { return {width - 448, 292, 210, 36}; }
    /// @brief Choix d'un pouvoir divin (ecosim::GodPower) dans le menu ouvert : un par ligne sous son bouton, dans l'ordre de GodPowers.
    [[nodiscard]] UiRect PowerMenuItem(const int width, const int index) {
        const UiRect header = PowerMenuButton(width);
        return {header.x, header.y + header.height + 2 + index * 36, header.width, 34};
    }
    /// @brief Bouton qui active ou coupe les workers, en haut à droite de l'accueil.
    [[nodiscard]] UiRect WorkersButton(const int width) { return {width - 300, 20, 280, 40}; }
    /// @brief Bouton qui lance le test des workers, en haut à gauche de l'accueil.
    [[nodiscard]] UiRect BenchmarkButton() { return {20, 20, 280, 40}; }
    /// @brief Bouton qui change la durée du test des workers.
    [[nodiscard]] UiRect BenchmarkLengthButton() { return {20, 66, 280, 34}; }
    /// @brief Bouton qui ouvre l'historique des tests des workers, sous le choix de la durée.
    [[nodiscard]] UiRect HistoryButton() { return {20, 106, 280, 34}; }
    /// @brief Première ligne de la liste des tests de l'historique, en pixels depuis le haut de l'écran.
    inline constexpr int HistoryListTop{130};
    /// @brief Hauteur d'une ligne de la liste des tests, intervalle compris.
    inline constexpr int HistoryRowStep{38};
    /// @brief Nombre de lignes de la liste des tests qui tiennent à l'écran.
    [[nodiscard]] int HistoryVisibleRows(const int height) {
        const int rows = (height - HistoryListTop - 50) / HistoryRowStep;
        return rows > 1 ? rows : 1;
    }
    /// @brief Ligne de la liste des tests de l'historique.
    /// @param width Largeur de l'écran.
    /// @param row Rang de la ligne affichée, 0 pour la première.
    [[nodiscard]] UiRect HistoryRowRect(const int width, const int row) {
        return {20, HistoryListTop + row * HistoryRowStep, width - 40, 34};
    }
    /// @brief Bouton « Menu » du bilan du test des workers.
    [[nodiscard]] UiRect BenchmarkMenuButton(const int width) { return {width - 190, 54, 170, 36}; }
    /// @brief Emplacement d'une courbe du test : la latence en haut sur toute la largeur, puis le temps cumulé et les animaux côte à côte.
    /// @param width Largeur de l'écran.
    /// @param height Hauteur de l'écran.
    /// @param index 0 pour la latence, 1 pour le temps cumulé, 2 pour les animaux.
    [[nodiscard]] UiRect BenchmarkChart(const int width, const int height, const int index) {
        constexpr int top{336};
        constexpr int gap{10};
        const int available = height - top - 12 - gap;
        const int first = available * 55 / 100;
        if (index == 0) return {20, top, width - 40, first};
        const int half = (width - 40 - gap) / 2;
        return {20 + (index - 1) * (half + gap), top + first + gap, half, available - first};
    }
    /// @brief Colonnes de l'accueil : le terrain, puis une par espèce.
    inline constexpr int SettingColumns{1 + static_cast<int>(SpeciesCount)};
    /// @brief Nombre de lignes de réglages.
    inline constexpr int SettingRows{8};
    /// @brief Hauteur d'une ligne de réglage.
    inline constexpr int SettingRowHeight{36};
    /// @brief Nombre de lignes de réglages d'une espèce ; les saisons et les biomes sont présentés en dessous.
    inline constexpr int SpeciesSettingRows{3};
    /// @brief Largeur d'une colonne de réglages.
    [[nodiscard]] int SettingColumnWidth(const int width) {
        const int available = (width - 40) / SettingColumns;
        return available < 390 ? available : 390;
    }
    /// @brief Position horizontale d'une colonne.
    [[nodiscard]] int SettingColumnX(const int width, const int column) {
        const int columnWidth = SettingColumnWidth(width);
        return width / 2 - columnWidth * SettingColumns / 2 + column * columnWidth;
    }
    /// @brief Position verticale de la première ligne.
    [[nodiscard]] int SettingsTop(const int height) {
        const int centered = height / 2 - 150;
        return centered > 170 ? centered : 170;
    }
    /// @brief Case de saisie d'un réglage.
    [[nodiscard]] UiRect ValueBox(const int width, const int height, const int column, const int row) {
        return {SettingColumnX(width, column) + SettingColumnWidth(width) - 82,
                SettingsTop(height) + row * SettingRowHeight, 66, 32};
    }
    /// @brief Encadré des saisons : leur bouton et leurs effets, sous les deux premières colonnes d'espèces.
    [[nodiscard]] UiRect SeasonPanel(const int width, const int height) {
        const int top = SettingsTop(height) + SpeciesSettingRows * SettingRowHeight + 12;
        return {SettingColumnX(width, 1) + 5, top, 2 * SettingColumnWidth(width) - 10,
                SettingsTop(height) + SettingRows * SettingRowHeight - top};
    }
    /// @brief Encadré des biomes, à droite de celui des saisons.
    [[nodiscard]] UiRect BiomePanel(const int width, const int height) {
        const UiRect seasons = SeasonPanel(width, height);
        return {seasons.x + 2 * SettingColumnWidth(width), seasons.y, seasons.width, seasons.height};
    }
    /// @brief Bouton qui change la durée des saisons, en tête de leur encadré.
    [[nodiscard]] UiRect SeasonButton(const int width, const int height) {
        const UiRect panel = SeasonPanel(width, height);
        return {panel.x + panel.width / 2 - 140, panel.y + 8, 280, 32};
    }
    /// @brief Bouton qui active ou coupe les biomes, en tête de leur encadré.
    [[nodiscard]] UiRect BiomeButton(const int width, const int height) {
        const UiRect panel = BiomePanel(width, height);
        return {panel.x + panel.width / 2 - 140, panel.y + 8, 280, 32};
    }
    /// @brief Bouton qui fait de la carte une île ou non, sous la colonne du terrain, sur la ligne des préréglages.
    [[nodiscard]] UiRect IslandButton(const int width, const int height) {
        return {SettingColumnX(width, 0) + 5, SettingsTop(height) + SettingRows * SettingRowHeight + 16,
                SettingColumnWidth(width) - 10, 38};
    }
    /// @brief Bouton d'un préréglage.
    [[nodiscard]] UiRect PresetButton(const int width, const int height, const int index) {
        return {width / 2 - 316 + index * 216, SettingsTop(height) + SettingRows * SettingRowHeight + 16,
                200, 38};
    }
    /// @brief Bouton « Démarrer ».
    [[nodiscard]] UiRect StartButton(const int width, const int height) {
        return {width / 2 - 10, SettingsTop(height) + SettingRows * SettingRowHeight + 96, 300, 54};
    }
    /// @brief Bouton « Valeurs par défaut ».
    [[nodiscard]] UiRect ResetButton(const int width, const int height) {
        return {width / 2 - 290, SettingsTop(height) + SettingRows * SettingRowHeight + 96, 260, 54};
    }
    /// @brief Bouton « Pause » de la carte ou des graphiques.
    [[nodiscard]] UiRect PauseButton(const int width, const bool graph) {
        return graph ? UiRect{width - 350, 54, 150, 36} : UiRect{width - 230, 100, 210, 36};
    }
    /// @brief Bouton « Génération +1 ».
    [[nodiscard]] UiRect NextButton(const int width, const bool graph) {
        return graph ? UiRect{width - 190, 54, 170, 36} : UiRect{width - 230, 146, 210, 36};
    }
    /// @brief Bouton « Menu » de la confirmation.
    [[nodiscard]] UiRect ExitMenuButton(const int width, const int height) {
        return {width / 2 - 220, height / 2 + 45, 140, 40};
    }
    /// @brief Bouton « Quitter » de la confirmation.
    [[nodiscard]] UiRect ExitQuitButton(const int width, const int height) {
        return {width / 2 - 65, height / 2 + 45, 130, 40};
    }
    /// @brief Bouton « Annuler » de la confirmation.
    [[nodiscard]] UiRect ExitCancelButton(const int width, const int height) {
        return {width / 2 + 80, height / 2 + 45, 140, 40};
    }
    /// @brief Panneau d'information d'une case.
    [[nodiscard]] UiRect CellPanel(const int width, const int height, const bool onLeft) {
        return {onLeft ? 20 : width - 480, height - 330, 460, 310};
    }
    /// @brief Bouton de fermeture du panneau.
    [[nodiscard]] UiRect CellPanelClose(const UiRect panel) {
        return {panel.x + panel.width - 40, panel.y + 8, 32, 28};
    }
    /// @brief Case à cocher d'une statistique.
    [[nodiscard]] UiRect MetricChip(const int width, const int index) {
        const int available = (width - 40) / static_cast<int>(MetricCount);
        const int step = available < 190 ? available : 190;
        return {20 + index * step, 112, step - 8, 34};
    }
    /// @brief Case à cocher d'une espèce.
    [[nodiscard]] UiRect SpeciesChip(const int index) { return {20 + index * 180, 154, 172, 34}; }
    /// @brief Bouton « total ou par génération ».
    [[nodiscard]] UiRect CumulativeButton() {
        return {SpeciesChip(static_cast<int>(SpeciesCount)).x + 24, 154, 280, 34};
    }
    /// @brief Bouton qui passe des populations à l'évolution des gènes.
    [[nodiscard]] UiRect GeneButton() {
        return {CumulativeButton().x + CumulativeButton().width + 12, 154, 200, 34};
    }
    /// @brief Zone réservée aux graphiques.
    [[nodiscard]] UiRect ChartArea(const int width, const int height) {
        return {20, 204, width - 40, height - 220};
    }
    /// @brief Emplacement d'un graphique dans la grille.
    [[nodiscard]] UiRect ChartPanel(const int width, const int height, const int index, const int count) {
        const UiRect area = ChartArea(width, height);
        const int columns = count <= 2 ? 1 : count <= 4 ? 2 : 3;
        const int rows = (count + columns - 1) / columns;
        constexpr int gap{12};
        const int panelWidth = (area.width - gap * (columns - 1)) / columns;
        const int panelHeight = (area.height - gap * (rows - 1)) / rows;
        return {area.x + index % columns * (panelWidth + gap),
                area.y + index / columns * (panelHeight + gap), panelWidth, panelHeight};
    }
    /// @brief Zone de tracé d'un graphique.
    [[nodiscard]] UiRect ChartPlot(const UiRect panel) {
        return {panel.x + 70, panel.y + 64, panel.width - 88, panel.height - 92};
    }
}
