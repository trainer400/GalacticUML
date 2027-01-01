#include "classDiagramView.h"

#include "controller/controller.h"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <implot.h>
#include <ranges>

namespace view {

/**
 * @brief Recognize the shared plus/equal key, keypad plus and dedicated plus on Italian keyboards
 */
static bool zoomInPressed() {
  if (ImGui::IsKeyPressed(ImGuiKey_Equal) || ImGui::IsKeyPressed(ImGuiKey_KeypadAdd)) {
    return true;
  }

  // GLFW reports a dedicated plus at the physical right bracket position on these layouts
  if (ImGui::IsKeyPressed(ImGuiKey_RightBracket) && ImGui::GetIO().BackendPlatformUserData) {
    const char *key = glfwGetKeyName(GLFW_KEY_RIGHT_BRACKET, 0);
    return key && key[0] == '+';
  }
  return false;
}

void ClassDiagramView::onViewUpdate(glm::vec2 p_new_pos, glm::vec2 p_new_dim) {
  if (p_new_dim.x > 0 && p_new_dim.y > 0) {
    m_view_pos = p_new_pos;
    m_view_dim = p_new_dim;
  }
}

void ClassDiagramView::draw(DrawContext &p_context) {
  const ImVec2 size = ImGui::GetContentRegionAvail();
  if (size.x <= 0 || size.y <= 0) {
    return;
  }

  // Keep the viewport in diagram units and the scale in pixels per unit
  constexpr float min_scale = 0.25f * detail::PIXELS_PER_UNIT;
  constexpr float max_scale = 4.0f * detail::PIXELS_PER_UNIT;
  const glm::vec2 pixels(size.x, size.y);
  if (m_view_dim.x == 0) {
    onViewUpdate({}, pixels / detail::PIXELS_PER_UNIT);
  }
  float scale         = std::clamp(std::hypot(pixels.x, pixels.y) / std::hypot(m_view_dim.x, m_view_dim.y), min_scale, max_scale);
  glm::vec2 pos       = m_view_pos;
  const ImGuiIO &io   = ImGui::GetIO();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const bool hovered  = ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(origin, { origin.x + size.x, origin.y + size.y });
  if (hovered && ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0f)) {
    pos -= glm::vec2(io.MouseDelta.x, io.MouseDelta.y) / scale;
  }

  // Allow Shift for layouts where typing plus requires it
  float steps = hovered && io.KeyCtrl ? io.MouseWheel : 0.0f;
  if (io.KeyCtrl && !io.KeyAlt && !io.KeySuper && ImGui::IsWindowFocused() && !io.WantTextInput &&
      !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
    const bool zoom_out = ImGui::IsKeyPressed(ImGuiKey_Minus) || ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract);
    steps += int(zoomInPressed()) - int(zoom_out);
  }

  // Keep the point under the pointer fixed, or the canvas center when the pointer is outside
  if (steps != 0) {
    const auto anchor = hovered ? glm::vec2(io.MousePos.x - origin.x, io.MousePos.y - origin.y) : pixels / 2.0f;
    const float next  = std::clamp(scale * std::pow(1.15f, steps), min_scale, max_scale);
    pos += anchor * (1.0f / scale - 1.0f / next);
    scale = next;
  }
  onViewUpdate(pos, pixels / scale);

  // The plot supplies the same diagram-to-screen transform to both views
  ImPlot::PushStyleVar(ImPlotStyleVar_PlotPadding, { 0, 0 });
  ImPlot::PushStyleVar(ImPlotStyleVar_PlotBorderSize, 0.0f);
  ImPlot::PushStyleColor(ImPlotCol_PlotBg, IM_COL32(19, 24, 34, 255));
  if (ImPlot::BeginPlot("##ClassDiagram", size, ImPlotFlags_CanvasOnly | ImPlotFlags_NoFrame | ImPlotFlags_NoInputs)) {
    constexpr auto axes = ImPlotAxisFlags_NoDecorations;
    ImPlot::SetupAxes(nullptr, nullptr, axes, axes | ImPlotAxisFlags_Invert);
    ImPlot::SetupAxesLimits(m_view_pos.x, m_view_pos.x + m_view_dim.x, m_view_pos.y, m_view_pos.y + m_view_dim.y, ImPlotCond_Always);
    ImPlot::PushPlotClipRect();
    drawDottedPattern();

    // Apply the preview before drawing either end of a connector
    if (auto controller = p_context.getController()) {
      model::UML uml = controller->get().getUML();
      m_class_view.handleAddAttribute(uml, p_context);
      m_class_view.handleAddMethod(uml, p_context);
      m_class_view.handleTitleChange(uml, p_context);

      // Pick rows in the current selection before a drag press selects a different class
      m_class_view.handleResize(uml, p_context);
      m_class_view.handleMethodChange(uml, p_context);
      m_class_view.handleAttributeChange(uml, p_context);
      m_class_view.handleDrag(uml, p_context);

      // Leave shortcuts to the focused diagram while no editor is active
      if (ImGui::IsWindowFocused() && !io.WantTextInput && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
          m_relation_view.handleRemoveRelation(uml, p_context);
          m_class_view.handleRemoveClass(uml, p_context);
        } else if (io.KeyCtrl) {
          m_class_view.handleChangeAttributePosition(uml, p_context);
          m_class_view.handleChangeMethodPosition(uml, p_context);
        }
      }

      // Test the original path before a new joint changes its shape
      handleAddClass(uml, p_context);
      m_relation_view.handleAddJoint(uml, p_context);
      m_relation_view.handleDragJoint(uml, p_context);
      for (auto &[id, source] : uml.getClasses()) {
        for (auto &relation : source.getRelations()) {
          m_relation_view.drawRelation(relation, uml, p_context);
        }
      }
      for (const auto &[id, value] : uml.getClasses()) {
        m_class_view.drawClass(value, uml, p_context);
      }
    }
    ImPlot::PopPlotClipRect();
    ImPlot::EndPlot();
  }
  ImPlot::PopStyleColor();
  ImPlot::PopStyleVar(2);
}

void ClassDiagramView::handleAddClass(model::UML &p_uml, DrawContext &p_context) {
  if (!ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) || !ImGui::IsWindowHovered() || ImGui::GetIO().WantTextInput ||
      ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
    return;
  }

  // The plot clip rectangle excludes clicks outside the canvas
  const auto &draw = *ImPlot::GetPlotDrawList();
  if (!ImGui::IsMouseHoveringRect(draw.GetClipRectMin(), draw.GetClipRectMax())) {
    return;
  }
  const auto classes = std::views::values(p_uml.getClasses());
  for (const auto &value : classes) {
    const auto [min, max] = detail::classBounds(value);
    if (detail::overClassBounds(min, max)) {
      return;
    }
    for (const auto &relation : value.getRelations()) {
      const auto target = p_uml.getClass(relation.getDestination());
      if (target && detail::overRelation(value, target->get(), relation)) {
        return;
      }
    }
  }

  const auto controller = p_context.getController();
  if (!controller) {
    return;
  }
  const auto id = controller->get().addClass(detail::unusedName(classes, "Class"));
  if (!id) {
    ImGui::SetTooltip("Could not add class");
    return;
  }

  // Center the empty class on the pointer before snapping its origin to the grid
  const auto mouse = ImPlot::GetPlotMousePos();
  const auto half  = detail::classSize(model::Class(*id)) / 2.0f;
  const glm::ivec2 position(std::round(mouse.x - half.x), std::round(mouse.y - half.y));
  if (!controller->get().changeClassPos(*id, position)) {
    ImGui::SetTooltip("Could not position class");
    return;
  }
  p_uml = controller->get().getUML();
}

void ClassDiagramView::drawDottedPattern() {
  // Find the first visible grid intersection in diagram coordinates
  const ImPlotRect limits = ImPlot::GetPlotLimits();
  const double first_x    = std::ceil(limits.X.Min / DOT_SPACING) * DOT_SPACING;
  const double first_y    = std::ceil(limits.Y.Min / DOT_SPACING) * DOT_SPACING;

  // Project the grid with the same transform as the classes
  auto *draw = ImPlot::GetPlotDrawList();
  for (double y = first_y; y < limits.Y.Max; y += DOT_SPACING) {
    for (double x = first_x; x < limits.X.Max; x += DOT_SPACING) {
      const ImVec2 dot = ImPlot::PlotToPixels(x, y);
      draw->AddRectFilled({ dot.x - 1, dot.y - 1 }, { dot.x + 1, dot.y + 1 }, IM_COL32(56, 66, 83, 255));
    }
  }
}

} // namespace view
