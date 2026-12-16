#pragma once

#include "EditorPanel.h"

namespace Artnae::Editor
{
    class SceneHierarchyPanel final : public EditorPanel
    {
    public:
        SceneHierarchyPanel() : EditorPanel("Scene Hierarchy") {}
        void Render(PanelContext& context) override;

    private:
        static void DrawEntity(PanelContext& context, Entity entity);
    };
}
