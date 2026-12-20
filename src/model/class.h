#pragma once

#include "attribute.h"
#include "method.h"
#include "relation.h"

#include <cstddef>
#include <glm/vec2.hpp>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace model {

/**
 * @brief A UML class, its members and its placement in the diagram
 */
class Class {
public:
  /**
   * @brief Create an empty class at the origin with zero dimensions
   *
   * @param p_id Class ID
   */
  explicit Class(size_t p_id);

  /**
   * @brief Copy an existing class
   *
   * @param p_other Source class
   */
  Class(const Class &p_other);

  /**
   * @brief Copy the source class into this class
   *
   * @param p_other Source class
   * @return A reference to this class
   */
  Class &operator=(const Class &p_other);

  /**
   * @brief Get the class ID
   *
   * @return The ID of this class
   */
  size_t getId() const;

  /**
   * @brief Get the class name
   *
   * @return A copy of the name
   */
  std::string getName() const;

  /**
   * @brief Check whether the represented class is marked as thread safe
   *
   * @return True if the class is marked as thread safe in the model
   */
  bool isThreadSafe() const;

  /**
   * @brief Get the position on the diagram
   *
   * @return The horizontal and vertical coordinates of the class
   */
  glm::vec2 getPos() const;

  /**
   * @brief Get the width and height on the diagram
   *
   * @return The width and height of the class in diagram units
   */
  glm::vec2 getDimensions() const;

  /**
   * @brief Copy the methods in declaration order
   *
   * @return An independent copy of the methods, including overloads
   */
  std::vector<Method> getMethods() const;

  /**
   * @brief Copy the attributes in declaration order
   *
   * @return An independent copy of the attributes
   */
  std::vector<Attribute> getAttributes() const;

  /**
   * @brief Find a relation by ID
   *
   * @param p_relation_id ID of the relation to find
   * @return A copy of the relation or @c std::nullopt if absent
   */
  std::optional<Relation> getRelation(size_t p_relation_id) const;

  /**
   * @brief Copy the outgoing relations in insertion order
   *
   * @return An independent copy of the relations
   */
  std::vector<Relation> getRelations() const;

  /**
   * @brief Rename the class
   *
   * @param p_new_name New name
   */
  void setName(std::string p_new_name);

  /**
   * @brief Set the thread safety property of the represented class
   *
   * @param p_new_thread_safe True to mark the represented class as thread safe
   */
  void setThreadSafe(bool p_new_thread_safe);

  /**
   * @brief Move the class on the diagram
   *
   * @param p_new_pos Horizontal and vertical coordinates in the diagram
   */
  void setPos(glm::vec2 p_new_pos);

  /**
   * @brief Set the width and height on the diagram
   *
   * @param p_new_dimensions Width and height in diagram units
   */
  void setDimensions(glm::vec2 p_new_dimensions);

  /**
   * @brief Replace all methods
   *
   * @param p_new_methods Methods in declaration order
   */
  void setMethods(std::vector<Method> p_new_methods);

  /**
   * @brief Replace all attributes
   *
   * @param p_new_attributes Attributes in declaration order
   */
  void setAttributes(std::vector<Attribute> p_new_attributes);

  /**
   * @brief Append a method, preserving overloads
   *
   * @param p_new_method Method to append
   */
  void addMethod(Method p_new_method);

  /**
   * @brief Append an attribute
   *
   * @param p_new_attribute Attribute to append
   */
  void addAttribute(Attribute p_new_attribute);

  /**
   * @brief Remove every overload with the given name
   *
   * @param p_to_remove_method Exact method name shared by the overloads to remove
   */
  void removeMethod(std::string p_to_remove_method);

  /**
   * @brief Remove every attribute with the given name
   *
   * @param p_to_remove_attribute Exact name of the attributes to remove
   */
  void removeAttribute(std::string p_to_remove_attribute);

  /**
   * @brief Append a relation if both its ID and destination are unique within this class
   *
   * @param p_new_relation Relation to append
   * @return True on insertion or false if the ID or destination already exists
   */
  [[nodiscard]] bool addRelation(Relation p_new_relation);

  /**
   * @brief Remove a relation by ID if present
   *
   * @param p_relation_id ID of the relation to remove
   */
  void removeRelation(size_t p_relation_id);

private:
  mutable std::mutex m_mutex;
  size_t m_id;
  std::string m_name;
  bool m_thread_safe = false;
  glm::vec2 m_pos{ 0.0f };
  glm::vec2 m_dim{ 0.0f };
  std::vector<Method> m_methods;
  std::vector<Attribute> m_attributes;
  std::vector<Relation> m_relations;
};

} // namespace model
