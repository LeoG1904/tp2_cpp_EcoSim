/**
 * @file
 * @brief Dessin des compteurs et des boutons.
 */
module ecosim.render;

import std;
import ecosim.layout;
import ecosim.species;

namespace ecosim {
    void DrawHud(Canvas& canvas, const SimulationSnapshot& simulation, const PlaybackState& playback,
                 const bool threeD, const std::optional<AnimalKind> placing) {
        const int width = canvas.Width();
        const std::string help = threeD
            ? "clic droit : tourner ; molette : zoom ; clic : détails d'une case"
            : "clic droit : déplacer ; molette : zoom ; clic : détails d'une case";
        std::string status;
        if (simulation.IsFinished()) status = "Fin de la simulation : plus aucun animal";
        else if (playback.paused) {
            status = std::format("En pause   Vitesse x{}   (flèche droite ou haut : avancer ; {})",
                                 playback.speed, help);
        } else {
            status = std::format("Vitesse x{}   (Tab ou touches 1 à 4 : x1 x2 x5 x10 ; {})",
                                 playback.speed, help);
        }
        if (placing) {
            status = std::format("Ajout : {} — cliquez sur une prairie pour placer un animal "
                                 "(Échap ou le même bouton pour terminer)",
                                 SpeciesOf(*placing).name);
        }
        // Pendant le test, le bandeau dit où il en est : la pause, la vitesse et les ajouts sont verrouillés.
        if (playback.benchmark) {
            status = std::format("{}   ({})", BenchmarkStatus(*playback.benchmark, simulation.generation), help);
        }
        std::string counts = std::format("Génération {}", simulation.generation);
        if (const std::optional<Season> season = simulation.history.back().season) {
            counts += std::format("   {}", SeasonName(*season));
        }
        for (const SpeciesInfo& species : SpeciesCatalog()) {
            counts += std::format("   {} {}", species.pluralName, simulation.Count(species.kind));
        }
        // Sur une prairie enneigée, le texte blanc ne se lirait plus : avec les saisons, il est cerné de sombre.
        const bool outlined = simulation.history.back().season.has_value();
        const auto line = [&](const int y, const std::string_view text) {
            constexpr Color outline{20, 28, 34};
            constexpr std::array<std::pair<int, int>, 4> offsets{{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}};
            if (outlined) {
                for (const auto& [dx, dy] : offsets) canvas.Write(10 + dx, y + dy, text, outline);
            }
            canvas.Write(10, y, text, WhiteText);
        };
        line(10, counts);
        line(30, status);
        const std::string threads = playback.threadsUsed > 1
            ? std::format("threads sollicités : {} sur {}", playback.threadsUsed, playback.threadsAvailable)
            : std::string{"un seul thread"};
        line(50, std::format("Calcul d'une génération : {:.1f} ms (moyenne {:.1f} ms sur {})   {}",
                             playback.timing.lastMs, playback.timing.AverageMs(), playback.timing.steps, threads));

        const auto button = [&](const UiRect area, const std::string_view label) {
            canvas.SideButton(area, label, 9);
        };
        button(GraphButton(width), playback.benchmark ? "Courbes du test" : "Courbes");
        button(RestartButton(width), playback.benchmark ? "Relancer le test" : "Recommencer");
        if (!playback.benchmark && !simulation.IsFinished()) {
            button(PauseButton(width, false), playback.paused ? "Reprendre" : "Pause");
            if (playback.paused) button(NextButton(width, false), "Génération +1");
        }
        button(ViewButton(width), threeD ? "Vue 2D" : "Vue 3D");
        button(RecenterButton(width), "Recentrer");
        if (playback.benchmark) return;
        for (const SpeciesInfo& species : SpeciesCatalog()) {
            canvas.Button(AddAnimalButton(width, static_cast<int>(species.kind)), "+ " + species.name,
                          placing == species.kind ? ActiveColor : ButtonColor);
        }
    }
}
