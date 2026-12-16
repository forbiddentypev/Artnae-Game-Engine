#pragma once

#include "EditorPanel.h"

namespace Artnae::Editor
{
    class AssetsBrowserPanel final : public EditorPanel
    {
    public:
        AssetsBrowserPanel() : EditorPanel("Assets Browser") {}
        void Render(PanelContext& context) override;

    private:
        char m_Filter[128]{};
    };
}
