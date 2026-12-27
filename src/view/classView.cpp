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

/**
 * @brief Resolve automatic dimensions in diagram units for drawing and alignment
 */
static glm::vec2 classSize(const model::Class &p_class) {
  glm::vec2 dim = p_class.getDimensions();

  // Round automatic dimensions up to whole grid units
  if (dim.x <= 0) {
    dim.x = std::ceil(200 / detail::PIXELS_PER_UNIT);
  }
  if (dim.y <= 0) {
    const size_t rows = std::max<size_t>(1, p_class.getAttributes().size()) + std::max<size_t>(1, p_class.getMethods().size());
    dim.y             = std::ceil((TITLE_HEIGHT + 2 * COMPARTMENT_PADDING + ROW_HEIGHT * rows) / detail::PIXELS_PER_UNIT);
  }
  return dim;
}

std::pair<glm::vec2, glm::vec2> detail::classBounds(const model::Class &p_class) {
  const glm::vec2 pos = p_class.getPos();
  const glm::vec2 dim = classSize(p_class);
  const ImVec2 min    = ImPlot::PlotToPixels(pos.x, pos.y);
  const ImVec2 max    = ImPlot::PlotToPixels(pos.x + dim.x, pos.y + dim.y);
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

/**
 * @brief Connect aligned features with a dashed guide above the relation lines
 */
static void drawGuide(int p_axis, float p_line, float p_start, float p_end) {
  const auto project = [&](float p_value) { return p_axis == 0 ? ImPlot::PlotToPixels(p_line, p_value) : ImPlot::PlotToPixels(p_value, p_line); };
  const int along    = 1 - p_axis;
  auto *plot         = ImPlot::GetPlotDrawList();
  const ImVec2 min   = plot->GetClipRectMin();
  const ImVec2 max   = plot->GetClipRectMax();
  ImVec2 start       = project(p_start);

  // Limit work to the visible span even when the reference is far off screen
  const float first = std::max(start[along], min[along]);
  const float last  = std::min(project(p_end)[along], max[along]);
  if (first >= last || start[p_axis] < min[p_axis] || start[p_axis] > max[p_axis]) {
    return;
  }

  auto *draw = ImGui::GetForegroundDrawList();
  draw->PushClipRect(min, max);
  // Use screen pixels and extend the last dash if a gap would hide the endpoint
  constexpr float dash = 9;
  constexpr float gap  = 5;
  for (start[along] = first; start[along] < last; start[along] += dash + gap) {
    ImVec2 end = start;
    end[along] = start[along] + dash + gap >= last ? last : start[along] + dash;
    draw->AddLine(start, end, IM_COL32(255, 157, 57, 255), 2);
  }
  draw->PopClipRect();
}

/**
 * @brief Choose the closest alignment on each axis before snapping to whole grid units
 */
static glm::ivec2 snapPosition(const model::Class &p_dragged, const model::UML &p_uml, glm::vec2 p_pos, bool p_preview) {
  constexpr float snap_fraction = 0.05f;
  struct Match {
    float distance = FLT_MAX;
    float gap      = FLT_MAX;
    float line;
    float start;
    float end;
  } matches[2];
  const glm::vec2 size = classSize(p_dragged);
  glm::vec2 position   = p_pos;
  for (const auto &[id, other] : p_uml.getClasses()) {
    if (id == p_dragged.getID()) {
      continue;
    }

    const glm::vec2 origin = other.getPos();
    const glm::vec2 extent = classSize(other);
    for (int axis = 0; axis < 2; ++axis) {
      // If several classes share a line, connect to the nearest one along it
      const int along     = 1 - axis;
      const float start   = origin[along];
      const float end     = start + extent[along];
      const float gap     = std::max({ 0.0f, start - p_pos[along] - size[along], p_pos[along] - end });
      auto &best          = matches[axis];
      const auto consider = [&](float p_offset, float p_line) {
        const float candidate = p_line - p_offset;
        const float distance  = std::abs(candidate - p_pos[axis]);
        if (distance <= snap_fraction * extent[axis] && (distance < best.distance || (distance == best.distance && gap < best.gap))) {
          position[axis] = candidate;
          best           = { distance, gap, p_line, start, end };
        }
      };

      // Match centers to centers and either edge to either reference edge
      consider(size[axis] / 2, origin[axis] + extent[axis] / 2);
      for (float edge : { origin[axis], origin[axis] + extent[axis] }) {
        consider(0, edge);
        consider(size[axis], edge);
      }
    }
  }

  // Keep the guide on the reference even when its center falls between grid points
  position = glm::round(position);
  for (int axis = 0; p_preview && axis < 2; ++axis) {
    const auto &match = matches[axis];
    if (match.distance == FLT_MAX) {
      continue;
    }
    // Span both classes from the first outer edge to the last
    const int along   = 1 - axis;
    const float start = std::min(position[along], match.start);
    const float end   = std::max(position[along] + size[along], match.end);
    drawGuide(axis, match.line, start, end);
  }
  return glm::ivec2(position);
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

  // A click without movement must leave nearby classes where they are
  const ImVec2 delta = ImGui::GetMouseDragDelta(button, 0);
  if (delta.x == 0 && delta.y == 0) {
    if (released) {
      m_dragged_class.reset();
    }
    return;
  }

  // Read Shift on every frame, including the drop, so alignment can be toggled mid-drag
  const glm::vec2 desired   = cursor - m_drag_offset;
  const glm::ivec2 position = ImGui::GetIO().KeyShift ? glm::ivec2(glm::round(desired)) : snapPosition(target->get(), p_uml, desired, !released);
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
