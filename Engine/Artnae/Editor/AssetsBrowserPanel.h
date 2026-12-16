#pragma once

#include "EditorPanel.h"

namespace Artnae::Editor
{
    class AssetsBrowserPanel final : public EditorPanel
    {
    public:
        AssetsBrowserPanel() : EditorPanel("Asset Browser") {}
        void Render(PanelContext& context) override;

    private:
        char m_Filter[128]{};
    };
}
