#include "classView.h"

#include "controller/controller.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <glm/common.hpp>
#include <implot.h>
#include <ranges>
#include <stdexcept>
#include <string>

namespace view {

static constexpr float TITLE_HEIGHT        = 28;
static constexpr float ROW_HEIGHT          = 24;
static constexpr float COMPARTMENT_PADDING = 10;

std::pair<glm::vec2, glm::vec2> detail::classBounds(const model::Class &p_class) {
  const glm::vec2 pos = p_class.getPos();
  glm::vec2 dim       = p_class.getDimensions();

  // Round automatic dimensions up to whole grid units
  if (dim.x <= 0) {
    dim.x = std::ceil(200 / PIXELS_PER_UNIT);
  }
  if (dim.y <= 0) {
    const size_t rows = std::max<size_t>(1, p_class.getAttributes().size()) + std::max<size_t>(1, p_class.getMethods().size());
    dim.y             = std::ceil((TITLE_HEIGHT + 2 * COMPARTMENT_PADDING + ROW_HEIGHT * rows) / PIXELS_PER_UNIT);
  }

  const ImVec2 min = ImPlot::PlotToPixels(pos.x, pos.y);
  const ImVec2 max = ImPlot::PlotToPixels(pos.x + dim.x, pos.y + dim.y);
  return { { min.x, min.y }, { max.x, max.y } };
}

/**
 * @brief Prefix a declaration only when a visibility was specified
 */
static std::string visibility(std::optional<model::MemberProtection> p_protection) {
  if (!p_protection) {
    return {};
  }
  switch (*p_protection) {
  case model::MemberProtection::PRIVATE:
    return "- ";
  case model::MemberProtection::PUBLIC:
    return "+ ";
  case model::MemberProtection::PROTECTED:
    return "* ";
  }
  return {};
}

/**
 * @brief Format the declared type and name without adding a missing type
 */
static std::string declaration(const model::Variable &p_variable) {
  std::string result = p_variable.getType();
  if (!result.empty()) {
    result += ' ';
  }
  return result + p_variable.getName();
}

/**
 * @brief Format a method with its ordered parameter list
 */
static std::string signature(const model::Method &p_method) {
  std::string result = visibility(p_method.getProtection());
  if (p_method.isStatic()) {
    result += "static ";
  }
  result += p_method.getName() + "(";

  const auto &parameters = p_method.getParamList();
  for (size_t i = 0; i < parameters.size(); ++i) {
    if (i > 0) {
      result += ", ";
    }
    if (parameters[i].isConst()) {
      result += "const ";
    }
    result += declaration(parameters[i]);
  }
  result += ")";

  const std::string type = p_method.getReturnType();
  if (!type.empty()) {
    result += " -> " + type;
  }
  return result;
}

void ClassView::handleDrag(model::UML &p_uml, DrawContext &p_context) {
  constexpr auto button = ImGuiMouseButton_Left;
  if (!m_dragged_class && (!ImGui::IsMouseClicked(button) || !ImGui::IsWindowHovered())) {
    return;
  }

  // Cancel on Escape or when input was lost before the drop
  const bool released = ImGui::IsMouseReleased(button);
  if (ImGui::IsKeyPressed(ImGuiKey_Escape) || !ImGui::IsMousePosValid() || (!released && !ImGui::IsMouseDown(button))) {
    m_dragged_class.reset();
    return;
  }

  // Keep the grab point in diagram units across pan and zoom
  const ImPlotPoint mouse = ImPlot::GetPlotMousePos();
  const glm::vec2 cursor(mouse.x, mouse.y);
  if (!m_dragged_class) {
    // The last class drawn is on top when rectangles overlap
    for (const auto &[id, value] : std::views::reverse(p_uml.getClasses())) {
      const auto [min, max] = detail::classBounds(value);
      if (ImGui::IsMouseHoveringRect({ min.x, min.y }, { max.x, max.y })) {
        m_dragged_class = id;
        m_drag_offset   = cursor - glm::vec2(value.getPos());
        break;
      }
    }
    return;
  }

  // Look up the class again because each frame has a fresh snapshot
  const auto target = p_uml.getClass(*m_dragged_class);
  if (!target) {
    m_dragged_class.reset();
    return;
  }

  // Snap only the final position, preserving fractional movement between frames
  const glm::ivec2 position(glm::round(cursor - m_drag_offset));
  if (released) {
    m_dragged_class.reset();
    const auto controller = p_context.getController();
    if (!controller || !controller->get().changeClassPos(target->get().getID(), position)) {
      return;
    }
  }
  target->get().setPos(position);
}

void ClassView::drawClass(model::Class p_class, model::UML &, DrawContext &) {
  const auto [min, max] = detail::classBounds(p_class);
  const ImVec2 top_left(min.x, min.y);
  const ImVec2 bottom_right(max.x, max.y);
  if (!ImGui::IsRectVisible(top_left, bottom_right)) {
    return;
  }

  // Keep fractional character advances so rounding errors don't accumulate across a line
  if (!m_font) {
    ImFontConfig config;
    config.PixelSnapH = false;
    m_font            = ImGui::GetIO().Fonts->AddFontDefaultVector(&config);
    if (!m_font) {
      throw std::runtime_error("Could not load the embedded diagram font");
    }
  }

  // Keep the text and compartments aligned with the zoomed rectangle
  const float scale          = ImPlot::GetPlotSize().x / ImPlot::GetPlotLimits().X.Size() / detail::PIXELS_PER_UNIT;
  const float size           = 21 * scale;
  const float row            = ROW_HEIGHT * scale;
  const float title_end      = min.y + TITLE_HEIGHT * scale;
  const float attributes_end = title_end + COMPARTMENT_PADDING * scale + row * std::max<size_t>(1, p_class.getAttributes().size());
  constexpr ImU32 ink        = IM_COL32(19, 34, 52, 255);
  constexpr ImU32 line       = IM_COL32(91, 131, 157, 255);

  auto *draw = ImPlot::GetPlotDrawList();
  draw->AddRectFilled(top_left, bottom_right, IM_COL32(228, 241, 249, 255));
  draw->PushClipRect(top_left, bottom_right, true);
  draw->AddRectFilled(top_left, { max.x, title_end }, IM_COL32(130, 207, 240, 255));
  draw->AddLine({ min.x, title_end }, { max.x, title_end }, line);
  draw->AddLine({ min.x, attributes_end }, { max.x, attributes_end }, line);

  // Preserve fractional row positions as well as character spacing
  const ImDrawListFlags flags = draw->Flags;
  draw->Flags |= ImDrawListFlags_TextNoPixelSnap;

  // Center the class name in the title bar at the current zoom
  const std::string name = p_class.getName();
  const float width      = m_font->CalcTextSizeA(size, FLT_MAX, 0, name.c_str()).x;
  const float x          = (min.x + max.x - width) / 2;
  const float y          = (min.y + title_end - size) / 2;
  draw->AddText(m_font, size, { x, y }, ink, name.c_str());

  // Clip long declarations at the class boundary
  const float left = min.x + 8 * scale;
  float cursor     = title_end + 7 * scale;
  for (const auto &attribute : p_class.getAttributes()) {
    const std::string text = visibility(attribute.getProtection()) + declaration(attribute);
    draw->AddText(m_font, size, { left, cursor }, ink, text.c_str());
    cursor += row;
  }

  cursor = attributes_end + 7 * scale;
  for (const auto &method : p_class.getMethods()) {
    draw->AddText(m_font, size, { left, cursor }, ink, signature(method).c_str());
    cursor += row;
  }
  draw->Flags = flags;
  draw->PopClipRect();
  draw->AddRect(top_left, bottom_right, line);
}

} // namespace view
