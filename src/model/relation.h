#pragma once

#include "relationType.h"
#include "serializable.h"

#include <cstddef>
#include <optional>
#include <string>

namespace model {

/**
 * @brief A relation from the owning class to a destination class
 */
class Relation : public Serializable {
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

  /**
   * @brief Serialize the relation to JSON
   */
  std::string toJSON() const override;

  /**
   * @brief Restore a relation from JSON
   *
   * @param p_json JSON document to read
   * @return The restored object or @c std::nullopt for invalid input
   */
  static std::optional<Relation> createFromJSON(std::string &p_json);

private:
  size_t m_relation_id;
  size_t m_relation_dest = 0;
  RelationType m_type    = RelationType::GENERALIZATION;
};

} // namespace model
