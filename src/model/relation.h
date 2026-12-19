#pragma once

#include "relationType.h"

#include <mutex>
#include <string>

namespace model {

/**
 * @brief A relation from the owning class to a destination class
 */
class Relation {
public:
  /**
   * @brief Create a generalization with an empty destination
   */
  Relation() = default;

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
   * @brief Get the destination class name
   *
   * @return A copy of the destination name
   */
  std::string getDestination() const;

  /**
   * @brief Get the relation type
   *
   * @return The kind of relation between the classes
   */
  RelationType getType() const;

  /**
   * @brief Set the destination class name
   *
   * @param p_new_destination New destination name
   */
  void setDestination(std::string p_new_destination);

  /**
   * @brief Set the relation type
   *
   * @param p_new_type New relation type
   */
  void setType(RelationType p_new_type);

private:
  mutable std::mutex m_mutex;
  std::string m_relation_dest;
  RelationType m_type = RelationType::GENERALIZATION;
};

} // namespace model
