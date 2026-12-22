#pragma once

#include "drawContext.h"

namespace view {

/**
 * @brief An element drawn in the current GUI frame
 */
class DrawableElement {
public:
  virtual ~DrawableElement() = default;

  /**
   * @brief Draw the element with the supplied application context
   */
  virtual void draw(DrawContext &p_context) = 0;
};

} // namespace view
