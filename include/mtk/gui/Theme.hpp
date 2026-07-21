/**
 * @file Theme.hpp
 * @brief Applies the AbschiebeRucksack dark visual style to Dear ImGui.
 * @copyright MIT
 */
#ifndef MTK_GUI_THEME_HPP
#define MTK_GUI_THEME_HPP

namespace mtk {

/**
 * @brief Install a modern, high-contrast dark theme into the current ImGui
 *        context (rounded corners, muted panels, teal accent).
 *
 * Call once after ImGui::CreateContext(). Safe to call again to re-apply.
 */
void applyDarkTheme();

} // namespace mtk

#endif // MTK_GUI_THEME_HPP
