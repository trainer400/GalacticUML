#pragma once

#include "relationType.h"

#include <cstddef>

namespace model {

/**
 * @brief A relation from the owning class to a destination class
 */
class Relation {
public:
  /**
   * @brief Create a generalization with destination ID zero
   *
   * @param p_id Relation ID
   */
  explicit Relation(size_t p_id);

  /**
   * @brief Get the relation ID
   *
   * @return The ID of this relation
   */
  size_t getID() const;

  /**
   * @brief Get the destination of this relation
   *
   * @return The ID of the destination class
   */
  size_t getDestination() const;

  /**
   * @brief Get the relation type
   *
   * @return The kind of relation between the classes
   */
  RelationType getType() const;

  /**
   * @brief Set the destination class ID
   *
   * @param p_new_destination New destination class ID
   */
  void setDestination(size_t p_new_destination);

  /**
   * @brief Set the relation type
   *
   * @param p_new_type New relation type
   */
  void setType(RelationType p_new_type);

private:
  size_t m_relation_id;
  size_t m_relation_dest = 0;
  RelationType m_type    = RelationType::GENERALIZATION;
};

} // namespace model
