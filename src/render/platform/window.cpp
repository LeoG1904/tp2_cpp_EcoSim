/**
 * @file
 * @brief Création de la fenêtre et réception des messages Windows.
 */
module;

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

module ecosim.window;

import std;

namespace {
    /// @brief Reçoit les messages de Windows : touches, clics, molette et fermeture.
    LRESULT CALLBACK WindowProcedure(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
        // La fenêtre range les messages dans l'objet qui la possède.
        auto* events = reinterpret_cast<ecosim::Win32Window::Events*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (message == WM_KEYDOWN) {
            // Le bit 30 indique que la touche était déjà enfoncée.
            if (events) events->keys.push_back({static_cast<int>(wp), (lp & (1 << 30)) != 0});
            return 0;
        }
        // Chaque appui arrive par un message : aucun n'est perdu, même quand une image est longue à dessiner.
        if (message == WM_LBUTTONDOWN) {
            // Les coordonnées sont signées.
            if (events) events->clicks.push_back({static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))});
            return 0;
        }
        if (message == WM_MOUSEWHEEL) {
            if (events) events->wheelDelta += GET_WHEEL_DELTA_WPARAM(wp);
            return 0;
        }
        if (message == WM_CLOSE) {
            DestroyWindow(hwnd);
            return 0;
        }
        if (message == WM_DESTROY) {
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd, message, wp, lp);
    }
}

namespace ecosim {
    Win32Window::Win32Window(const std::string_view title)
        : width{GetSystemMetrics(SM_CXSCREEN)}, height{GetSystemMetrics(SM_CYSCREEN)} {
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        // Windows attend un texte terminé par un zéro : une string_view n'en garantit pas.
        const std::string name{title};
        WNDCLASSW windowClass{};
        windowClass.lpfnWndProc = WindowProcedure;
        windowClass.hInstance = instance;
        windowClass.lpszClassName = L"EcoSimWindow";
        windowClass.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        RegisterClassW(&windowClass);
        handle = CreateWindowExA(0, "EcoSimWindow", name.c_str(), WS_POPUP | WS_VISIBLE,
                                 0, 0, width, height, nullptr, nullptr, instance, nullptr);
        if (!handle) throw std::runtime_error{"Impossible de créer la fenêtre EcoSim"};
        SetWindowLongPtrW(static_cast<HWND>(handle), GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(&events));
    }

    Win32Window::~Win32Window() {
        const auto hwnd = static_cast<HWND>(handle);
        if (hwnd && IsWindow(hwnd)) DestroyWindow(hwnd);
    }

    int Win32Window::Width() const noexcept { return width; }
    int Win32Window::Height() const noexcept { return height; }
    void* Win32Window::Handle() const noexcept { return handle; }

    bool Win32Window::ProcessEvents() {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) closed = true;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        return !closed;
    }

    bool Win32Window::HasFocus() const {
        return GetForegroundWindow() == static_cast<HWND>(handle);
    }

    std::vector<Win32Window::KeyPress> Win32Window::TakeKeys() {
        return std::exchange(events.keys, {});
    }

    std::optional<Win32Window::Click> Win32Window::TakeClick() {
        if (events.clicks.empty()) return std::nullopt;
        const Click click = events.clicks.front();
        events.clicks.pop_front();
        return click;
    }

    int Win32Window::TakeWheel() {
        // Les pavés tactiles envoient des fractions de cran : le reste est conservé.
        const int notches = events.wheelDelta / WHEEL_DELTA;
        events.wheelDelta -= notches * WHEEL_DELTA;
        return notches;
    }
}
