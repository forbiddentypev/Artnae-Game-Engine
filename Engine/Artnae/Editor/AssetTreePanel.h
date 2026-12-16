#pragma once

#include "EditorPanel.h"

namespace Artnae::Editor
{
    class AssetTreePanel final : public EditorPanel
    {
    public:
        AssetTreePanel() : EditorPanel("Asset Tree") {}
        void Render(PanelContext& context) override;

    private:
        char m_Filter[128]{};
    };
}
