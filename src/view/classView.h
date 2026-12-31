#pragma once

#include "drawContext.h"
#include "model/uml.h"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

struct ImFont;

namespace view {

namespace detail {

/**
 * @brief Pixel distance between consecutive diagram coordinates at 100% zoom
 */
inline constexpr float PIXELS_PER_UNIT = 16.0f;

/**
 * @brief Get the bold face registered in the current ImGui atlas
 */
ImFont *titleFont();

/**
 * @brief Resolve automatic dimensions in diagram units for drawing and alignment
 */
glm::vec2 classSize(const model::Class &p_class);

/**
 * @brief Project the corners shared by the class outline and its connectors
 */
std::pair<glm::vec2, glm::vec2> classBounds(const model::Class &p_class);

/**
 * @brief Include the resize grips when testing the class bounds
 */
bool overClassBounds(glm::vec2 p_min, glm::vec2 p_max);

/**
 * @brief Choose the first unused default name, reusing gaps left by renamed or deleted rows
 */
inline std::string unusedName(const auto &p_declarations, const char *p_base) {
  std::string name = p_base;
  for (size_t suffix = 2; std::ranges::any_of(p_declarations, [&](const auto &p_item) { return p_item.getName() == name; }); ++suffix) {
    name = p_base + std::to_string(suffix);
  }
  return name;
}

} // namespace detail

/**
 * @brief Render a class and its declarations on the active diagram
 */
class ClassView {
public:
  /**
   * @brief Draw the title, attributes and methods of a class from the frame snapshot
   */
  void drawClass(model::Class p_class, model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Preview a drag in the frame snapshot and commit its position on release
   */
  void handleDrag(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Resize from a side or corner while keeping the opposite edges fixed
   */
  void handleResize(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Select a method in the active class and edit it on double click or Enter
   */
  void handleMethodChange(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Select an attribute in the active class and edit it on double click or Enter
   */
  void handleAttributeChange(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Start an inline rename on a double click in the class title
   */
  void handleTitleChange(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Append an attribute when its separator button is clicked
   */
  void handleAddAttribute(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Append a method when its separator button is clicked
   */
  void handleAddMethod(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Remove the selected attribute and keep its class selected
   */
  void handleRemoveAttribute(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Remove only the selected method overload and keep its class selected
   */
  void handleRemoveMethod(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Move the selected attribute one row with Ctrl+Up or Ctrl+Down
   */
  void handleChangeAttributePosition(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Move the selected method one row with Ctrl+Up or Ctrl+Down
   */
  void handleChangeMethodPosition(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Remove the selected class or only its highlighted member
   */
  void handleRemoveClass(model::UML &p_uml, DrawContext &p_context);

private:
  std::optional<size_t> m_changed_method;
  std::optional<size_t> m_changed_attribute;
  std::optional<size_t> m_modified_class;
  std::optional<std::string> m_changed_title;
  glm::vec2 m_drag_offset{ 0.0f };
  glm::vec2 m_resize_offset{ 0.0f }; // Zero during a drag
  ImFont *m_font = nullptr;          // Title face owned by the ImGui font atlas
};

} // namespace view
