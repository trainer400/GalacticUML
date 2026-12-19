#pragma once

#include "relationType.h"

#include <cstddef>
#include <mutex>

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
   * @brief Copy an existing relation
   *
   * @param p_other Source relation
   */
  Relation(const Relation &p_other);

  /**
   * @brief Copy the source relation into this relation
   *
   * @param p_other Source relation
   * @return A reference to this relation
   */
  Relation &operator=(const Relation &p_other);

  /**
   * @brief Move an existing relation
   *
   * @param p_other Source relation
   */
  Relation(Relation &&p_other) noexcept;

  /**
   * @brief Move the source relation into this relation
   *
   * @param p_other Source relation
   * @return A reference to this relation
   */
  Relation &operator=(Relation &&p_other) noexcept;

  /**
   * @brief Get the relation ID
   *
   * @return The ID of this relation
   */
  size_t getId() const;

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
  mutable std::mutex m_mutex;
  size_t m_relation_id;
  size_t m_relation_dest = 0;
  RelationType m_type    = RelationType::GENERALIZATION;
};

} // namespace model
