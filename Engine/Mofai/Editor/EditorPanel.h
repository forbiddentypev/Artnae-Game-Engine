#pragma once

#include <Assets/Assets.h>
#include <ECS/ECS.h>
#include <Project/Project.h>
#include <Renderer/Renderer.h>
#include <Scene/Scene.h>
#include <Scripting/Scripting.h>

#include <string>
#include <vector>

namespace Mofai::Editor
{
    class Editor;
    class CodeEditorPanel;
    class ViewportController;

    struct PanelSize
    {
        float Width = 0.0f;
        float Height = 0.0f;
    };

    struct PanelContext
    {
        // Owner resolves on-demand panels (C++ Editor) through Editor APIs.
        Editor* Owner = nullptr;
        Scene* ActiveScene = nullptr;
        Project* ActiveProject = nullptr;
        AssetRegistry* Assets = nullptr;
        Entity* Selection = nullptr;
        // Optional full multi-selection set; Selection remains the primary/first entity.
        std::vector<Entity>* SelectedEntities = nullptr;
        std::vector<std::string>* ConsoleMessages = nullptr;
        const std::vector<Scripting::BuildDiagnostic>* BuildDiagnostics = nullptr;
        CodeEditorPanel* CodeEditor = nullptr;
        RenderTargetView ViewportImage;
        RenderTargetView GameImage;
        RenderTargetView CameraPreviewImage;
        ViewportController* Viewport = nullptr;
        Renderer* ActiveRenderer = nullptr;
        float DeltaSeconds = 0.0f;
    };

    class EditorPanel
    {
    public:
        explicit EditorPanel(const char* name) : m_Name(name) {}
        virtual ~EditorPanel() = default;

        [[nodiscard]] const char* GetName() const noexcept { return m_Name; }
        [[nodiscard]] bool IsOpen() const noexcept { return m_Open; }
        void SetOpen(bool open) noexcept { m_Open = open; }

        // Dock node the panel returns to when re-opened after being closed from the Panels menu.
        void SetPanelDockId(unsigned int dockId) noexcept { m_PanelDockId = dockId; }
        [[nodiscard]] unsigned int GetPanelDockId() const noexcept { return m_PanelDockId; }
        void RequestPanelRedock() noexcept { m_PanelRedockRequested = true; }
        [[nodiscard]] bool ConsumePanelRedockRequest() noexcept
        {
            const bool requested = m_PanelRedockRequested;
            m_PanelRedockRequested = false;
            return requested;
        }

        virtual void Render(PanelContext& context) = 0;

    private:
        const char* m_Name;
        bool m_Open = true;
        unsigned int m_PanelDockId = 0;
        bool m_PanelRedockRequested = false;
    };
}
