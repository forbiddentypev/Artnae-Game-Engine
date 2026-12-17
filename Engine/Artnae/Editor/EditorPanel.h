#pragma once

#include <Assets/Assets.h>
#include <ECS/Entity.h>
#include <Renderer/Renderer.h>
#include <Scene/Scene.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Artnae::Editor
{
    class CodeEditorPanel;

    struct PanelSize
    {
        float Width = 0.0f;
        float Height = 0.0f;
    };

    struct PanelContext
    {
        Scene* ActiveScene = nullptr;
        AssetCatalog* Assets = nullptr;
        std::filesystem::path* ProjectRoot = nullptr;
        Entity* Selection = nullptr;
        std::vector<std::string>* ConsoleMessages = nullptr;
        CodeEditorPanel* CodeEditor = nullptr;
        RenderTargetView ViewportImage;
        RenderTargetView GameImage;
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
