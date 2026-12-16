#pragma once

#include "EditorPanel.h"

namespace Artnae::Editor
{
    class ViewportPanel final : public EditorPanel
    {
    public:
        ViewportPanel() : EditorPanel("Viewport") {}
        [[nodiscard]] PanelSize MeasureContent() const;
        void Render(PanelContext& context) override;

        [[nodiscard]] bool IsImageHovered() const noexcept { return m_ImageHovered; }
        [[nodiscard]] bool IsImageFocused() const noexcept { return m_ImageFocused; }
        [[nodiscard]] PanelSize GetImageSize() const noexcept { return m_ImageSize; }

    private:
        PanelSize m_ImageSize;
        bool m_ImageHovered = false;
        bool m_ImageFocused = false;
    };
}
