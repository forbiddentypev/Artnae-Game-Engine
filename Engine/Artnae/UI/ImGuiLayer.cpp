#include "ImGuiLayer.h"

#include <SDL3/SDL.h>
#include <backends/imgui_impl_opengl3.h>
#include <backends/imgui_impl_sdl3.h>
#include <imgui.h>

#include <utility>

namespace Artnae::UI
{
    struct ImGuiLayer::Impl
    {
        SDL_Window* Window = nullptr;
        SDL_GLContext Context = nullptr;
        ImGuiContext* ImGui = nullptr;
        bool PlatformBackendReady = false;
        bool RendererBackendReady = false;
        bool FrameActive = false;
    };

    ImGuiLayer::ImGuiLayer() = default;
    ImGuiLayer::~ImGuiLayer() { Shutdown(); }

    bool ImGuiLayer::Initialize(Window& window, Configuration configuration, std::string* error)
    {
        if (error)
            error->clear();
        if (IsInitialized())
        {
            if (error)
                *error = "ImGui UI layer is already initialized.";
            return false;
        }
        if (!window.IsOpen())
        {
            if (error)
                *error = "UI layer requires an open Window.";
            return false;
        }

        SDL_Window* nativeWindow = static_cast<SDL_Window*>(window.GetNativeHandle());
        SDL_GLContext context = SDL_GL_GetCurrentContext();
        if (!nativeWindow || !context)
        {
            if (error)
                *error = "UI layer requires the renderer's current OpenGL context.";
            return false;
        }
        if (ImGui::GetCurrentContext())
        {
            if (error)
                *error = "An ImGui context is already active; Artnae supports one UI layer per process.";
            return false;
        }

        auto implementation = std::make_unique<Impl>();
        implementation->Window = nativeWindow;
        implementation->Context = context;
        IMGUI_CHECKVERSION();
        implementation->ImGui = ImGui::CreateContext();
        if (!implementation->ImGui)
        {
            if (error)
                *error = "Could not create the ImGui context.";
            return false;
        }

        ImGui::SetCurrentContext(implementation->ImGui);
        ImGuiIO& io = ImGui::GetIO();
        // Editor (or another application layer) may opt into persistence with an owned path.
        io.IniFilename = nullptr;
        if (configuration.EnableDocking)
            io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        if (configuration.EnableKeyboardNavigation)
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        ImGui::StyleColorsDark();

        if (!ImGui_ImplSDL3_InitForOpenGL(nativeWindow, context))
        {
            if (error)
                *error = "Could not initialize the ImGui SDL3 backend.";
            ImGui::DestroyContext(implementation->ImGui);
            return false;
        }
        implementation->PlatformBackendReady = true;
        if (!ImGui_ImplOpenGL3_Init("#version 330"))
        {
            if (error)
                *error = "Could not initialize the ImGui OpenGL3 backend.";
            ImGui_ImplSDL3_Shutdown();
            ImGui::DestroyContext(implementation->ImGui);
            return false;
        }
        implementation->RendererBackendReady = true;
        m_Impl = std::move(implementation);
        return true;
    }

    void ImGuiLayer::Shutdown() noexcept
    {
        if (!m_Impl)
            return;
        ImGui::SetCurrentContext(m_Impl->ImGui);
        if (m_Impl->Context && m_Impl->Window)
            SDL_GL_MakeCurrent(m_Impl->Window, m_Impl->Context);
        if (m_Impl->FrameActive)
        {
            ImGui::EndFrame();
            m_Impl->FrameActive = false;
        }
        if (m_Impl->RendererBackendReady)
            ImGui_ImplOpenGL3_Shutdown();
        if (m_Impl->PlatformBackendReady)
            ImGui_ImplSDL3_Shutdown();
        if (m_Impl->ImGui)
            ImGui::DestroyContext(m_Impl->ImGui);
        m_Impl.reset();
    }

    bool ImGuiLayer::ProcessEvent(const NativeWindowEvent& event) noexcept
    {
        if (!IsInitialized() || !event.Data)
            return false;
        ImGui::SetCurrentContext(m_Impl->ImGui);
        const auto* nativeEvent = static_cast<const SDL_Event*>(event.Data);
        ImGui_ImplSDL3_ProcessEvent(nativeEvent);
        const ImGuiIO& io = ImGui::GetIO();
        switch (nativeEvent->type)
        {
            case SDL_EVENT_KEY_DOWN:
            case SDL_EVENT_KEY_UP:
            case SDL_EVENT_TEXT_INPUT:
                return io.WantCaptureKeyboard;
            case SDL_EVENT_MOUSE_MOTION:
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
            case SDL_EVENT_MOUSE_WHEEL:
                return io.WantCaptureMouse;
            default:
                return false;
        }
    }

    bool ImGuiLayer::BeginFrame() noexcept
    {
        if (!IsInitialized() || m_Impl->FrameActive ||
            !SDL_GL_MakeCurrent(m_Impl->Window, m_Impl->Context))
            return false;

        ImGui::SetCurrentContext(m_Impl->ImGui);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        m_Impl->FrameActive = true;
        return true;
    }

    bool ImGuiLayer::EndFrame() noexcept
    {
        if (!IsInitialized() || !m_Impl->FrameActive)
            return false;
        ImGui::SetCurrentContext(m_Impl->ImGui);
        if (!SDL_GL_MakeCurrent(m_Impl->Window, m_Impl->Context))
        {
            ImGui::EndFrame();
            m_Impl->FrameActive = false;
            return false;
        }
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        m_Impl->FrameActive = false;
        return true;
    }

    bool ImGuiLayer::IsInitialized() const noexcept
    {
        return static_cast<bool>(m_Impl) && m_Impl->ImGui && m_Impl->PlatformBackendReady &&
            m_Impl->RendererBackendReady;
    }

    bool ImGuiLayer::IsFrameActive() const noexcept
    {
        return IsInitialized() && m_Impl->FrameActive;
    }

    bool ImGuiLayer::WantCaptureMouse() const noexcept
    {
        if (!IsInitialized())
            return false;
        ImGui::SetCurrentContext(m_Impl->ImGui);
        return ImGui::GetIO().WantCaptureMouse;
    }

    bool ImGuiLayer::WantCaptureKeyboard() const noexcept
    {
        if (!IsInitialized())
            return false;
        ImGui::SetCurrentContext(m_Impl->ImGui);
        return ImGui::GetIO().WantCaptureKeyboard;
    }
}
