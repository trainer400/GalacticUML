#pragma once

#include "model/uml.h"

#include <cstddef>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace controller {

/**
 * @brief Serialize edits to a UML diagram and return independent snapshots
 *
 * Indices are zero-based and refer to the current declaration order
 * An edit that already matches the requested value succeeds without marking a change
 */
class Controller {
public:
  /**
   * @brief Copy the diagram and reset the shared change flag
   *
   * @return An independent snapshot including all classes and relations
   */
  model::UML getUML();

  /**
   * @brief Rename the diagram
   *
   * @param p_new_name New name
   */
  void changeUMLName(std::string p_new_name);

  /**
   * @brief Read the change flag without clearing it
   *
   * @return True if the diagram has changed since the last snapshot
   */
  bool changedFromLastGet() const;

  /**
   * @brief Create a class with a unique name
   *
   * @param p_new_class_name Class name
   * @return The generated class ID or @c std::nullopt if the class could not be added
   */
  std::optional<size_t> addClass(std::string p_new_class_name);

  /**
   * @brief Remove a class and all incoming and outgoing relations
   *
   * @param p_id Class ID
   * @return True if the class existed
   */
  bool removeClass(size_t p_id);

  /**
   * @brief Rename a class
   *
   * @param p_id Class ID
   * @param p_new_name New name
   * @return True on success or false for a missing class or duplicate name
   */
  bool changeClassName(size_t p_id, std::string p_new_name);

  /**
   * @brief Move a class
   *
   * @param p_id Class ID
   * @param p_new_pos Upper left corner in whole diagram units
   * @return True on success or false for an invalid ID or index
   */
  bool changeClassPos(size_t p_id, glm::ivec2 p_new_pos);

  /**
   * @brief Resize a class
   *
   * @param p_id Class ID
   * @param p_new_class_dim Width and height in whole diagram units
   * @return True on success or false for an invalid ID or index
   */
  bool changeClassDimensions(size_t p_id, glm::ivec2 p_new_class_dim);

  /**
   * @brief Set the thread safety property of a represented class
   *
   * @param p_id Class ID
   * @param p_thread_safe Whether the represented class is thread safe
   * @return True on success or false for an invalid ID or index
   */
  bool setClassThreadSafety(size_t p_id, bool p_thread_safe);

  /**
   * @brief Append a method, allowing overloads
   *
   * @param p_id Class ID
   * @param p_new_name New name
   * @return True on success or false for an invalid ID or index
   */
  bool addMethod(size_t p_id, std::string p_new_name);

  /**
   * @brief Remove a single method by index
   *
   * @param p_id Class ID
   * @param p_method_idx Method index in the class
   * @return True on success or false for an invalid ID or index
   */
  bool removeMethod(size_t p_id, size_t p_method_idx);

  /**
   * @brief Rename a single method, allowing overloads
   *
   * @param p_id Class ID
   * @param p_method_idx Method index in the class
   * @param p_new_name New name
   * @return True on success or false for an invalid ID or index
   */
  bool changeMethodName(size_t p_id, size_t p_method_idx, std::string p_new_name);

  /**
   * @brief Set the return type of a method
   *
   * @param p_id Class ID
   * @param p_method_idx Method index in the class
   * @param p_new_return_type New return type
   * @return True on success or false for an invalid ID or index
   */
  bool changeMethodReturnType(size_t p_id, size_t p_method_idx, std::string p_new_return_type);

  /**
   * @brief Set the access level of a method
   *
   * @param p_id Class ID
   * @param p_method_idx Method index in the class
   * @param p_new_protection New access level
   * @return True on success or false for an invalid ID or index
   */
  bool changeMethodProtection(size_t p_id, size_t p_method_idx, model::MemberProtection p_new_protection);

  /**
   * @brief Move one method while preserving the order of the other methods
   *
   * @param p_id Class ID
   * @param p_method_idx Current method index
   * @param p_new_method_idx Final method index
   * @return True on success or false for an invalid ID or index
   */
  bool changeMethodPosition(size_t p_id, size_t p_method_idx, size_t p_new_method_idx);

  /**
   * @brief Set the static qualifier of a method
   *
   * @param p_id Class ID
   * @param p_method_idx Method index in the class
   * @param p_static Whether the method is static
   * @return True on success or false for an invalid ID or index
   */
  bool setMethodStatic(size_t p_id, size_t p_method_idx, bool p_static);

  /**
   * @brief Append an attribute with a unique name in its class
   *
   * @param p_id Class ID
   * @param p_new_attribute_name Attribute name
   * @return True on success or false for an invalid target or duplicate name
   */
  bool addAttribute(size_t p_id, std::string p_new_attribute_name);

  /**
   * @brief Remove an attribute by index
   *
   * @param p_id Class ID
   * @param p_attribute_idx Attribute index in the class
   * @return True on success or false for an invalid ID or index
   */
  bool removeAttribute(size_t p_id, size_t p_attribute_idx);

  /**
   * @brief Rename an attribute within its class
   *
   * @param p_id Class ID
   * @param p_attribute_idx Attribute index in the class
   * @param p_new_name New name
   * @return True on success or false for an invalid target or duplicate name
   */
  bool changeAttributeName(size_t p_id, size_t p_attribute_idx, std::string p_new_name);

  /**
   * @brief Set the declared type of an attribute
   *
   * @param p_id Class ID
   * @param p_attribute_idx Attribute index in the class
   * @param p_new_type New attribute type
   * @return True on success or false for an invalid ID or index
   */
  bool changeAttributeType(size_t p_id, size_t p_attribute_idx, std::string p_new_type);

  /**
   * @brief Set the access level of an attribute
   *
   * @param p_id Class ID
   * @param p_attribute_idx Attribute index in the class
   * @param p_new_protection New access level
   * @return True on success or false for an invalid ID or index
   */
  bool changeAttributeProtection(size_t p_id, size_t p_attribute_idx, model::MemberProtection p_new_protection);

  /**
   * @brief Move one attribute while preserving the order of the other attributes
   *
   * @param p_id Class ID
   * @param p_attribute_idx Current attribute index
   * @param p_new_attribute_idx Final attribute index
   * @return True on success or false for an invalid ID or index
   */
  bool changeAttributePosition(size_t p_id, size_t p_attribute_idx, size_t p_new_attribute_idx);

  /**
   * @brief Append a parameter with a unique name in its method
   *
   * @param p_id Class ID
   * @param p_method_idx Method index in the class
   * @param p_new_param_name Parameter name
   * @return True on success or false for an invalid target or duplicate name
   */
  bool addParameter(size_t p_id, size_t p_method_idx, std::string p_new_param_name);

  /**
   * @brief Remove a parameter by index
   *
   * @param p_id Class ID
   * @param p_method_idx Method index in the class
   * @param p_param_idx Parameter index in the method
   * @return True on success or false for an invalid ID or index
   */
  bool removeParameter(size_t p_id, size_t p_method_idx, size_t p_param_idx);

  /**
   * @brief Rename a parameter within its method
   *
   * @param p_id Class ID
   * @param p_method_idx Method index in the class
   * @param p_parameter_idx Parameter index in the method
   * @param p_new_param_name Parameter name
   * @return True on success or false for an invalid target or duplicate name
   */
  bool changeParameterName(size_t p_id, size_t p_method_idx, size_t p_parameter_idx, std::string p_new_param_name);

  /**
   * @brief Set the declared type of a parameter
   *
   * @param p_id Class ID
   * @param p_method_idx Method index in the class
   * @param p_parameter_idx Parameter index in the method
   * @param p_new_param_type New parameter type
   * @return True on success or false for an invalid ID or index
   */
  bool changeParameterType(size_t p_id, size_t p_method_idx, size_t p_parameter_idx, std::string p_new_param_type);

  /**
   * @brief Set the const qualifier of a parameter
   *
   * @param p_id Class ID
   * @param p_method_idx Method index in the class
   * @param p_parameter_idx Parameter index in the method
   * @param p_const Whether the parameter is const
   * @return True on success or false for an invalid ID or index
   */
  bool setParameterConst(size_t p_id, size_t p_method_idx, size_t p_parameter_idx, bool p_const);

  /**
   * @brief Connect two classes with a directed relation
   *
   * @param p_from_id Source class ID
   * @param p_to_id Destination class ID
   * @param p_type Relation type
   * @return True on insertion or false for a missing class or duplicate destination
   */
  bool addRelation(size_t p_from_id, size_t p_to_id, model::RelationType p_type);

  /**
   * @brief Remove a directed relation
   *
   * @param p_from_id Source class ID
   * @param p_to_id Destination class ID
   * @return True if the relation existed
   */
  bool removeRelation(size_t p_from_id, size_t p_to_id);

  /**
   * @brief Change a relation type while preserving its ID
   *
   * @param p_from_id Source class ID
   * @param p_to_id Destination class ID
   * @param p_new_type New relation type
   * @return True if the relation exists
   */
  bool changeRelationType(size_t p_from_id, size_t p_to_id, model::RelationType p_new_type);

  /**
   * @brief Replace the ordered joints of a directed relation
   *
   * @return True if the relation exists
   */
  bool changeRelationJoints(size_t p_from_id, size_t p_to_id, std::vector<glm::ivec2> p_new_joints);

  /**
   * @brief Replace the diagram only after validating the entire document
   *
   * @param p_json JSON document to import
   * @return True on success or false with the controller unchanged on failure
   */
  bool createUMLFromJSON(std::string &p_json);

  /**
   * @brief Export the diagram without clearing the change flag
   *
   * @return A JSON document or @c std::nullopt if serialization fails
   */
  std::optional<std::string> exportUMLJSON() const;

private:
  mutable std::mutex m_mutex;
  model::UML m_uml_diagram;
  size_t m_class_id_counter    = 0;
  size_t m_relation_id_counter = 0;
  bool m_changed               = false;

  // Each edit holds the controller lock through validation and mutation
  bool editClass(size_t p_id, auto p_edit);
  bool editMethod(size_t p_id, size_t p_method_idx, auto p_edit);
  bool editAttributes(size_t p_id, auto p_edit);
  bool editParameters(size_t p_id, size_t p_method_idx, auto p_edit);
};

} // namespace controller
