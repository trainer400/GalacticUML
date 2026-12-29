#include "gui.h"

#include <imgui.h>

namespace view {

void GUI::applyDefaultStyle() {
  ImGuiStyle &style     = ImGui::GetStyle();
  style.ItemSpacing     = { 10.0f, 6.0f };
  style.CellPadding     = { 8.0f, 4.0f };
  style.PopupBorderSize = 2.0f;
  style.WindowRounding  = 3.0f;
  style.FrameRounding   = 3.0f;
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
