#include "classDiagramView.h"

#include "controller/controller.h"

#include <algorithm>
#include <cmath>
#include <implot.h>

namespace view {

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

  // Start at one pixel per diagram unit and keep both axes at the same scale
  const glm::vec2 pixels(size.x, size.y);
  if (m_view_dim.x == 0) {
    onViewUpdate({}, pixels);
  }
  float scale         = std::clamp(std::hypot(pixels.x, pixels.y) / std::hypot(m_view_dim.x, m_view_dim.y), 0.25f, 4.0f);
  glm::vec2 pos       = m_view_pos;
  const ImGuiIO &io   = ImGui::GetIO();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  if (ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(origin, { origin.x + size.x, origin.y + size.y })) {
    if (ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0f)) {
      pos -= glm::vec2(io.MouseDelta.x, io.MouseDelta.y) / scale;
    }

    // Keep the diagram point below the cursor stationary while zooming
    if (io.KeyCtrl && io.MouseWheel != 0) {
      const float next = std::clamp(scale * std::pow(1.15f, io.MouseWheel), 0.25f, 4.0f);
      pos += glm::vec2(io.MousePos.x - origin.x, io.MousePos.y - origin.y) * (1.0f / scale - 1.0f / next);
      scale = next;
    }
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

    // Draw connectors behind the classes from one consistent snapshot
    if (auto controller = p_context.getController()) {
      const model::UML uml = controller->get().getUML();
      for (const auto &[id, source] : uml.getClasses()) {
        for (const auto &relation : source.getRelations()) {
          m_relation_view.drawRelation(id, relation, uml);
        }
      }
      for (const auto &[id, value] : uml.getClasses()) {
        m_class_view.drawClass(value, uml);
      }
    }
    ImPlot::PopPlotClipRect();
    ImPlot::EndPlot();
  }
  ImPlot::PopStyleColor();
  ImPlot::PopStyleVar(2);
}

void ClassDiagramView::drawDottedPattern() {
  const ImVec2 origin = ImPlot::PlotToPixels(0, 0);
  const ImVec2 start  = ImPlot::GetPlotPos();
  const ImVec2 size   = ImPlot::GetPlotSize();

  // Double the grid interval until the dots are far enough apart to read
  float step = DOT_SPACING * size.x / m_view_dim.x;
  while (step < 16.0f) {
    step *= 2;
  }
  const float first_x = start.x + std::fmod(origin.x - start.x, step);
  const float first_y = start.y + std::fmod(origin.y - start.y, step);
  auto *draw          = ImPlot::GetPlotDrawList();
  for (float y = first_y; y < start.y + size.y; y += step) {
    for (float x = first_x; x < start.x + size.x; x += step) {
      draw->AddRectFilled({ x - 1, y - 1 }, { x + 1, y + 1 }, IM_COL32(56, 66, 83, 255));
    }
  }
}

} // namespace view
