#include "relationView.h"

#include "classView.h"
#include "controller/controller.h"

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <implot.h>
#include <ranges>
#include <utility>
#include <vector>

namespace view {

static constexpr float JOINT_RADIUS = 6;

static ImVec2 point(glm::vec2 p_pos) { return { p_pos.x, p_pos.y }; }

/**
 * @brief Limit dash generation to the part of the segment crossing the canvas
 */
static void drawSegment(ImDrawList &p_draw, glm::vec2 p_start, glm::vec2 p_end, bool p_dashed, ImU32 p_color) {
  if (!p_dashed) {
    p_draw.AddLine(point(p_start), point(p_end), p_color, 1.5f);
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
    p_draw.AddLine(point(start), point(end), p_color, 1.5f);
  }
}

/**
 * @brief Project the ordered joints and attach the ends to the current class bounds
 */
static std::vector<glm::vec2> relationPath(const model::Class &p_source, const model::Class &p_destination, const model::Relation &p_relation) {
  const auto [a_min, a_max] = detail::classBounds(p_source);
  const auto [b_min, b_max] = detail::classBounds(p_destination);
  const bool self           = p_source.getID() == p_destination.getID();
  const auto &joints        = p_relation.getJoints();
  if (joints.empty()) {
    // Keep the automatic loop and straight connector until the first manual bend
    if (self) {
      const glm::vec2 middle = (a_min + a_max) / 2.0f;
      const glm::vec2 corner(a_max.x + 32, a_min.y - 32);
      return { { a_max.x, middle.y }, { corner.x, middle.y }, corner, { middle.x, corner.y }, { middle.x, a_min.y } };
    }
    const glm::vec2 middle = (glm::max(a_min, b_min) + glm::min(a_max, b_max)) / 2.0f;
    return { glm::clamp(middle, a_min, a_max), glm::clamp(middle, b_min, b_max) };
  }

  // Endpoints follow class previews while intermediate points stay in diagram space
  std::vector<glm::vec2> path(joints.size() + 2);
  for (size_t i = 0; i < joints.size(); ++i) {
    const auto pixel = ImPlot::PlotToPixels(joints[i].x, joints[i].y);
    path[i + 1]      = { pixel.x, pixel.y };
  }
  path.front() = glm::clamp(path[1], a_min, a_max);
  path.back()  = glm::clamp(path[joints.size()], b_min, b_max);

  // Separate coincident loop endpoints along the edge facing the joint
  if (self && path.front() == path.back()) {
    const auto delta   = glm::abs(path[1] - path.front());
    const int axis     = delta.x > delta.y ? 1 : 0;
    path.front()[axis] = a_min[axis] + (a_max[axis] - a_min[axis]) * 0.75f;
    path.back()[axis]  = a_min[axis] + (a_max[axis] - a_min[axis]) * 0.25f;
  }
  return path;
}

/**
 * @brief Keep the label halfway along the connector when a segment is split
 */
static glm::vec2 usageLabel(const std::vector<glm::vec2> &p_path) {
  float remaining = 0;
  for (size_t i = 1; i < p_path.size(); ++i) {
    remaining += glm::distance(p_path[i - 1], p_path[i]) / 2;
  }
  const ImVec2 size = ImGui::CalcTextSize("<<use>>");
  for (size_t i = 1; i < p_path.size(); ++i) {
    const auto delta   = p_path[i] - p_path[i - 1];
    const float length = glm::length(delta);
    if (length > 0 && remaining <= length) {
      const glm::vec2 offset = std::abs(delta.x) > std::abs(delta.y) ? glm::vec2(-size.x / 2, -size.y - 4) : glm::vec2(6, -size.y / 2);
      return p_path[i - 1] + delta * (remaining / length) + offset;
    }
    remaining -= length;
  }
  return p_path.front();
}

/**
 * @brief Return the closest segment index, or the final point index for a label hit
 */
static std::optional<size_t> hitSegment(const std::vector<glm::vec2> &p_path, model::RelationType p_type) {
  const auto pointer = ImGui::GetMousePos();
  const glm::vec2 mouse(pointer.x, pointer.y);
  float closest = JOINT_RADIUS;
  std::optional<size_t> hit;

  // Include arrowheads and the gaps between dashes in the connector target
  for (size_t i = 0; i + 1 < p_path.size(); ++i) {
    const auto line            = p_path[i + 1] - p_path[i];
    const float length_squared = glm::dot(line, line);
    if (length_squared == 0) {
      continue;
    }
    const float t        = std::clamp(glm::dot(mouse - p_path[i], line) / length_squared, 0.0f, 1.0f);
    const float distance = glm::distance(mouse, p_path[i] + t * line);
    if (distance <= closest) {
      hit     = i;
      closest = distance;
    }
  }
  if (!hit && p_type == model::RelationType::USAGE && p_path[p_path.size() - 2] != p_path.back()) {
    const auto pos  = usageLabel(p_path);
    const auto size = ImGui::CalcTextSize("<<use>>");
    if (ImGui::IsMouseHoveringRect(point(pos), { pos.x + size.x, pos.y + size.y })) {
      return p_path.size() - 1;
    }
  }
  return hit;
}

bool detail::overRelation(const model::Class &p_source, const model::Class &p_destination, const model::Relation &p_relation) {
  return hitSegment(relationPath(p_source, p_destination, p_relation), p_relation.getType()).has_value();
}

/**
 * @brief Find the owner of a diagram-wide relation ID in the current snapshot
 */
static std::pair<model::Class *, model::Relation *> findRelation(model::UML &p_uml, size_t p_id) {
  for (auto &[id, source] : p_uml.getClasses()) {
    if (auto relation = source.getRelation(p_id)) {
      return { &source, &relation->get() };
    }
  }
  return {};
}

/**
 * @brief Keep the preview in sync with a successful controller edit
 */
static bool changeJoints(DrawContext &p_context, size_t p_source, model::Relation &p_relation, std::vector<glm::ivec2> p_joints) {
  const auto controller = p_context.getController();
  if (!controller || !controller->get().changeRelationJoints(p_source, p_relation.getDestination(), p_joints)) {
    ImGui::SetTooltip("Could not update relation joints");
    return false;
  }
  p_relation.setJoints(std::move(p_joints));
  return true;
}

void RelationView::handleAddJoint(model::UML &p_uml, DrawContext &p_context) {
  if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
    return;
  }
  m_selected_relation.reset();
  m_selected_joint.reset();
  if (!p_context.getController() || !ImGui::IsWindowHovered() || ImGui::GetIO().WantTextInput ||
      ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
    return;
  }

  // Classes and their resize grips are drawn above the connectors
  auto &classes = p_uml.getClasses();
  for (const auto &[id, value] : classes) {
    const auto [min, max] = detail::classBounds(value);
    if (detail::overClassBounds(min, max)) {
      return;
    }
  }

  // Pick the last connector drawn at this position
  for (auto &[id, source] : std::views::reverse(classes)) {
    for (auto &relation : std::views::reverse(source.getRelations())) {
      const auto destination = p_uml.getClass(relation.getDestination());
      if (!destination) {
        continue;
      }
      const auto path    = relationPath(source, destination->get(), relation);
      const auto segment = hitSegment(path, relation.getType());
      if (!segment) {
        continue;
      }
      m_selected_relation = relation.getID();

      // Prefer an existing handle over either of its adjacent segments
      const auto mouse = ImGui::GetMousePos();
      const auto pos   = ImPlot::GetPlotMousePos();
      const glm::vec2 cursor(pos.x, pos.y);
      const auto &joints = relation.getJoints();
      float closest      = JOINT_RADIUS;
      for (size_t i = 0; i < joints.size(); ++i) {
        const float distance = glm::distance(path[i + 1], glm::vec2(mouse.x, mouse.y));
        if (distance <= closest) {
          m_selected_joint = i;
          closest          = distance;
        }
      }
      if (m_selected_joint) {
        m_drag_offset = cursor - glm::vec2(joints[*m_selected_joint]);
        return;
      }

      // Automatic self-loop segments all lead to the first user-defined joint
      if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && *segment + 1 < path.size()) {
        const size_t index = std::min(*segment, joints.size());
        const glm::ivec2 joint(glm::round(cursor));
        auto updated = joints;
        updated.insert(updated.begin() + index, joint);
        if (changeJoints(p_context, id, relation, std::move(updated))) {
          m_selected_joint = index;
          m_drag_offset    = cursor - glm::vec2(joint);
        }
      }
      return;
    }
  }
}

void RelationView::handleDragJoint(model::UML &p_uml, DrawContext &p_context) {
  if (ImGui::IsKeyPressed(ImGuiKey_Escape) || !ImGui::IsMousePosValid()) {
    m_selected_relation.reset();
    m_selected_joint.reset();
    return;
  }
  if (!m_selected_relation || !m_selected_joint || (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsMouseReleased(ImGuiMouseButton_Left))) {
    return;
  }

  // Reacquire the selected joint from each frame's snapshot
  const auto [source, relation] = findRelation(p_uml, *m_selected_relation);
  if (!relation || *m_selected_joint >= relation->getJoints().size()) {
    m_selected_joint.reset();
    return;
  }

  // Preserve the grab offset and snap to the same grid as class positions
  const auto pos = ImPlot::GetPlotMousePos();
  const glm::ivec2 joint(glm::round(glm::vec2(pos.x, pos.y) - m_drag_offset));
  if (joint == relation->getJoints()[*m_selected_joint]) {
    return;
  }
  auto joints               = relation->getJoints();
  joints[*m_selected_joint] = joint;
  if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
    if (!changeJoints(p_context, source->getID(), *relation, std::move(joints))) {
      m_selected_joint.reset();
    }
  } else {
    relation->setJoints(std::move(joints));
  }
}

void RelationView::handleRemoveJoint(model::UML &p_uml, DrawContext &p_context) {
  if (!m_selected_relation || !m_selected_joint || !ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
    return;
  }

  // Erase just the selected point, preserving the order of its neighbors
  const auto [source, relation] = findRelation(p_uml, *m_selected_relation);
  if (relation && *m_selected_joint < relation->getJoints().size()) {
    auto joints = relation->getJoints();
    joints.erase(joints.begin() + *m_selected_joint);
    if (!changeJoints(p_context, source->getID(), *relation, std::move(joints))) {
      return;
    }
  }
  m_selected_joint.reset();
}

void RelationView::handleRemoveRelation(model::UML &p_uml, DrawContext &p_context) {
  if (!m_selected_relation || !ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
    return;
  }

  // A single key press must never delete both a joint and its connector
  if (m_selected_joint) {
    handleRemoveJoint(p_uml, p_context);
    return;
  }

  // The controller addresses relations by endpoints, the snapshot by ID
  const auto [source, relation] = findRelation(p_uml, *m_selected_relation);
  if (relation) {
    const auto controller = p_context.getController();
    if (!controller || !controller->get().removeRelation(source->getID(), relation->getDestination())) {
      ImGui::SetTooltip("Could not remove relation");
      return;
    }
    source->removeRelation(*m_selected_relation);
  }
  m_selected_relation.reset();
}

/**
 * @brief Draw the path and its UML marker beneath any joint handles
 */
static void drawConnector(const std::vector<glm::vec2> &p_path, model::RelationType p_type, ImU32 p_connector) {
  const size_t last   = p_path.size() - 1;
  const bool diamond  = p_type == model::RelationType::AGGREGATION || p_type == model::RelationType::COMPOSITION;
  const bool triangle = p_type == model::RelationType::GENERALIZATION || p_type == model::RelationType::REALIZATION;
  const bool dashed = p_type == model::RelationType::REALIZATION || p_type == model::RelationType::DEPENDENCY || p_type == model::RelationType::USAGE;
  auto &draw        = *ImPlot::GetPlotDrawList();

  // Only the segment carrying the arrowhead or diamond needs special drawing
  const size_t marker = diamond ? 0 : last - 1;
  for (size_t i = 0; i < last; ++i) {
    if (i != marker) {
      drawSegment(draw, p_path[i], p_path[i + 1], dashed, p_connector);
    }
  }
  const auto start = p_path[marker];
  const auto end   = p_path[marker + 1];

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
    if (p_type == model::RelationType::COMPOSITION) {
      draw.AddQuadFilled(point(start), point(center - normal), point(base), point(center + normal), p_connector);
    } else {
      draw.AddQuad(point(start), point(center - normal), point(base), point(center + normal), p_connector, 1.5f);
    }
    drawSegment(draw, base, end, false, p_connector);
    return;
  }

  // Generalization and realization share a hollow triangle
  const glm::vec2 base = end - direction * depth;
  drawSegment(draw, start, triangle ? base : end, dashed, p_connector);
  if (triangle) {
    draw.AddTriangle(point(end), point(base + normal), point(base - normal), p_connector, 1.5f);
  } else {
    draw.AddLine(point(end), point(base + normal), p_connector, 1.5f);
    draw.AddLine(point(end), point(base - normal), p_connector, 1.5f);
  }

  if (p_type == model::RelationType::USAGE) {
    draw.AddText(point(usageLabel(p_path)), p_connector, "<<use>>");
  }
}

void RelationView::drawRelation(model::Relation &p_relation, model::UML &p_uml, DrawContext &p_context) {
  const auto *source     = findRelation(p_uml, p_relation.getID()).first;
  const auto destination = p_uml.getClass(p_relation.getDestination());
  if (!source || !destination) {
    return;
  }

  const auto path       = relationPath(*source, destination->get(), p_relation);
  const bool selected   = m_selected_relation == p_relation.getID() && p_context.getController();
  const ImU32 connector = selected ? IM_COL32(130, 207, 240, 255) : IM_COL32(184, 209, 229, 255);
  drawConnector(path, p_relation.getType(), connector);

  // Only user-defined points are editable, including on self-relations
  if (selected) {
    auto &draw = *ImPlot::GetPlotDrawList();
    for (size_t i = 0; i < p_relation.getJoints().size(); ++i) {
      const ImVec2 center = point(path[i + 1]);
      draw.AddCircleFilled(center, JOINT_RADIUS, IM_COL32(19, 34, 52, 255));
      draw.AddCircleFilled(center, JOINT_RADIUS - 2, m_selected_joint == i ? IM_COL32(255, 218, 147, 255) : connector);
    }
  }
}

} // namespace view
