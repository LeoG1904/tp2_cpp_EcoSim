/**
 * @file
 * @brief La fenêtre Windows en plein écran.
 */
export module ecosim.window;

import std;

export namespace ecosim {
    /// @brief La fenêtre de l'application, détruite automatiquement avec l'objet.
    /// @ingroup affichage
    class Win32Window {
    public:
        /// @brief Ouvre une fenêtre de la taille de l'écran.
        /// @throws std::runtime_error si la création échoue.
        explicit Win32Window(std::string_view title);
        ~Win32Window();

        Win32Window(const Win32Window&) = delete;
        Win32Window& operator=(const Win32Window&) = delete;

        /// @brief Un message de touche enfoncée.
        struct KeyPress {
            /// @brief Code Windows de la touche.
            int code;
            /// @brief Vrai pour les répétitions envoyées tant que la touche reste enfoncée.
            bool repeated;
        };

        /// @brief Un appui sur le bouton gauche, à l'endroit où il a eu lieu.
        struct Click {
            /// @brief Abscisse dans la fenêtre, en pixels.
            int x;
            /// @brief Ordonnée dans la fenêtre, en pixels.
            int y;
        };

        /// @brief Largeur, en pixels.
        [[nodiscard]] int Width() const noexcept;
        /// @brief Hauteur, en pixels.
        [[nodiscard]] int Height() const noexcept;
        /// @brief Traite les messages de Windows.
        /// @return Faux quand la fenêtre est fermée.
        bool ProcessEvents();
        /// @brief Vrai si la fenêtre est au premier plan.
        [[nodiscard]] bool HasFocus() const;
        /// @brief Les touches enfoncées depuis le dernier appel, reçues seulement quand la fenêtre a le focus.
        std::vector<KeyPress> TakeKeys();
        /// @brief Le plus ancien clic pas encore lu, le cas échéant. Les suivants attendent les appels d'après.
        std::optional<Click> TakeClick();
        /// @brief Les crans de molette depuis le dernier appel.
        int TakeWheel();
        /// @brief Identifiant Windows de la fenêtre.
        void* Handle() const noexcept;

        /// @brief Ce que la fenêtre reçoit entre deux lectures.
        struct Events {
            /// @brief Messages de touche, dans l'ordre d'arrivée.
            std::vector<KeyPress> keys;
            /// @brief Clics gauches pas encore lus, du plus ancien au plus récent.
            std::deque<Click> clicks;
            /// @brief Mouvement de molette accumulé.
            int wheelDelta{0};
        };

    private:
        /// @brief Largeur de la fenêtre, en pixels.
        int width{0};
        /// @brief Hauteur de la fenêtre, en pixels.
        int height{0};
        /// @brief Identifiant Windows de la fenêtre.
        void* handle{};
        /// @brief Vrai après la demande de fermeture.
        bool closed{false};
        /// @brief Messages reçus et pas encore lus.
        Events events;
    };
}
