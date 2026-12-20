#pragma once

#include <Assets/Assets.h>
#include <ECS/ECS.h>
#include <Project/Project.h>
#include <Renderer/Renderer.h>
#include <Scene/Scene.h>
#include <Scripting/Scripting.h>

#include <string>
#include <vector>

namespace Artnae::Editor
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
        std::vector<std::string>* ConsoleMessages = nullptr;
        const std::vector<Scripting::BuildDiagnostic>* BuildDiagnostics = nullptr;
        CodeEditorPanel* CodeEditor = nullptr;
        RenderTargetView ViewportImage;
        RenderTargetView GameImage;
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
        virtual void Render(PanelContext& context) = 0;

    private:
        const char* m_Name;
        bool m_Open = true;
    };
}
