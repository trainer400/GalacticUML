#pragma once

#include "drawContext.h"
#include "model/uml.h"

#include <optional>

namespace view {

namespace detail {

/**
 * @brief Check whether the mouse is over a connector or its label
 */
bool overRelation(const model::Class &p_source, const model::Class &p_destination, const model::Relation &p_relation);

} // namespace detail

/**
 * @brief Render directed UML relations on the active diagram
 */
class RelationView {
public:
  /**
   * @brief Resolve both endpoints from the same frame snapshot
   */
  void drawRelation(model::Relation &p_relation, model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Select a connector or joint and insert a joint on a segment double click
   */
  void handleAddJoint(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Preview a joint drag and commit it on release unless cancelled with Escape
   */
  void handleDragJoint(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Delete the selected joint while keeping the relation selected
   */
  void handleRemoveJoint(model::UML &p_uml, DrawContext &p_context);

  /**
   * @brief Delete the selected relation unless a joint takes priority
   */
  void handleRemoveRelation(model::UML &p_uml, DrawContext &p_context);

private:
  std::optional<size_t> m_selected_relation;
  std::optional<size_t> m_selected_joint;
  glm::vec2 m_drag_offset{ 0.0f };
};

} // namespace view
