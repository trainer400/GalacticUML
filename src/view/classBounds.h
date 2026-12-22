#pragma once

#include "model/class.h"

#include <algorithm>
#include <cmath>
#include <implot.h>
#include <utility>

namespace view {

/** @brief Pixel distance between consecutive diagram coordinates at 100% zoom */
inline constexpr float PIXELS_PER_UNIT = 16.0f;

/** @brief Fit all rows and at least one row per compartment into whole grid units */
inline int classHeight(size_t p_attributes, size_t p_methods) {
  const size_t rows = std::max<size_t>(1, p_attributes) + std::max<size_t>(1, p_methods);
  return static_cast<int>(std::ceil((48 + 18 * rows) / PIXELS_PER_UNIT));
}

/** @brief Get the projected corners shared by the class outline and its connectors */
inline std::pair<glm::vec2, glm::vec2> classBounds(const model::Class &p_class) {
  const glm::vec2 pos = p_class.getPos();
  glm::vec2 dim       = p_class.getDimensions();

  // A new class has no explicit size yet, so reserve space for its three compartments
  if (dim.x <= 0) {
    dim.x = std::ceil(200 / PIXELS_PER_UNIT);
  }
  if (dim.y <= 0) {
    dim.y = classHeight(p_class.getAttributes().size(), p_class.getMethods().size());
  }

  const ImVec2 min = ImPlot::PlotToPixels(pos.x, pos.y);
  const ImVec2 max = ImPlot::PlotToPixels(pos.x + dim.x, pos.y + dim.y);
  return { { min.x, min.y }, { max.x, max.y } };
}

} // namespace view
