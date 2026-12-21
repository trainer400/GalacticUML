#pragma once

#include "model/uml.h"

namespace view {

/** @brief Render a class and its declarations on the active diagram */
class ClassView {
public:
  /** @brief Draw the title, attributes and methods of a class from the frame snapshot */
  void drawClass(const model::Class &p_class, const model::UML &p_uml);
};

} // namespace view
