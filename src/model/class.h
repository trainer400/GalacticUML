#pragma once

#include "attribute.h"
#include "method.h"
#include "relation.h"
#include "serializable.h"

#include <cstddef>
#include <functional>
#include <glm/vec2.hpp>
#include <optional>
#include <string>
#include <vector>

namespace model {

/**
 * @brief A UML class, its members and its placement in the diagram
 */
class Class : public Serializable {
public:
  /**
   * @brief Create an empty class at the origin with zero dimensions
   *
   * @param p_id Class ID
   */
  explicit Class(size_t p_id);

  /**
   * @brief Get the class ID
   *
   * @return The ID of this class
   */
  size_t getID() const;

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
   * @return The upper left corner in whole diagram units
   */
  glm::ivec2 getPos() const;

  /**
   * @brief Get the width and height on the diagram
   *
   * @return The width and height of the class in diagram units
   */
  glm::ivec2 getDimensions() const;

  /**
   * @brief Access the methods in declaration order
   *
   * @return The stored list by reference, or by value for a temporary object
   */
  std::vector<Method> &getMethods() &;
  const std::vector<Method> &getMethods() const &;
  std::vector<Method> getMethods() &&;
  std::vector<Method> getMethods() const && = delete;

  /**
   * @brief Access the attributes in declaration order
   *
   * @return The stored list by reference, or by value for a temporary object
   */
  std::vector<Attribute> &getAttributes() &;
  const std::vector<Attribute> &getAttributes() const &;
  std::vector<Attribute> getAttributes() &&;
  std::vector<Attribute> getAttributes() const && = delete;

  /**
   * @brief Find a relation by ID
   *
   * @param p_relation_id ID of the relation to find
   * @return A reference to the stored relation or @c std::nullopt if absent
   * @warning Vector reallocation or erasure may invalidate the reference
   */
  std::optional<std::reference_wrapper<Relation>> getRelation(size_t p_relation_id) &;
  std::optional<std::reference_wrapper<const Relation>> getRelation(size_t p_relation_id) const &;

  /**
   * @brief Get a relation from a temporary class without borrowing its storage
   *
   * @param p_relation_id ID of the relation to find
   * @return The relation or @c std::nullopt if absent
   */
  std::optional<Relation> getRelation(size_t p_relation_id) &&;
  std::optional<Relation> getRelation(size_t p_relation_id) const && = delete;

  /**
   * @brief Access the outgoing relations in insertion order
   *
   * @return The stored list by reference, or by value for a temporary object
   */
  std::vector<Relation> &getRelations() &;
  const std::vector<Relation> &getRelations() const &;
  std::vector<Relation> getRelations() &&;
  std::vector<Relation> getRelations() const && = delete;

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
   * @param p_new_pos Upper left corner in whole diagram units
   */
  void setPos(glm::ivec2 p_new_pos);

  /**
   * @brief Set the width and height on the diagram
   *
   * @param p_new_dimensions Width and height in diagram units
   */
  void setDimensions(glm::ivec2 p_new_dimensions);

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

  /**
   * @brief Serialize the class to JSON
   */
  std::string toJSON() const override;

  /**
   * @brief Restore a class from JSON
   *
   * @param p_json JSON document to read
   * @return The restored object or @c std::nullopt for invalid input
   */
  static std::optional<Class> createFromJSON(std::string &p_json);

private:
  size_t m_id;
  std::string m_name;
  bool m_thread_safe = false;
  glm::ivec2 m_pos{ 0 };
  glm::ivec2 m_dim{ 0 };
  std::vector<Method> m_methods;
  std::vector<Attribute> m_attributes;
  std::vector<Relation> m_relations;
};

} // namespace model
