#pragma once

#include "EditorPanel.h"
#include "ViewportController.h"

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
        [[nodiscard]] bool IsImageActive() const noexcept { return m_ImageActive; }
        [[nodiscard]] PanelSize GetImageSize() const noexcept { return m_ImageSize; }
        [[nodiscard]] const Math::Vector2& GetImageScreenPosition() const noexcept
        {
            return m_ImageScreenPosition;
        }
        [[nodiscard]] const ViewportInput& GetLastInput() const noexcept { return m_LastInput; }

    private:
        void DrawToolbar(PanelContext& context);
        void ResetInteraction() noexcept;
        void ReleaseActiveItem() noexcept;

        PanelSize m_ImageSize;
        Math::Vector2 m_ImageScreenPosition{0.0f};
        unsigned int m_InteractionItemId = 0;
        bool m_ImageHovered = false;
        bool m_ImageFocused = false;
        bool m_ImageActive = false;
        bool m_PointerBaselineValid = false;
        Math::Vector2 m_LastPointerScreen{0.0f};
        ViewportInput m_LastInput;
    };
}
