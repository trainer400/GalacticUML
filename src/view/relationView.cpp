#include "relationView.h"

#include "classView.h"

#include <algorithm>
#include <array>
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

/**
 * @brief Return the projected points and segment count for drawing and hit testing
 */
static std::pair<std::array<glm::vec2, 5>, size_t> relationPath(const model::Class &p_source, const model::Class &p_destination) {
  const auto [a_min, a_max] = detail::classBounds(p_source);
  if (p_source.getID() == p_destination.getID()) {
    const glm::vec2 middle = (a_min + a_max) / 2.0f;
    const glm::vec2 corner(a_max.x + 32, a_min.y - 32);
    return { { glm::vec2(a_max.x, middle.y), glm::vec2(corner.x, middle.y), corner, glm::vec2(middle.x, corner.y), glm::vec2(middle.x, a_min.y) },
             4 };
  }

  // On overlapping axes choose the center of the shared interval
  const auto [b_min, b_max] = detail::classBounds(p_destination);
  const glm::vec2 middle    = (glm::max(a_min, b_min) + glm::min(a_max, b_max)) / 2.0f;
  return { { glm::clamp(middle, a_min, a_max), glm::clamp(middle, b_min, b_max) }, 1 };
}

static glm::vec2 usageLabel(glm::vec2 p_start, glm::vec2 p_end) {
  const ImVec2 size      = ImGui::CalcTextSize("<<use>>");
  const auto delta       = glm::abs(p_end - p_start);
  const glm::vec2 offset = delta.x > delta.y ? glm::vec2(-size.x / 2, -size.y - 4) : glm::vec2(6, -size.y / 2);
  return (p_start + p_end) / 2.0f + offset;
}

bool detail::overRelation(const model::Class &p_source, const model::Class &p_destination, model::RelationType p_type) {
  const auto [path, last] = relationPath(p_source, p_destination);
  const auto pointer      = ImGui::GetMousePos();
  const glm::vec2 mouse(pointer.x, pointer.y);

  // Include arrowheads and the gaps between dashes in the connector target
  for (size_t i = 0; i < last; ++i) {
    const auto line            = path[i + 1] - path[i];
    const float length_squared = glm::dot(line, line);
    if (length_squared == 0) {
      continue;
    }
    const float t = std::clamp(glm::dot(mouse - path[i], line) / length_squared, 0.0f, 1.0f);
    if (glm::distance(mouse, path[i] + t * line) <= 6) {
      return true;
    }
  }
  if (p_type == model::RelationType::USAGE && path[last - 1] != path[last]) {
    const auto pos  = usageLabel(path[last - 1], path[last]);
    const auto size = ImGui::CalcTextSize("<<use>>");
    return ImGui::IsMouseHoveringRect(point(pos), { pos.x + size.x, pos.y + size.y });
  }
  return false;
}

void RelationView::drawRelation(size_t p_id_src, const model::Relation &p_relation, const model::UML &p_uml) {
  const auto source      = p_uml.getClass(p_id_src);
  const auto destination = p_uml.getClass(p_relation.getDestination());
  if (!source || !destination) {
    return;
  }

  const model::RelationType type = p_relation.getType();
  const bool diamond             = type == model::RelationType::AGGREGATION || type == model::RelationType::COMPOSITION;
  const bool triangle            = type == model::RelationType::GENERALIZATION || type == model::RelationType::REALIZATION;
  const bool dashed = type == model::RelationType::REALIZATION || type == model::RelationType::DEPENDENCY || type == model::RelationType::USAGE;
  auto &draw        = *ImPlot::GetPlotDrawList();

  // Only the segment carrying the arrowhead or diamond needs special drawing
  const auto [path, last] = relationPath(source->get(), destination->get());
  const size_t marker     = diamond ? 0 : last - 1;
  for (size_t i = 0; i < last; ++i) {
    if (i != marker) {
      drawSegment(draw, path[i], path[i + 1], dashed);
    }
  }
  const auto start = path[marker];
  const auto end   = path[marker + 1];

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
    draw.AddText(point(usageLabel(start, end)), connector, "<<use>>");
  }
}

} // namespace view
