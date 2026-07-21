/**
 * @file Theme.cpp
 * @brief Implementation of the dark theme.
 *
 * The palette is a cool, near-neutral dark grey base with a single teal accent
 * used for interactive/selected states. Generous rounding and padding give the
 * tool a modern, uncluttered feel while keeping dense forensic tables legible.
 */
#include "mtk/gui/Theme.hpp"

#include "imgui.h"

namespace mtk {

namespace {
// Helper to build an ImVec4 from 0..255 sRGB components + alpha.
constexpr ImVec4 rgba(int r, int g, int b, int a = 255) {
    return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
}
} // namespace

void applyDarkTheme() {
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* c = style.Colors;

    // --- Geometry ---------------------------------------------------------
    style.WindowRounding    = 6.0f;
    style.ChildRounding     = 6.0f;
    style.FrameRounding     = 5.0f;
    style.PopupRounding     = 5.0f;
    style.ScrollbarRounding = 9.0f;
    style.GrabRounding      = 5.0f;
    style.TabRounding       = 5.0f;
    style.WindowPadding     = ImVec2(12, 12);
    style.FramePadding      = ImVec2(9, 5);
    style.ItemSpacing       = ImVec2(9, 7);
    style.ScrollbarSize     = 13.0f;
    style.WindowBorderSize  = 1.0f;
    style.FrameBorderSize   = 0.0f;
    style.WindowTitleAlign  = ImVec2(0.02f, 0.5f);

    // --- Palette ----------------------------------------------------------
    const ImVec4 accent      = rgba(46, 189, 174);   // teal
    const ImVec4 accentDim   = rgba(38, 150, 140);
    const ImVec4 bg          = rgba(24, 26, 30);
    const ImVec4 bgLight     = rgba(32, 35, 40);
    const ImVec4 bgLighter   = rgba(42, 46, 53);
    const ImVec4 text        = rgba(220, 223, 228);
    const ImVec4 textDim     = rgba(140, 146, 156);

    c[ImGuiCol_Text]                 = text;
    c[ImGuiCol_TextDisabled]         = textDim;
    c[ImGuiCol_WindowBg]             = bg;
    c[ImGuiCol_ChildBg]              = rgba(27, 29, 34);
    c[ImGuiCol_PopupBg]              = rgba(28, 30, 35);
    c[ImGuiCol_Border]               = rgba(52, 56, 64);
    c[ImGuiCol_BorderShadow]         = rgba(0, 0, 0, 0);
    c[ImGuiCol_FrameBg]              = bgLight;
    c[ImGuiCol_FrameBgHovered]       = bgLighter;
    c[ImGuiCol_FrameBgActive]        = rgba(50, 55, 63);
    c[ImGuiCol_TitleBg]              = rgba(20, 22, 26);
    c[ImGuiCol_TitleBgActive]        = rgba(28, 31, 37);
    c[ImGuiCol_TitleBgCollapsed]     = rgba(20, 22, 26);
    c[ImGuiCol_MenuBarBg]            = rgba(28, 31, 37);
    c[ImGuiCol_ScrollbarBg]          = rgba(20, 22, 26);
    c[ImGuiCol_ScrollbarGrab]        = bgLighter;
    c[ImGuiCol_ScrollbarGrabHovered] = rgba(58, 63, 72);
    c[ImGuiCol_ScrollbarGrabActive]  = accentDim;
    c[ImGuiCol_CheckMark]            = accent;
    c[ImGuiCol_SliderGrab]           = accentDim;
    c[ImGuiCol_SliderGrabActive]     = accent;
    c[ImGuiCol_Button]               = bgLighter;
    c[ImGuiCol_ButtonHovered]        = accentDim;
    c[ImGuiCol_ButtonActive]         = accent;
    c[ImGuiCol_Header]               = rgba(44, 62, 68);
    c[ImGuiCol_HeaderHovered]        = accentDim;
    c[ImGuiCol_HeaderActive]         = accent;
    c[ImGuiCol_Separator]            = rgba(52, 56, 64);
    c[ImGuiCol_SeparatorHovered]     = accentDim;
    c[ImGuiCol_SeparatorActive]      = accent;
    c[ImGuiCol_ResizeGrip]           = rgba(52, 56, 64);
    c[ImGuiCol_ResizeGripHovered]    = accentDim;
    c[ImGuiCol_ResizeGripActive]     = accent;
    c[ImGuiCol_Tab]                  = rgba(28, 31, 37);
    c[ImGuiCol_TabHovered]           = accentDim;
    c[ImGuiCol_TabActive]            = rgba(44, 62, 68);
    c[ImGuiCol_TabUnfocused]         = rgba(24, 26, 30);
    c[ImGuiCol_TabUnfocusedActive]   = rgba(34, 38, 44);
    c[ImGuiCol_PlotLines]            = accent;
    c[ImGuiCol_PlotHistogram]        = accent;
    c[ImGuiCol_TableHeaderBg]        = rgba(32, 35, 40);
    c[ImGuiCol_TableBorderStrong]    = rgba(52, 56, 64);
    c[ImGuiCol_TableBorderLight]     = rgba(40, 43, 49);
    c[ImGuiCol_TableRowBg]           = rgba(27, 29, 34);
    c[ImGuiCol_TableRowBgAlt]        = rgba(31, 34, 39);
    c[ImGuiCol_TextSelectedBg]       = accentDim;
    c[ImGuiCol_DragDropTarget]       = accent;
    c[ImGuiCol_NavHighlight]         = accent;
}

} // namespace mtk
