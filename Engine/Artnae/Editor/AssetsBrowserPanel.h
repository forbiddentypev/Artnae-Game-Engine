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
        AssetId m_SelectedAsset;
        AssetId m_BufferAsset;
        char m_RenameBuffer[256]{};
        char m_MoveBuffer[256]{};
    };
}
