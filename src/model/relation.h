#pragma once

#include "relationType.h"
#include "serializable.h"

#include <cstddef>
#include <glm/vec2.hpp>
#include <optional>
#include <string>
#include <vector>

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
   * @brief Get the intermediate points in diagram units, ordered from source to destination
   */
  const std::vector<glm::ivec2> &getJoints() const;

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
   * @brief Replace the intermediate points, leaving both endpoints attached to their classes
   */
  void setJoints(std::vector<glm::ivec2> p_new_joints);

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
  std::vector<glm::ivec2> m_joints;
};

} // namespace model
