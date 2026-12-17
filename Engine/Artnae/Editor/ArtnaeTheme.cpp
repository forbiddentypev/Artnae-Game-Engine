#include "ArtnaeTheme.h"

#include <imgui.h>

namespace Artnae::Editor
{
    namespace
    {
        ImVec4 FromHex(unsigned int hex, float alpha = 1.0f) noexcept
        {
            constexpr float ByteToFloat = 1.0f / 255.0f;
            return {
                static_cast<float>((hex >> 16) & 0xFF) * ByteToFloat,
                static_cast<float>((hex >> 8) & 0xFF) * ByteToFloat,
                static_cast<float>(hex & 0xFF) * ByteToFloat,
                alpha
            };
        }
    }

    void ApplyArtnaeTheme() noexcept
    {
        ImGuiStyle& style = ImGui::GetStyle();
        ImVec4* colors = style.Colors;

        constexpr unsigned int ObsidianBlack = 0x171513;
        constexpr unsigned int DeepCharcoal = 0x1E1B18;
        constexpr unsigned int WarmGraphite = 0x28231F;
        constexpr unsigned int DarkBronze = 0x382B22;
        constexpr unsigned int MutedCopper = 0x80502E;
        constexpr unsigned int ArtnaeOrange = 0xF28A24;
        constexpr unsigned int Amber = 0xFFAD50;
        constexpr unsigned int BurntOrange = 0xD96A12;
        constexpr unsigned int WarmIvory = 0xEAE2D8;
        constexpr unsigned int MutedGrey = 0x817970;
        constexpr unsigned int Warning = 0xE6B450;
        constexpr unsigned int Information = 0x8FAFC4;

        colors[ImGuiCol_Text] = FromHex(WarmIvory);
        colors[ImGuiCol_TextDisabled] = FromHex(MutedGrey);
        colors[ImGuiCol_WindowBg] = FromHex(ObsidianBlack);
        colors[ImGuiCol_ChildBg] = FromHex(DeepCharcoal);
        colors[ImGuiCol_PopupBg] = FromHex(DeepCharcoal, 0.98f);
        colors[ImGuiCol_Border] = FromHex(MutedCopper, 0.55f);
        colors[ImGuiCol_BorderShadow] = FromHex(ObsidianBlack, 0.35f);
        colors[ImGuiCol_FrameBg] = FromHex(WarmGraphite);
        colors[ImGuiCol_FrameBgHovered] = FromHex(DarkBronze);
        colors[ImGuiCol_FrameBgActive] = FromHex(DarkBronze);
        colors[ImGuiCol_TitleBg] = FromHex(ObsidianBlack);
        colors[ImGuiCol_TitleBgActive] = FromHex(DeepCharcoal);
        colors[ImGuiCol_TitleBgCollapsed] = FromHex(ObsidianBlack, 0.8f);
        colors[ImGuiCol_MenuBarBg] = FromHex(DeepCharcoal);
        colors[ImGuiCol_ScrollbarBg] = FromHex(ObsidianBlack, 0.65f);
        colors[ImGuiCol_ScrollbarGrab] = FromHex(MutedCopper);
        colors[ImGuiCol_ScrollbarGrabHovered] = FromHex(ArtnaeOrange);
        colors[ImGuiCol_ScrollbarGrabActive] = FromHex(BurntOrange);
        colors[ImGuiCol_CheckMark] = FromHex(ArtnaeOrange);
        colors[ImGuiCol_CheckboxSelectedBg] = FromHex(BurntOrange);
        colors[ImGuiCol_SliderGrab] = FromHex(ArtnaeOrange);
        colors[ImGuiCol_SliderGrabActive] = FromHex(Amber);
        colors[ImGuiCol_Button] = FromHex(WarmGraphite);
        colors[ImGuiCol_ButtonHovered] = FromHex(DarkBronze);
        colors[ImGuiCol_ButtonActive] = FromHex(BurntOrange);
        colors[ImGuiCol_Header] = FromHex(DarkBronze, 0.72f);
        colors[ImGuiCol_HeaderHovered] = FromHex(MutedCopper, 0.72f);
        colors[ImGuiCol_HeaderActive] = FromHex(BurntOrange, 0.82f);
        colors[ImGuiCol_Separator] = FromHex(MutedCopper, 0.48f);
        colors[ImGuiCol_SeparatorHovered] = FromHex(ArtnaeOrange, 0.78f);
        colors[ImGuiCol_SeparatorActive] = FromHex(Amber);
        colors[ImGuiCol_ResizeGrip] = FromHex(ArtnaeOrange, 0.18f);
        colors[ImGuiCol_ResizeGripHovered] = FromHex(ArtnaeOrange, 0.62f);
        colors[ImGuiCol_ResizeGripActive] = FromHex(Amber, 0.86f);
        colors[ImGuiCol_InputTextCursor] = FromHex(Amber);
        colors[ImGuiCol_TabHovered] = FromHex(Amber, 0.82f);
        colors[ImGuiCol_Tab] = FromHex(DeepCharcoal);
        colors[ImGuiCol_TabSelected] = FromHex(WarmGraphite);
        colors[ImGuiCol_TabSelectedOverline] = FromHex(ArtnaeOrange);
        colors[ImGuiCol_TabDimmed] = FromHex(ObsidianBlack);
        colors[ImGuiCol_TabDimmedSelected] = FromHex(DeepCharcoal);
        colors[ImGuiCol_TabDimmedSelectedOverline] = FromHex(MutedCopper);
        colors[ImGuiCol_DockingPreview] = FromHex(ArtnaeOrange, 0.58f);
        colors[ImGuiCol_DockingEmptyBg] = FromHex(ObsidianBlack);
        colors[ImGuiCol_PlotLines] = FromHex(Information);
        colors[ImGuiCol_PlotLinesHovered] = FromHex(Amber);
        colors[ImGuiCol_PlotHistogram] = FromHex(ArtnaeOrange);
        colors[ImGuiCol_PlotHistogramHovered] = FromHex(Amber);
        colors[ImGuiCol_TableHeaderBg] = FromHex(WarmGraphite);
        colors[ImGuiCol_TableBorderStrong] = FromHex(MutedCopper, 0.68f);
        colors[ImGuiCol_TableBorderLight] = FromHex(MutedCopper, 0.32f);
        colors[ImGuiCol_TableRowBg] = FromHex(DeepCharcoal, 0.35f);
        colors[ImGuiCol_TableRowBgAlt] = FromHex(WarmGraphite, 0.42f);
        colors[ImGuiCol_TextLink] = FromHex(Amber);
        colors[ImGuiCol_TextSelectedBg] = FromHex(ArtnaeOrange, 0.34f);
        colors[ImGuiCol_TreeLines] = FromHex(MutedCopper, 0.55f);
        colors[ImGuiCol_DragDropTarget] = FromHex(Amber);
        colors[ImGuiCol_DragDropTargetBg] = FromHex(ArtnaeOrange, 0.18f);
        colors[ImGuiCol_UnsavedMarker] = FromHex(Warning);
        colors[ImGuiCol_NavCursor] = FromHex(Amber);
        colors[ImGuiCol_NavWindowingHighlight] = FromHex(WarmIvory, 0.72f);
        colors[ImGuiCol_NavWindowingDimBg] = FromHex(ObsidianBlack, 0.24f);
        colors[ImGuiCol_ModalWindowDimBg] = FromHex(ObsidianBlack, 0.62f);

        // Keep the editor dense and technical while softening the default ImGui geometry.
        style.WindowPadding = ImVec2(8.0f, 7.0f);
        style.WindowRounding = 4.0f;
        style.WindowBorderSize = 1.0f;
        style.ChildRounding = 3.0f;
        style.ChildBorderSize = 1.0f;
        style.PopupRounding = 4.0f;
        style.PopupBorderSize = 1.0f;
        style.FramePadding = ImVec2(7.0f, 4.0f);
        style.FrameRounding = 3.0f;
        style.FrameBorderSize = 0.0f;
        style.ItemSpacing = ImVec2(8.0f, 6.0f);
        style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
        style.CellPadding = ImVec2(6.0f, 4.0f);
        style.IndentSpacing = 14.0f;
        style.ScrollbarSize = 12.0f;
        style.ScrollbarRounding = 3.0f;
        style.GrabMinSize = 10.0f;
        style.GrabRounding = 3.0f;
        style.ImageBorderSize = 0.0f;
        style.TabRounding = 3.0f;
        style.TabBorderSize = 0.0f;
        style.TabBarBorderSize = 1.0f;
        style.TabBarOverlineSize = 1.5f;
        style.DockingSeparatorSize = 2.0f;
        style.MenuItemRounding = 2.0f;
        style.SelectableRounding = 2.0f;
        style.SeparatorSize = 1.0f;
        style.InputTextCursorSize = 1.5f;
    }
}