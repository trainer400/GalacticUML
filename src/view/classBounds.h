#pragma once

#include "model/class.h"

#include <algorithm>
#include <implot.h>
#include <utility>

namespace view {

/** @brief Get the projected corners shared by the class outline and its connectors */
inline std::pair<glm::vec2, glm::vec2> classBounds(const model::Class &p_class) {
  const glm::vec2 pos = p_class.getPos();
  glm::vec2 dim       = p_class.getDimensions();

  // A new class has no explicit size yet, so reserve space for its three compartments
  if (dim.x <= 0) {
    dim.x = 200;
  }
  if (dim.y <= 0) {
    dim.y = 48 + 18 * (std::max<size_t>(1, p_class.getAttributes().size()) + std::max<size_t>(1, p_class.getMethods().size()));
  }

  const ImVec2 min = ImPlot::PlotToPixels(pos.x, pos.y);
  const ImVec2 max = ImPlot::PlotToPixels(pos.x + dim.x, pos.y + dim.y);
  return { { min.x, min.y }, { max.x, max.y } };
}

} // namespace view
