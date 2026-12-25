#pragma once

#include "EditorPanel.h"
#include "PrimitiveAssets.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace Mofai::Editor
{
    enum class ObjectCategory
    {
        Objects,
        Lights,
        Cameras,
        UI
    };

    inline constexpr std::size_t ObjectCategoryCount = 4;
    inline constexpr std::array<ObjectCategory, ObjectCategoryCount> ObjectCategories{
        ObjectCategory::Objects,
        ObjectCategory::Lights,
        ObjectCategory::Cameras,
        ObjectCategory::UI
    };

    // Folder label shown in the object-creation window.
    [[nodiscard]] std::string_view GetObjectCategoryName(ObjectCategory category) noexcept;

    // Floating chooser opened from the Scene menu and Scene Hierarchy. Objects are created through
    // the owning Editor so primitive assets, selection, and scene persistence stay coordinated.
    class ObjectCreationWindow
    {
    public:
        void Open() noexcept;
        void Close() noexcept;
        [[nodiscard]] bool IsOpen() const noexcept { return m_Open; }

        void Render(PanelContext& context);

        // Creates through the owning Editor. Success closes the window; failure keeps it open with an inline error.
        bool CreatePrimitive(PanelContext& context, PrimitiveType type);
        bool CreateEmptyEntity(PanelContext& context);
        bool CreateCamera3D(PanelContext& context);

        [[nodiscard]] ObjectCategory GetSelectedCategory() const noexcept { return m_Category; }
        void SetSelectedCategory(ObjectCategory category) noexcept { m_Category = category; }
        [[nodiscard]] const std::string& GetLastError() const noexcept { return m_Error; }

    private:
        bool m_Open = false;
        bool m_JustOpened = false;
        ObjectCategory m_Category = ObjectCategory::Objects;
        std::string m_Error;
    };
}
