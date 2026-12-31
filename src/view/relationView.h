#pragma once

#include "model/uml.h"

namespace view {

namespace detail {

/**
 * @brief Check whether the mouse is over a connector or its label
 */
bool overRelation(const model::Class &p_source, const model::Class &p_destination, model::RelationType p_type);

} // namespace detail

/**
 * @brief Render directed UML relations on the active diagram
 */
class RelationView {
public:
  /**
   * @brief Resolve both endpoints from the same frame snapshot
   */
  void drawRelation(size_t p_id_src, const model::Relation &p_relation, const model::UML &p_uml);
};

} // namespace view
