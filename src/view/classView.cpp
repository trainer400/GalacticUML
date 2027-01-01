#include "classView.h"

#include "controller/controller.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <glm/common.hpp>
#include <implot.h>
#include <misc/cpp/imgui_stdlib.h>
#include <ranges>
#include <string>

namespace view {

static constexpr float TITLE_HEIGHT        = 32;
static constexpr float ROW_HEIGHT          = 24;
static constexpr float COMPARTMENT_PADDING = 8;
static constexpr float TITLE_FONT_SIZE     = 30;
static constexpr float FONT_SIZE           = 24;
static constexpr float TEXT_PADDING        = 8;
static constexpr float RESIZE_GRIP         = 5;
static constexpr float ADD_RADIUS          = 10;

// A grab inside a class always has a nonnegative offset from its top left
static constexpr glm::vec2 NO_GRAB{ -1, -1 };

/**
 * @brief Scale the class layout and its mouse targets by the same zoom factor
 */
static float classScale() { return ImPlot::GetPlotSize().x / ImPlot::GetPlotLimits().X.Size() / detail::PIXELS_PER_UNIT; }

/**
 * @brief Locate the separator above either compartment, reserving one row for an empty attribute list
 */
static float separatorY(const model::Class &p_class, float p_top, float p_scale, bool p_methods) {
  float offset = TITLE_HEIGHT;
  if (p_methods) {
    offset += COMPARTMENT_PADDING + ROW_HEIGHT * std::max<size_t>(1, p_class.getAttributes().size());
  }
  return p_top + offset * p_scale;
}

static float rowsTop(const model::Class &p_class, float p_top, float p_scale, bool p_methods) {
  return separatorY(p_class, p_top, p_scale, p_methods) + COMPARTMENT_PADDING * p_scale / 2;
}

/**
 * @brief Fit the title and both compartments to whole grid units
 */
static float contentHeight(const model::Class &p_class) {
  const size_t rows = std::max<size_t>(1, p_class.getAttributes().size()) + std::max<size_t>(1, p_class.getMethods().size());
  return std::ceil((TITLE_HEIGHT + 2 * COMPARTMENT_PADDING + ROW_HEIGHT * rows) / detail::PIXELS_PER_UNIT);
}

glm::vec2 detail::classSize(const model::Class &p_class) {
  glm::vec2 dim = p_class.getDimensions();

  // Round automatic dimensions up to whole grid units
  if (dim.x <= 0) {
    dim.x = std::ceil(200 / detail::PIXELS_PER_UNIT);
  }
  // Keep new rows visible even when the class was resized before the addition
  dim.y = std::max(dim.y, contentHeight(p_class));
  return dim;
}

std::pair<glm::vec2, glm::vec2> detail::classBounds(const model::Class &p_class) {
  const glm::vec2 pos = p_class.getPos();
  const glm::vec2 dim = detail::classSize(p_class);
  const ImVec2 min    = ImPlot::PlotToPixels(pos.x, pos.y);
  const ImVec2 max    = ImPlot::PlotToPixels(pos.x + dim.x, pos.y + dim.y);
  return { { min.x, min.y }, { max.x, max.y } };
}

bool detail::overClassBounds(glm::vec2 p_min, glm::vec2 p_max) {
  return ImGui::IsMouseHoveringRect({ p_min.x - RESIZE_GRIP, p_min.y - RESIZE_GRIP }, { p_max.x + RESIZE_GRIP, p_max.y + RESIZE_GRIP });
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
 * @brief Measure exactly the labels drawn by ClassView at the base zoom
 */
static glm::vec2 minimumSize(const model::Class &p_class, ImFont &p_title_font) {
  const auto width = [](const std::string &p_text) { return ImGui::GetFont()->CalcTextSizeA(FONT_SIZE, FLT_MAX, 0, p_text.c_str()).x; };
  float longest    = p_title_font.CalcTextSizeA(TITLE_FONT_SIZE, FLT_MAX, 0, p_class.getName().c_str()).x;
  for (const auto &attribute : p_class.getAttributes()) {
    longest = std::max(longest, width(visibility(attribute.getProtection()) + declaration(attribute)));
  }
  for (const auto &method : p_class.getMethods()) {
    longest = std::max(longest, width(signature(method)));
  }
  return { std::ceil((longest + 2 * TEXT_PADDING) / detail::PIXELS_PER_UNIT), contentHeight(p_class) };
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
static void snapBounds(const model::UML &p_uml, size_t p_id, glm::vec2 &p_min, glm::vec2 &p_max, glm::vec2 p_side = {}, glm::vec2 p_minimum = {}) {
  // Shift bypasses alignment on both preview and release
  if (ImGui::GetIO().KeyShift) {
    p_min = glm::round(p_min);
    p_max = glm::round(p_max);
    return;
  }

  constexpr float snap_fraction = 0.05f;
  struct Match {
    float distance = FLT_MAX;
    float gap      = FLT_MAX;
    float line;
    float start;
    float end;
  } matches[2];

  const bool moving    = p_side == glm::vec2(0);
  const glm::vec2 size = p_max - p_min;
  glm::vec2 adjustment(0);
  for (const auto &[id, other] : p_uml.getClasses()) {
    if (id == p_id) {
      continue;
    }

    const glm::vec2 origin = other.getPos();
    const glm::vec2 extent = detail::classSize(other);
    for (int axis = 0; axis < 2; ++axis) {
      if (!moving && p_side[axis] == 0) {
        continue;
      }

      // If several classes share a line, connect to the nearest one along it
      const int along     = 1 - axis;
      const float start   = origin[along];
      const float end     = start + extent[along];
      const float gap     = std::max({ 0.0f, start - p_max[along], p_min[along] - end });
      auto &best          = matches[axis];
      const auto consider = [&](float p_feature, float p_line, float p_factor = 1) {
        const float delta    = p_line - p_feature;
        const float distance = std::abs(delta);
        const float shift    = delta * p_factor;
        if (distance > snap_fraction * extent[axis] || size[axis] + p_side[axis] * shift < p_minimum[axis]) {
          return;
        }
        if (distance < best.distance || (distance == best.distance && gap < best.gap)) {
          adjustment[axis] = shift;
          best             = { distance, gap, p_line, start, end };
        }
      };

      // Moving one edge shifts the center by half as much
      consider((p_min[axis] + p_max[axis]) / 2, origin[axis] + extent[axis] / 2, moving ? 1 : 2);
      for (float edge : { origin[axis], origin[axis] + extent[axis] }) {
        if (p_side[axis] <= 0) {
          consider(p_min[axis], edge);
        }
        if (p_side[axis] >= 0) {
          consider(p_max[axis], edge);
        }
      }
    }
  }

  // Round only the moving edges, preserving the original size during a drag
  for (int axis = 0; axis < 2; ++axis) {
    if (p_side[axis] <= 0) {
      p_min[axis] = std::round(p_min[axis] + adjustment[axis]);
    }
    if (moving) {
      p_max[axis] = p_min[axis] + size[axis];
    } else if (p_side[axis] > 0) {
      p_max[axis] = std::round(p_max[axis] + adjustment[axis]);
    }
  }

  // Span both classes from the first outer edge to the last
  if (!ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
    for (int axis = 0; axis < 2; ++axis) {
      const auto &match = matches[axis];
      if (match.distance != FLT_MAX) {
        const int along = 1 - axis;
        drawGuide(axis, match.line, std::min(p_min[along], match.start), std::max(p_max[along], match.end));
      }
    }
  }
}

/**
 * @brief Preview movement through the release frame without changing the model on a simple click
 */
static model::Class *activeClass(model::UML &p_uml, size_t p_id) {
  const ImVec2 delta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0);
  const auto target  = p_uml.getClass(p_id);
  return !target || (delta.x == 0 && delta.y == 0) ? nullptr : &target->get();
}

enum class ClassTarget { Body, AddAttribute, AddMethod };

static float buttonRadius(float p_width, float p_scale) { return std::min(p_width / 2, ADD_RADIUS * p_scale); }

/**
 * @brief Center the button on its separator and leave room for the right resize grip
 */
static ImVec2 buttonCenter(glm::vec2 p_min, glm::vec2 p_max, float p_y, float p_radius) {
  const float inset = std::min((p_max.x - p_min.x) / 2, p_radius + std::max(RESIZE_GRIP + 1, p_radius * 0.6f));
  return { p_max.x - inset, p_y };
}

static float distanceToButton(ImVec2 p_center) {
  const ImVec2 mouse = ImGui::GetMousePos();
  return std::hypot(mouse.x - p_center.x, mouse.y - p_center.y);
}

/**
 * @brief Give the buttons priority over moving, resizing and editing the class
 */
static ClassTarget classTarget(const model::Class &p_class, glm::vec2 p_min, glm::vec2 p_max) {
  const float scale  = classScale();
  const float radius = buttonRadius(p_max.x - p_min.x, scale);
  for (const auto target : { ClassTarget::AddAttribute, ClassTarget::AddMethod }) {
    const float y = separatorY(p_class, p_min.y, scale, target == ClassTarget::AddMethod);
    if (distanceToButton(buttonCenter(p_min, p_max, y, radius)) <= radius) {
      return target;
    }
  }
  return ClassTarget::Body;
}

/**
 * @brief Pick the last class drawn under the pointer, even when it obscures another class
 */
static const model::Class *hoveredClass(const model::UML &p_uml, ClassTarget p_target = ClassTarget::Body, ImGuiHoveredFlags p_flags = 0) {
  if (ImGui::IsWindowHovered(p_flags)) {
    for (const auto &[id, value] : std::views::reverse(p_uml.getClasses())) {
      const auto [min, max] = detail::classBounds(value);
      if (ImGui::IsMouseHoveringRect({ min.x, min.y }, { max.x, max.y })) {
        return classTarget(value, min, max) == p_target ? &value : nullptr;
      }
    }
  }
  return nullptr;
}

static constexpr const char *METHOD_POPUP    = "##method";
static constexpr const char *ATTRIBUTE_POPUP = "##attribute";

/**
 * @brief A selected declaration only blocks other interactions while its settings are open
 */
static bool memberEditorOpen() { return ImGui::IsPopupOpen(METHOD_POPUP) || ImGui::IsPopupOpen(ATTRIBUTE_POPUP); }

void ClassView::handleAddAttribute(model::UML &p_uml, DrawContext &p_context) {
  if (m_changed_title || memberEditorOpen() || !ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
    return;
  }
  const auto *value     = hoveredClass(p_uml, ClassTarget::AddAttribute);
  const auto controller = p_context.getController();
  if (value && controller && !controller->get().addAttribute(value->getID(), detail::unusedName(value->getAttributes(), "attribute"))) {
    ImGui::SetTooltip("Could not add attribute");
  }
}

void ClassView::handleAddMethod(model::UML &p_uml, DrawContext &p_context) {
  if (m_changed_title || memberEditorOpen() || !ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
    return;
  }
  const auto *value     = hoveredClass(p_uml, ClassTarget::AddMethod);
  const auto controller = p_context.getController();
  if (value && controller && !controller->get().addMethod(value->getID(), detail::unusedName(value->getMethods(), "method"))) {
    ImGui::SetTooltip("Could not add method");
  }
}

void ClassView::handleRemoveClass(model::UML &p_uml, DrawContext &p_context) {
  if (!m_modified_class || m_changed_title) {
    return;
  }

  // Dispatch once so a new selection cannot be deleted by the same key press
  if (m_changed_attribute) {
    handleRemoveAttribute(p_uml, p_context);
    return;
  }
  if (m_changed_method) {
    handleRemoveMethod(p_uml, p_context);
    return;
  }

  const auto controller = p_context.getController();
  if (!controller || !controller->get().removeClass(*m_modified_class)) {
    ImGui::SetTooltip("Could not remove class");
    return;
  }

  p_uml.removeClass(*m_modified_class);
  m_modified_class.reset();
}

/**
 * @brief Select a row in display order, falling back to the last row after a deletion
 */
static void selectMemberRow(const model::Class &p_class, std::optional<size_t> &p_attribute, std::optional<size_t> &p_method, size_t p_row) {
  const size_t attributes = p_class.getAttributes().size();
  const size_t total      = attributes + p_class.getMethods().size();
  p_attribute.reset();
  p_method.reset();
  if (total == 0) {
    return;
  }

  const size_t row = std::min(p_row, total - 1);
  if (row < attributes) {
    p_attribute = row;
  } else {
    p_method = row - attributes;
  }
}

void ClassView::handleRemoveAttribute(model::UML &p_uml, DrawContext &p_context) {
  if (!m_modified_class || !m_changed_attribute) {
    return;
  }

  const auto target     = p_uml.getClass(*m_modified_class);
  const auto controller = p_context.getController();
  if (!target || *m_changed_attribute >= target->get().getAttributes().size() || !controller ||
      !controller->get().removeAttribute(*m_modified_class, *m_changed_attribute)) {
    ImGui::SetTooltip("Could not remove attribute");
    return;
  }

  // The next declaration moves into the vacated row, even across the separator
  auto &attributes = target->get().getAttributes();
  attributes.erase(attributes.begin() + *m_changed_attribute);
  selectMemberRow(target->get(), m_changed_attribute, m_changed_method, *m_changed_attribute);
}

void ClassView::handleRemoveMethod(model::UML &p_uml, DrawContext &p_context) {
  if (!m_modified_class || !m_changed_method) {
    return;
  }

  const auto target     = p_uml.getClass(*m_modified_class);
  const auto controller = p_context.getController();
  if (!target || *m_changed_method >= target->get().getMethods().size() || !controller ||
      !controller->get().removeMethod(*m_modified_class, *m_changed_method)) {
    ImGui::SetTooltip("Could not remove method");
    return;
  }

  // Use the same index in the snapshot so other overloads remain visible
  auto &methods = target->get().getMethods();
  methods.erase(methods.begin() + *m_changed_method);
  selectMemberRow(target->get(), m_changed_attribute, m_changed_method, target->get().getAttributes().size() + *m_changed_method);
}

/**
 * @brief Move within the selected compartment and keep the highlight on the same declaration
 */
static void moveMember(auto &p_members, size_t &p_index, auto p_move) {
  const bool up   = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_UpArrow);
  const bool down = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_DownArrow);
  if (up == down || p_index >= p_members.size() || (up && p_index == 0) || (down && p_index + 1 == p_members.size())) {
    return;
  }

  const size_t next = up ? p_index - 1 : p_index + 1;
  if (!p_move(next)) {
    ImGui::SetTooltip("Could not move member");
    return;
  }

  // Reflect the controller edit in the snapshot drawn this frame
  std::swap(p_members[p_index], p_members[next]);
  p_index = next;
}

void ClassView::handleChangeAttributePosition(model::UML &p_uml, DrawContext &p_context) {
  if (!m_modified_class || !m_changed_attribute) {
    return;
  }
  const auto target     = p_uml.getClass(*m_modified_class);
  const auto controller = p_context.getController();
  if (target && controller) {
    moveMember(target->get().getAttributes(), *m_changed_attribute,
               [&](size_t p_next) { return controller->get().changeAttributePosition(*m_modified_class, *m_changed_attribute, p_next); });
  }
}

void ClassView::handleChangeMethodPosition(model::UML &p_uml, DrawContext &p_context) {
  if (!m_modified_class || !m_changed_method) {
    return;
  }
  const auto target     = p_uml.getClass(*m_modified_class);
  const auto controller = p_context.getController();
  if (target && controller) {
    moveMember(target->get().getMethods(), *m_changed_method,
               [&](size_t p_next) { return controller->get().changeMethodPosition(*m_modified_class, *m_changed_method, p_next); });
  }
}

void ClassView::handleDrag(model::UML &p_uml, DrawContext &p_context) {
  if (m_changed_title || (m_modified_class && (memberEditorOpen() || m_resize_offset != glm::vec2(0) || m_drag_offset == NO_GRAB))) {
    return;
  }

  // Keep the grab point in diagram units across pan and zoom
  const ImPlotPoint mouse = ImPlot::GetPlotMousePos();
  const glm::vec2 cursor(mouse.x, mouse.y);
  if (!m_modified_class) {
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
      // A click outside the settings popup can select another class immediately
      if (const auto *value = hoveredClass(p_uml, ClassTarget::Body, ImGuiHoveredFlags_AllowWhenBlockedByPopup)) {
        m_modified_class = value->getID();
        m_resize_offset  = glm::vec2(0);
        m_drag_offset    = cursor - glm::vec2(value->getPos());
      }
    }
    return;
  }

  auto *target = activeClass(p_uml, *m_modified_class);
  if (!target) {
    return;
  }

  glm::vec2 position = cursor - m_drag_offset;
  glm::vec2 end      = position + detail::classSize(*target);
  snapBounds(p_uml, target->getID(), position, end);
  if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
    const auto controller = p_context.getController();
    if (!controller || !controller->get().changeClassPos(target->getID(), position)) {
      return;
    }
  }
  target->setPos(position);
}

/**
 * @brief Indicate the grabbed edge or diagonal with the platform cursor
 */
static void resizeCursor(glm::vec2 p_offset) {
  if (p_offset.x == 0 || p_offset.y == 0) {
    ImGui::SetMouseCursor(p_offset.x == 0 ? ImGuiMouseCursor_ResizeNS : ImGuiMouseCursor_ResizeEW);
  } else {
    ImGui::SetMouseCursor(p_offset.x * p_offset.y > 0 ? ImGuiMouseCursor_ResizeNWSE : ImGuiMouseCursor_ResizeNESW);
  }
}

/**
 * @brief Traverse declarations in display order, skipping empty compartments
 */
static void selectAdjacentMember(const model::Class &p_class, std::optional<size_t> &p_attribute, std::optional<size_t> &p_method, bool p_up) {
  const size_t attributes = p_class.getAttributes().size();
  const size_t total      = attributes + p_class.getMethods().size();
  if (total == 0) {
    return;
  }

  // Start at the nearest end when only the class is selected
  size_t row = p_up ? total - 1 : 0;
  if (p_attribute || p_method) {
    row = p_attribute ? *p_attribute : attributes + *p_method;
    if ((p_up && row == 0) || (!p_up && row + 1 >= total)) {
      return;
    }
    row = p_up ? row - 1 : row + 1;
  }

  selectMemberRow(p_class, p_attribute, p_method, row);
}

void ClassView::handleResize(model::UML &p_uml, DrawContext &p_context) {
  constexpr auto button   = ImGuiMouseButton_Left;
  const bool pressed      = ImGui::IsMouseClicked(button);
  const bool canvas_click = pressed && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup);
  if (m_changed_title || (memberEditorOpen() && !canvas_click)) {
    return;
  }

  // Keep the previous ID until we know which class received the press
  const auto previous = m_modified_class;
  const bool active   = ImGui::IsMouseDown(button) || ImGui::IsMouseReleased(button);
  if (pressed || ImGui::IsKeyPressed(ImGuiKey_Escape) || (active && !ImGui::IsMousePosValid()) ||
      (m_modified_class && !p_uml.getClasses().contains(*m_modified_class))) {
    m_modified_class.reset();
    m_changed_method.reset();
    m_changed_attribute.reset();
  }

  // A finished resize or add-button press must not block keyboard editing
  if (!active) {
    m_resize_offset = glm::vec2(0);
    m_drag_offset   = glm::vec2(0);
  }

  // Plain arrows change the selection without editing the diagram
  if (m_modified_class && !active && ImGui::IsWindowFocused() && !ImGui::GetIO().WantTextInput && ImGui::GetIO().KeyMods == 0) {
    const bool up   = ImGui::IsKeyPressed(ImGuiKey_UpArrow);
    const bool down = ImGui::IsKeyPressed(ImGuiKey_DownArrow);
    if (up != down) {
      selectAdjacentMember(p_uml.getClasses().at(*m_modified_class), m_changed_attribute, m_changed_method, up);
    }
  }

  const ImPlotPoint mouse = ImPlot::GetPlotMousePos();
  const glm::vec2 cursor(mouse.x, mouse.y);

  // Keep the selection after release while allowing hover feedback on every class
  if (!m_modified_class || !active) {
    if ((!canvas_click && !ImGui::IsWindowHovered()) || !ImGui::IsMousePosValid()) {
      return;
    }

    // Test the topmost class first, including a narrow band outside its border
    const ImVec2 pointer = ImGui::GetMousePos();
    for (const auto &[id, value] : std::views::reverse(p_uml.getClasses())) {
      const auto [min, max] = detail::classBounds(value);
      if (!detail::overClassBounds(min, max)) {
        continue;
      }
      if (classTarget(value, min, max) != ClassTarget::Body) {
        // The button consumes the press, including the part overlapping a row
        if (pressed && previous == id) {
          m_modified_class = id;
          m_resize_offset  = glm::vec2(0);
          m_drag_offset    = NO_GRAB;
        }
        return;
      }

      // Signed offsets from the center identify the moving edges, with zero for an untouched axis
      glm::vec2 offset = cursor - glm::vec2(value.getPos()) - detail::classSize(value) / 2.0f;
      for (int axis = 0; axis < 2; ++axis) {
        const float inset = std::min(RESIZE_GRIP, (max[axis] - min[axis]) / 4);
        if (pointer[axis] > min[axis] + inset && pointer[axis] < max[axis] - inset) {
          offset[axis] = 0;
        }
      }
      if (offset != glm::vec2(0)) {
        resizeCursor(offset);
      }

      // Only a previously selected class can receive a row click
      if (pressed && (offset != glm::vec2(0) || previous == id)) {
        m_modified_class = id;
        m_resize_offset  = offset;
        m_drag_offset    = cursor - glm::vec2(value.getPos());
      }
      return;
    }
    return;
  }

  if (m_resize_offset == glm::vec2(0)) {
    return;
  }
  resizeCursor(m_resize_offset);
  auto *target = activeClass(p_uml, *m_modified_class);
  if (!target) {
    return;
  }
  m_font = detail::titleFont();

  // The snapshot still has the original size, including automatic dimensions
  const glm::vec2 size    = detail::classSize(*target);
  const glm::vec2 minimum = minimumSize(*target, *m_font);
  const glm::vec2 side    = glm::sign(m_resize_offset);
  glm::vec2 min           = target->getPos();
  glm::vec2 max           = min + size;
  const glm::vec2 delta   = cursor - (min + size / 2.0f + m_resize_offset);
  for (int axis = 0; axis < 2; ++axis) {
    if (side[axis] < 0) {
      min[axis] = std::min(min[axis] + delta[axis], max[axis] - minimum[axis]);
    } else if (side[axis] > 0) {
      max[axis] = std::max(max[axis] + delta[axis], min[axis] + minimum[axis]);
    }
  }
  snapBounds(p_uml, target->getID(), min, max, side, minimum);

  // Preserve automatic sizing on any axis that did not change
  glm::ivec2 dimensions = target->getDimensions();
  for (int axis = 0; axis < 2; ++axis) {
    if (max[axis] - min[axis] != size[axis]) {
      dimensions[axis] = int(max[axis] - min[axis]);
    }
  }

  // Commit through the existing controller operations only on release
  const glm::ivec2 position(min);
  if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
    const auto controller = p_context.getController();
    const size_t id       = target->getID();
    if (!controller || !controller->get().changeClassDimensions(id, dimensions) ||
        (position != target->getPos() && !controller->get().changeClassPos(id, position))) {
      return;
    }
  }
  target->setPos(position);
  target->setDimensions(dimensions);
}

/**
 * @brief Use the bold face at the current popup text size
 */
static void settingsTitle(const char *p_title) {
  ImGui::PushFont(detail::titleFont(), 0);
  ImGui::TextUnformatted(p_title);
  ImGui::PopFont();
  ImGui::Separator();
}

/**
 * @brief Return a new protection level only when the user selects one
 */
static std::optional<model::MemberProtection> protectionCombo(std::optional<model::MemberProtection> p_protection) {
  static constexpr std::pair<model::MemberProtection, const char *> levels[] = {
    { model::MemberProtection::PRIVATE, "Private" },
    { model::MemberProtection::PUBLIC, "Public" },
    { model::MemberProtection::PROTECTED, "Protected" },
  };

  const auto current = std::ranges::find_if(levels, [&](const auto &p_level) { return p_level.first == p_protection; });
  std::optional<model::MemberProtection> selected;
  ImGui::SetNextItemWidth(ImGui::CalcTextSize("Unspecified").x + 2 * ImGui::GetStyle().FramePadding.x + ImGui::GetFrameHeight());
  if (ImGui::BeginCombo("Protection", current == std::end(levels) ? "Unspecified" : current->second)) {
    for (const auto &[level, label] : levels) {
      if (ImGui::Selectable(label, p_protection == level)) {
        selected = level;
      }
    }
    ImGui::EndCombo();
  }
  return selected;
}

/**
 * @brief Focus the name on opening and let typing extend the existing text
 */
static bool memberNameInput(std::string &p_name) {
  if (ImGui::IsWindowAppearing()) {
    ImGui::SetKeyboardFocusHere();
  }

  // Keyboard activation selects the whole name by default, mouse clicks place the caret directly
  const bool changed = ImGui::InputText("Name", &p_name, ImGuiInputTextFlags_CallbackAlways, [](ImGuiInputTextCallbackData *p_data) {
    if (p_data->EventActivated && !ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
      p_data->SetSelection(p_data->BufTextLen, p_data->BufTextLen);
    }
    return 0;
  });

  // Escape can close the popup immediately when the focused name has no edits to undo
  if (ImGui::IsItemDeactivated() && !ImGui::IsItemDeactivatedAfterEdit() && ImGui::IsKeyChordPressed(ImGuiKey_Escape)) {
    ImGui::CloseCurrentPopup();
  }
  return changed;
}

/**
 * @brief Edit the selected attribute while keeping duplicate names out of the model
 */
static void editAttribute(controller::Controller &p_controller, size_t p_id, size_t p_index, const model::Attribute &p_attribute) {
  settingsTitle("Attribute Settings");

  // Keep both fields aligned and leave a rejected name available for correction
  const float labels = std::max(ImGui::CalcTextSize("Name").x, ImGui::CalcTextSize("Type").x) + ImGui::GetStyle().ItemInnerSpacing.x;
  std::string name   = p_attribute.getName();
  std::string type   = p_attribute.getType();
  ImGui::SetNextItemWidth(-labels);
  if (memberNameInput(name) && !p_controller.changeAttributeName(p_id, p_index, name)) {
    ImGui::TextUnformatted("Name already in use");
  }
  ImGui::SetNextItemWidth(-labels);
  if (ImGui::InputText("Type", &type) && !p_controller.changeAttributeType(p_id, p_index, type)) {
    ImGui::CloseCurrentPopup();
  }

  ImGui::Separator();
  const auto protection = protectionCombo(p_attribute.getProtection());
  if (protection && !p_controller.changeAttributeProtection(p_id, p_index, *protection)) {
    ImGui::CloseCurrentPopup();
  }
}

/**
 * @brief Apply each field through the controller while ImGui keeps the active text buffer
 */
static void editMethod(controller::Controller &p_controller, size_t p_id, size_t p_index, const model::Method &p_method) {
  settingsTitle("Method Settings");

  // Leave the same space for both labels to align the text boxes
  const float labels = ImGui::CalcTextSize("Return Type").x + ImGui::GetStyle().ItemInnerSpacing.x;
  std::string name   = p_method.getName();
  std::string type   = p_method.getReturnType();
  bool is_static     = p_method.isStatic();
  ImGui::SetNextItemWidth(-labels);
  if (memberNameInput(name) && !p_controller.changeMethodName(p_id, p_index, name)) {
    ImGui::CloseCurrentPopup();
  }
  ImGui::SetNextItemWidth(-labels);
  if (ImGui::InputText("Return Type", &type) && !p_controller.changeMethodReturnType(p_id, p_index, type)) {
    ImGui::CloseCurrentPopup();
  }

  ImGui::Separator();

  const auto protection = protectionCombo(p_method.getProtection());
  if (protection && !p_controller.changeMethodProtection(p_id, p_index, *protection)) {
    ImGui::CloseCurrentPopup();
  }

  // Align the end of the checkbox label with the right edge of the popup content
  constexpr auto static_label = "Static method";
  const float checkbox_width  = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize(static_label).x;
  ImGui::SameLine();
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - checkbox_width));
  if (ImGui::Checkbox(static_label, &is_static) && !p_controller.setMethodStatic(p_id, p_index, is_static)) {
    ImGui::CloseCurrentPopup();
  }
  ImGui::Separator();

  // Align the add button with the right edge of the parameter table
  const auto &parameters = p_method.getParamList();
  const float button     = ImGui::GetFrameHeight();
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted("Parameters");
  ImGui::SameLine();
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - button);
  if (ImGui::Button("+", { button, button })) {
    if (!p_controller.addParameter(p_id, p_index, detail::unusedName(parameters, "param"))) {
      ImGui::CloseCurrentPopup();
    }
  }
  ImGui::SetItemTooltip("Add parameter");

  // Share the remaining width between the two editable text columns
  if (!ImGui::BeginTable("##parameters", 4, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) {
    return;
  }
  ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
  ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthStretch);
  ImGui::TableSetupColumn("Const", ImGuiTableColumnFlags_WidthFixed, std::max(button, ImGui::CalcTextSize("Const").x));
  ImGui::TableSetupColumn("##remove", ImGuiTableColumnFlags_WidthFixed, button);

  // Center headers and square controls within the same padded cells as the full-width inputs
  const auto centerInCell = [](float p_width) {
    const float space = ImGui::GetContentRegionAvail().x - p_width;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, space * 0.5f));
  };
  ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
  for (int column = 0; column < ImGui::TableGetColumnCount(); ++column) {
    ImGui::TableNextColumn();
    const char *label = ImGui::TableGetColumnName();
    centerInCell(ImGui::CalcTextSize(label, nullptr, true).x);
    ImGui::TableHeader(label);
  }

  for (size_t i = 0; i < parameters.size(); ++i) {
    // Keep widget IDs stable when a parameter is renamed
    ImGui::PushID(static_cast<int>(i));
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    std::string param_name = parameters[i].getName();
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputText("##name", &param_name) && !p_controller.changeParameterName(p_id, p_index, i, param_name)) {
      ImGui::TextUnformatted("Name already in use");
    }

    ImGui::TableNextColumn();
    std::string param_type = parameters[i].getType();
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputText("##type", &param_type) && !p_controller.changeParameterType(p_id, p_index, i, param_type)) {
      ImGui::CloseCurrentPopup();
    }

    ImGui::TableNextColumn();
    centerInCell(button);
    bool is_const = parameters[i].isConst();
    if (ImGui::Checkbox("##const", &is_const) && !p_controller.setParameterConst(p_id, p_index, i, is_const)) {
      ImGui::CloseCurrentPopup();
    }

    // The frame snapshot keeps the row indices stable until the next draw
    ImGui::TableNextColumn();
    centerInCell(button);
    if (ImGui::Button("-", { button, button }) && !p_controller.removeParameter(p_id, p_index, i)) {
      ImGui::CloseCurrentPopup();
    }
    ImGui::SetItemTooltip("Remove parameter");
    ImGui::PopID();
  }
  ImGui::EndTable();
}

/**
 * @brief Place the popup on the roomier side of the row and scroll long parameter lists
 */
static void positionMemberEditor(const model::Class &p_class, size_t p_index, bool p_methods) {
  const auto &viewport = *ImGui::GetWindowViewport();
  const auto origin    = detail::classBounds(p_class).first;
  const float scale    = classScale();
  const float top      = rowsTop(p_class, origin.y, scale, p_methods) + p_index * ROW_HEIGHT * scale;
  const float bottom   = top + ROW_HEIGHT * scale;
  const float above    = std::clamp(top - viewport.WorkPos.y, 0.0f, viewport.WorkSize.y);
  const float below    = std::clamp(viewport.WorkPos.y + viewport.WorkSize.y - bottom, 0.0f, viewport.WorkSize.y);

  const float width = std::min(32 * ImGui::GetFontSize(), viewport.WorkSize.x);
  const float x     = std::clamp(origin.x, viewport.WorkPos.x, viewport.WorkPos.x + viewport.WorkSize.x - width);
  const float y     = viewport.WorkPos.y + (above > below ? above : viewport.WorkSize.y - below);
  ImGui::SetNextWindowPos({ x, y }, ImGuiCond_Always, { 0, above > below ? 1.0f : 0.0f });
  ImGui::SetNextWindowSizeConstraints({ width, 0 }, { width, std::max(above, below) });
}

/**
 * @brief Select a row in the active class and open its settings on double click or Enter
 */
static void handleMemberChange(model::UML &p_uml, DrawContext &p_context, size_t p_class_id, std::optional<size_t> &p_index, bool p_methods) {
  if (!p_index && !ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
    return;
  }

  const char *popup = p_methods ? METHOD_POPUP : ATTRIBUTE_POPUP;
  const auto target = p_uml.getClass(p_class_id);
  const auto count  = [p_methods](const model::Class &p_class) { return p_methods ? p_class.getMethods().size() : p_class.getAttributes().size(); };
  if (!p_index && target) {
    const auto &value = target->get();
    // Exclude the padding on either side of the member rows
    const float scale = classScale();
    const float top   = rowsTop(value, detail::classBounds(value).first.y, scale, p_methods);
    const float row   = (ImGui::GetMousePos().y - top) / (ROW_HEIGHT * scale);
    if (row < 0 || row >= count(value)) {
      return;
    }
    p_index = static_cast<size_t>(row);
    if (!ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
      return;
    }
    ImGui::OpenPopup(popup);
  }

  // The selected row may disappear between snapshots
  if (!target || *p_index >= count(target->get())) {
    p_index.reset();
  }

  // Leave Enter to the active editor while a field or popup has focus
  const bool enter = ImGui::IsKeyChordPressed(ImGuiKey_Enter) || ImGui::IsKeyChordPressed(ImGuiKey_KeypadEnter);
  if (p_index && enter && ImGui::IsWindowFocused() && !ImGui::GetIO().WantTextInput && !ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
      !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
    ImGui::OpenPopup(popup);
  }
  if (!ImGui::IsPopupOpen(popup)) {
    return;
  }
  const auto controller = p_context.getController();
  if (p_index) {
    positionMemberEditor(target->get(), *p_index, p_methods);
  }

  // Restore padding inside the editor even when the canvas fills its window
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 10, 10 });
  ImGui::SetNextWindowBgAlpha(1.0f);
  if (ImGui::BeginPopup(popup)) {
    // Let the popup consume Escape before the next press clears the selection
    if (!p_index || !controller || ImGui::Shortcut(ImGuiKey_Escape)) {
      ImGui::CloseCurrentPopup();
    } else if (p_methods) {
      editMethod(controller->get(), p_class_id, *p_index, target->get().getMethods()[*p_index]);
    } else {
      editAttribute(controller->get(), p_class_id, *p_index, target->get().getAttributes()[*p_index]);
    }
    ImGui::EndPopup();
  }
  ImGui::PopStyleVar();
}

void ClassView::handleMethodChange(model::UML &p_uml, DrawContext &p_context) {
  if (m_modified_class && m_resize_offset == glm::vec2(0) && m_drag_offset != NO_GRAB && !m_changed_title && !m_changed_attribute) {
    handleMemberChange(p_uml, p_context, *m_modified_class, m_changed_method, true);
  }
}

void ClassView::handleAttributeChange(model::UML &p_uml, DrawContext &p_context) {
  if (m_modified_class && m_resize_offset == glm::vec2(0) && m_drag_offset != NO_GRAB && !m_changed_title && !m_changed_method) {
    handleMemberChange(p_uml, p_context, *m_modified_class, m_changed_attribute, false);
  }
}

void ClassView::handleTitleChange(model::UML &p_uml, DrawContext &p_context) {
  if (m_changed_title) {
    // The draft belongs to this class only, even if the diagram changes during editing
    if (!p_uml.getClass(*m_modified_class) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
      m_changed_title.reset();
    }
    return;
  }
  if (memberEditorOpen() || !ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) || !p_context.getController()) {
    return;
  }

  // Use the same projected title band and stacking order as the drawing pass
  const auto *value = hoveredClass(p_uml);
  if (value && ImGui::GetMousePos().y < detail::classBounds(*value).first.y + TITLE_HEIGHT * classScale()) {
    m_modified_class = value->getID();
    m_changed_method.reset();
    m_changed_attribute.reset();
    m_changed_title = value->getName();
  }
}

/**
 * @brief Mark the resize targets in screen pixels, shrinking them on very small boxes
 */
static void drawResizeHandles(ImDrawList &p_draw, glm::vec2 p_min, glm::vec2 p_max) {
  constexpr ImU32 rim    = IM_COL32(105, 127, 149, 255);
  const glm::vec2 size   = p_max - p_min;
  const glm::vec2 center = (p_min + p_max) / 2.0f;
  const float radius     = std::min({ RESIZE_GRIP, size.x / 5, size.y / 5 });

  // Keep the side bars parallel to the edge and clear of both corners
  const auto bar = [&](float p_x, float p_y, float p_dx, float p_dy) {
    const ImVec2 min(p_x - p_dx, p_y - p_dy);
    const ImVec2 max(p_x + p_dx, p_y + p_dy);
    p_draw.AddRectFilled(min, max, IM_COL32_WHITE, radius);
    p_draw.AddRect(min, max, rim, radius);
  };
  for (float x : { p_min.x, p_max.x }) {
    bar(x, center.y, radius / 2, std::min(12.0f, size.y / 4));
    for (float y : { p_min.y, p_max.y }) {
      p_draw.AddCircleFilled({ x, y }, radius, IM_COL32_WHITE);
      p_draw.AddCircle({ x, y }, radius, rim);
    }
  }
  for (float y : { p_min.y, p_max.y }) {
    bar(center.x, y, std::min(12.0f, size.x / 4), radius / 2);
  }
}

/**
 * @brief Center the title using the input font and leave overflowing names free to scroll
 */
static float titlePadding(float p_width, const char *p_name) {
  const float width = ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize(), FLT_MAX, 0, p_name).x;
  return std::max(0.0f, (p_width - width) / 2);
}

void ClassView::drawClass(model::Class p_class, model::UML &p_uml, DrawContext &p_context) {
  const auto [min, max] = detail::classBounds(p_class);
  const ImVec2 top_left(min.x, min.y);
  const ImVec2 bottom_right(max.x, max.y);
  const bool selected      = m_modified_class == p_class.getID();
  const bool editing_title = selected && m_changed_title;
  // Keep the active input alive if the user pans the title out of view
  if (!editing_title && !ImGui::IsRectVisible(top_left, bottom_right)) {
    return;
  }

  m_font = detail::titleFont();

  // Keep the text and compartments aligned with the zoomed rectangle
  const float scale          = classScale();
  const float title_size     = TITLE_FONT_SIZE * scale;
  const float size           = FONT_SIZE * scale;
  const float row            = ROW_HEIGHT * scale;
  const float title_end      = separatorY(p_class, min.y, scale, false);
  const float attributes_end = separatorY(p_class, min.y, scale, true);
  const float attributes_top = title_end + COMPARTMENT_PADDING * scale / 2;
  const float methods_top    = attributes_end + COMPARTMENT_PADDING * scale / 2;
  constexpr ImU32 ink        = IM_COL32(19, 34, 52, 255);
  constexpr ImU32 line       = IM_COL32(91, 131, 157, 255);
  constexpr ImU32 paper      = IM_COL32(228, 241, 249, 255);

  auto *draw = ImPlot::GetPlotDrawList();
  draw->AddRectFilled(top_left, bottom_right, paper);
  draw->PushClipRect(top_left, bottom_right, true);
  draw->AddRectFilled(top_left, { max.x, title_end }, IM_COL32(130, 207, 240, 255));
  draw->AddLine({ min.x, title_end }, { max.x, title_end }, line);
  draw->AddLine({ min.x, attributes_end }, { max.x, attributes_end }, line);

  // Preserve fractional row positions as well as character spacing
  const ImDrawListFlags flags = draw->Flags;
  draw->Flags |= ImDrawListFlags_TextNoPixelSnap;

  if (editing_title) {
    // Match the input frame to the title at the current zoom
    ImGui::SetCursorScreenPos(top_left);
    ImGui::PushFont(m_font, title_size);
    const float width  = max.x - min.x;
    const float height = title_end - min.y;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, { titlePadding(width, m_changed_title->c_str()), (height - ImGui::GetFontSize()) / 2 });
    ImGui::SetNextItemWidth(width);

    // Recenter the edited buffer before ImGui draws the text, selection and caret this frame
    constexpr auto input_flags = ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackEdit;
    const bool enter           = ImGui::InputText("##classTitle", &*m_changed_title, input_flags, [](ImGuiInputTextCallbackData *p_data) {
      ImGui::GetStyle().FramePadding.x = titlePadding(ImGui::GetItemRectSize().x, p_data->Buf);
      return 0;
    });
    ImGui::PopStyleVar();
    ImGui::PopFont();

    // Keep rejected names available for correction and leave the snapshot unchanged
    if (enter || ImGui::IsItemDeactivated()) {
      const auto controller = p_context.getController();
      if (controller && !controller->get().changeClassName(p_class.getID(), *m_changed_title)) {
        ImGui::SetKeyboardFocusHere(-1);
      } else {
        m_changed_title.reset();
        if (!enter) {
          m_modified_class.reset();
        }
      }
    }
    if (m_changed_title && std::ranges::any_of(p_uml.getClasses(), [&](const auto &entry) {
          return entry.first != p_class.getID() && entry.second.getName() == *m_changed_title;
        })) {
      draw->AddRect(top_left, { max.x, title_end }, IM_COL32(232, 63, 63, 255), 0.0f, 3.0f);
      ImGui::SetItemTooltip("Class name already in use");
    }
  } else {
    // Center the class name in the title bar at the current zoom
    const std::string name = p_class.getName();
    const float width      = m_font->CalcTextSizeA(title_size, FLT_MAX, 0, name.c_str()).x;
    const float x          = (min.x + max.x - width) / 2;
    const float y          = (min.y + title_end - title_size) / 2;
    draw->AddText(m_font, title_size, { x, y }, ink, name.c_str());
  }

  // Highlight only the selected declaration, behind its text
  if (selected && (m_changed_method || m_changed_attribute)) {
    const float top = m_changed_method ? methods_top + *m_changed_method * row : attributes_top + *m_changed_attribute * row;
    draw->AddRectFilled({ min.x, top }, { max.x, top + row }, IM_COL32(255, 218, 147, 255));
  }

  // Draw declarations in the regular face and clip them at the class boundary
  auto *regular    = ImGui::GetFont();
  const float left = min.x + TEXT_PADDING * scale;
  float cursor     = attributes_top + (row - size) / 2;
  for (const auto &attribute : p_class.getAttributes()) {
    const std::string text = visibility(attribute.getProtection()) + declaration(attribute);
    draw->AddText(regular, size, { left, cursor }, ink, text.c_str());
    cursor += row;
  }

  cursor = methods_top + (row - size) / 2;
  for (const auto &method : p_class.getMethods()) {
    draw->AddText(regular, size, { left, cursor }, ink, signature(method).c_str());
    cursor += row;
  }
  draw->Flags = flags;

  // Hide separator buttons while a class is grabbed for moving or resizing
  const bool editing = memberEditorOpen();
  const bool grabbed = m_modified_class && ImGui::IsMouseDown(ImGuiMouseButton_Left) && (m_resize_offset != glm::vec2(0) || m_drag_offset != NO_GRAB);
  if (p_context.getController() && !editing && !m_changed_title && !grabbed && ImGui::IsWindowHovered()) {
    const float radius = buttonRadius(max.x - min.x, scale);
    const auto button  = [&](float p_y, ClassTarget p_target) {
      const ImVec2 center  = buttonCenter(min, max, p_y, radius);
      const float distance = distanceToButton(center);
      if (distance > 2 * radius) {
        return;
      }

      // Allow approaches from outside the right edge, but respect overlapping classes
      const bool hovered = distance <= radius;
      if (ImGui::IsMouseHoveringRect(top_left, bottom_right)) {
        const auto *value = hoveredClass(p_uml, hovered ? p_target : ClassTarget::Body);
        if (!value || value->getID() != p_class.getID()) {
          return;
        }
      }
      if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
      }

      const float arm    = radius * 0.5f;
      const float stroke = std::max(1.0f, 2 * scale);
      draw->AddCircleFilled(center, radius, hovered ? IM_COL32(0, 111, 173, 255) : IM_COL32(38, 84, 119, 255));
      draw->AddLine({ center.x - arm, center.y }, { center.x + arm, center.y }, paper, stroke);
      draw->AddLine({ center.x, center.y - arm }, { center.x, center.y + arm }, paper, stroke);
    };
    button(title_end, ClassTarget::AddAttribute);
    button(attributes_end, ClassTarget::AddMethod);
  }
  draw->PopClipRect();
  draw->AddRect(top_left, bottom_right, line);
  if (selected && !editing && !editing_title && p_context.getController()) {
    drawResizeHandles(*draw, min, max);
  }
}

} // namespace view
