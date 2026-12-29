#include "gui.h"

#include "droid_sans_bold.h"
#include "droid_sans_regular.h"

#include <cstdio>
#include <imgui.h>
#include <stdexcept>
#include <string>

namespace view {

ImFont *detail::titleFont() {
  auto *bold = static_cast<ImFont *>(ImGui::GetIO().Fonts->UserData);
  return bold ? bold : ImGui::GetFont();
}

/**
 * @brief Register both faces once in the current atlas, keeping fractional advances for zoom
 */
static void loadFonts() {
  ImGuiIO &io = ImGui::GetIO();
  if (io.Fonts->UserData) {
    return;
  }

  const auto load = [&](const char *p_name, const unsigned char *p_data, int p_size) {
    ImFontConfig config;
    std::snprintf(config.Name, sizeof(config.Name), "%s", p_name);
    auto *font = io.Fonts->AddFontFromMemoryCompressedTTF(p_data, p_size, 16, &config);
    if (!font) {
      throw std::runtime_error(std::string("Could not load embedded font ") + p_name);
    }
    return font;
  };

  // Override the renderer's default and keep the title face with its owning atlas
  io.FontDefault     = load("Droid Sans Regular", droid_sans_regular_compressed_data, droid_sans_regular_compressed_size);
  io.Fonts->UserData = load("Droid Sans Bold", droid_sans_bold_compressed_data, droid_sans_bold_compressed_size);
}

void GUI::applyDefaultStyle() {
  loadFonts();
  ImGuiStyle &style     = ImGui::GetStyle();
  style.ItemSpacing     = { 10.0f, 6.0f };
  style.CellPadding     = { 8.0f, 4.0f };
  style.PopupBorderSize = 2.0f;
  style.WindowRounding  = 3.0f;
  style.FrameRounding   = 2.0f;
  style.PopupRounding   = 3.0f;
  style.GrabRounding    = 3.0f;
}

void GUI::draw() {
  const ImGuiViewport *viewport = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(viewport->WorkPos);
  ImGui::SetNextWindowSize(viewport->WorkSize);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0, 0 });

  // Leave navigation to the diagram even when the pointer is over a class
  constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                     ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoDocking;
  if (ImGui::Begin("##GalacticUML", nullptr, flags)) {
    DrawContext context(&m_controller);
    m_uml_view.draw(context);
  }
  ImGui::End();
  ImGui::PopStyleVar();

  // GLFW 3.3 falls back to the arrow for both diagonal resize cursors
  const auto cursor              = ImGui::GetMouseCursor();
  ImGui::GetIO().MouseDrawCursor = cursor == ImGuiMouseCursor_ResizeNWSE || cursor == ImGuiMouseCursor_ResizeNESW;
}

} // namespace view
