#pragma once

#include "EditorPanel.h"

namespace Mofai::Editor
{
    class SceneHierarchyPanel final : public EditorPanel
    {
    public:
        SceneHierarchyPanel() : EditorPanel("Hierarchy") {}
        void Render(PanelContext& context) override;

    private:
        static void DrawEntity(PanelContext& context, Entity entity);
    };
}
