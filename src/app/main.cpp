/**
 * @file
 * @brief Point d'entrée : assemble les objets et fait tourner la boucle principale.
 */
import std;
import ecosim.application;
import ecosim.window;
import ecosim.win32_input;
import ecosim.render;

/// @brief Crée la fenêtre et les objets, puis traite une image à chaque tour jusqu'à la fermeture.
/// @return 0 à la fin normale du programme.
int main() {
    // Taille d'une case en pixels ; la carte s'adapte à la taille de l'écran
    constexpr int CellSize{40};

    // La fenêtre prend la taille de l'écran : on l'ouvre avant de dimensionner la carte
    ecosim::Win32Window window{"EcoSim"};
    // Les bilans des tests des workers sont lus au lancement et gardés dans un fichier
    ecosim::BenchmarkHistory history{ecosim::DefaultHistoryFile()};
    ecosim::UiController controller{window.Width(), window.Height(), CellSize, &history};
    ecosim::Win32Input input{window, controller};
    ecosim::Win32Renderer renderer{window, controller, CellSize};
    ecosim::Application application{input, renderer, window.Width() / CellSize,
                                    window.Height() / CellSize, std::random_device{}(), &history};

    auto previousFrame = std::chrono::steady_clock::now();
    while (window.ProcessEvents()) {
        const auto now = std::chrono::steady_clock::now();
        const double elapsed = std::chrono::duration<double>(now - previousFrame).count();
        previousFrame = now;
        if (!application.RunFrame(elapsed)) break;
    }
    return 0;
}
