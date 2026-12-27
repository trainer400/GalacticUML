#pragma once

#include "model/uml.h"

#include <utility>

struct ImFont;

namespace view {

namespace detail {

/**
 * @brief Pixel distance between consecutive diagram coordinates at 100% zoom
 */
inline constexpr float PIXELS_PER_UNIT = 16.0f;

/**
 * @brief Project the corners shared by the class outline and its connectors
 */
std::pair<glm::vec2, glm::vec2> classBounds(const model::Class &p_class);

} // namespace detail

/**
 * @brief Render a class and its declarations on the active diagram
 */
class ClassView {
public:
  /**
   * @brief Draw the title, attributes and methods of a class from the frame snapshot
   */
  void drawClass(const model::Class &p_class, const model::UML &p_uml);

private:
  ImFont *m_font = nullptr; // Owned by the ImGui font atlas
};

} // namespace view
