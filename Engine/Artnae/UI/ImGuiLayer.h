#pragma once

#include <Window/Window.h>

#include <memory>
#include <string>

namespace Artnae::UI
{
    struct Configuration
    {
        bool EnableDocking = true;
        bool EnableKeyboardNavigation = true;
    };

    // Owns ImGui and its SDL3/OpenGL3 backends; borrows the Window and its current GL context.
    class ImGuiLayer
    {
    public:
        ImGuiLayer();
        ~ImGuiLayer();

        ImGuiLayer(const ImGuiLayer&) = delete;
        ImGuiLayer& operator=(const ImGuiLayer&) = delete;

        [[nodiscard]] bool Initialize(
            Window& window,
            Configuration configuration = {},
            std::string* error = nullptr);
        void Shutdown() noexcept;
        [[nodiscard]] bool ProcessEvent(const NativeWindowEvent& event) noexcept;
        [[nodiscard]] bool BeginFrame() noexcept;
        [[nodiscard]] bool EndFrame() noexcept;

        [[nodiscard]] bool IsInitialized() const noexcept;
        [[nodiscard]] bool IsFrameActive() const noexcept;
        [[nodiscard]] bool WantCaptureMouse() const noexcept;
        [[nodiscard]] bool WantCaptureKeyboard() const noexcept;

    private:
        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };
}
