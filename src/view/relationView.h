#pragma once

#include "model/uml.h"

namespace view {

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
