#include "relationView.h"

#include "classView.h"

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <implot.h>

namespace view {

static constexpr ImU32 connector = IM_COL32(184, 209, 229, 255);

static ImVec2 point(glm::vec2 p_pos) { return { p_pos.x, p_pos.y }; }

/**
 * @brief Limit dash generation to the part of the segment crossing the canvas
 */
static void drawSegment(ImDrawList &p_draw, glm::vec2 p_start, glm::vec2 p_end, bool p_dashed) {
  if (!p_dashed) {
    p_draw.AddLine(point(p_start), point(p_end), connector, 1.5f);
    return;
  }

  const float length = glm::distance(p_start, p_end);
  if (length == 0) {
    return;
  }
  const glm::vec2 direction = (p_end - p_start) / length;
  const ImVec2 min          = p_draw.GetClipRectMin();
  const ImVec2 max          = p_draw.GetClipRectMax();
  const glm::vec2 center((min.x + max.x) / 2, (min.y + max.y) / 2);
  const float radius  = std::hypot(max.x - min.x, max.y - min.y) / 2;
  const double middle = glm::dot(center - p_start, direction);
  const double first  = std::max(0.0, std::floor((middle - radius) / 10) * 10);
  const double last   = std::min<double>(length, middle + radius);
  for (double offset = first; offset < last; offset += 10) {
    const glm::vec2 start = p_start + direction * float(offset);
    const glm::vec2 end   = p_start + direction * std::min(length, float(offset + 6));
    p_draw.AddLine(point(start), point(end), connector, 1.5f);
  }
}

void RelationView::drawRelation(size_t p_id_src, const model::Relation &p_relation, const model::UML &p_uml) {
  const auto source      = p_uml.getClass(p_id_src);
  const auto destination = p_uml.getClass(p_relation.getDestination());
  if (!source || !destination) {
    return;
  }

  // On overlapping axes choose the center of the shared interval
  // On separated axes clamp to the two closest edges
  const auto [a_min, a_max] = detail::classBounds(source->get());
  const auto [b_min, b_max] = detail::classBounds(destination->get());
  const glm::vec2 middle    = (glm::max(a_min, b_min) + glm::min(a_max, b_max)) / 2.0f;
  glm::vec2 start           = glm::clamp(middle, a_min, a_max);
  glm::vec2 end             = glm::clamp(middle, b_min, b_max);

  const model::RelationType type = p_relation.getType();
  const bool diamond             = type == model::RelationType::AGGREGATION || type == model::RelationType::COMPOSITION;
  const bool triangle            = type == model::RelationType::GENERALIZATION || type == model::RelationType::REALIZATION;
  const bool dashed = type == model::RelationType::REALIZATION || type == model::RelationType::DEPENDENCY || type == model::RelationType::USAGE;
  auto &draw        = *ImPlot::GetPlotDrawList();

  // A self-relation needs a visible path outside the class
  if (p_id_src == p_relation.getDestination()) {
    start = { a_max.x, middle.y };
    end   = { middle.x, a_min.y };
    const glm::vec2 corner(a_max.x + 32, a_min.y - 32);
    const glm::vec2 right(corner.x, start.y);
    const glm::vec2 top(end.x, corner.y);
    drawSegment(draw, right, corner, dashed);
    drawSegment(draw, corner, top, dashed);
    if (diamond) {
      drawSegment(draw, top, end, dashed);
      end = right;
    } else {
      drawSegment(draw, start, right, dashed);
      start = top;
    }
  }

  // Touching or overlapping classes leave no visible straight segment
  const float distance = glm::distance(start, end);
  if (distance == 0) {
    return;
  }
  const glm::vec2 direction = (end - start) / distance;
  const float depth         = std::min(distance, diamond ? 18.0f : 12.0f);
  const glm::vec2 normal    = glm::vec2(-direction.y, direction.x) * (depth / (diamond ? 3.0f : 2.0f));

  // Aggregation and composition mark the owning class at the source
  if (diamond) {
    const glm::vec2 base   = start + direction * depth;
    const glm::vec2 center = (start + base) / 2.0f;
    if (type == model::RelationType::COMPOSITION) {
      draw.AddQuadFilled(point(start), point(center - normal), point(base), point(center + normal), connector);
    } else {
      draw.AddQuad(point(start), point(center - normal), point(base), point(center + normal), connector, 1.5f);
    }
    drawSegment(draw, base, end, false);
    return;
  }

  // Generalization and realization share a hollow triangle
  const glm::vec2 base = end - direction * depth;
  drawSegment(draw, start, triangle ? base : end, dashed);
  if (triangle) {
    draw.AddTriangle(point(end), point(base + normal), point(base - normal), connector, 1.5f);
  } else {
    draw.AddLine(point(end), point(base + normal), connector, 1.5f);
    draw.AddLine(point(end), point(base - normal), connector, 1.5f);
  }

  if (type == model::RelationType::USAGE) {
    const ImVec2 size      = ImGui::CalcTextSize("<<use>>");
    const glm::vec2 center = (start + end) / 2.0f;
    const glm::vec2 offset = std::abs(direction.x) > std::abs(direction.y) ? glm::vec2(-size.x / 2, -size.y - 4) : glm::vec2(6, -size.y / 2);
    draw.AddText(point(center + offset), connector, "<<use>>");
  }
}

} // namespace view
