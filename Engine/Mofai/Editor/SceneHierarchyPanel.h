#pragma once

#include "EditorPanel.h"

#include <string>
#include <vector>

namespace Mofai::Editor
{
    class SceneHierarchyPanel final : public EditorPanel
    {
    public:
        SceneHierarchyPanel() : EditorPanel("Hierarchy") {}
        void Render(PanelContext& context) override;

    private:
        [[nodiscard]] bool MatchesFilter(const Scene& scene, Entity entity) const;
        [[nodiscard]] bool HasMatchingDescendant(const Scene& scene, Entity entity) const;
        void DrawEntity(PanelContext& context, Entity entity, const std::vector<Entity>& flattened);
        void DrawRenamePopup(PanelContext& context);

        char m_Filter[96]{};
        Entity m_SelectionAnchor;
        Entity m_RenameEntity;
        char m_RenameBuffer[128]{};
        bool m_RequestRenamePopup = false;
    };
}
