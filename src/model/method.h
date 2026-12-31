#pragma once

#include "memberProtection.h"
#include "parameter.h"
#include "serializable.h"

#include <optional>
#include <string>
#include <vector>

namespace model {

/**
 * @brief A method declaration with an ordered parameter list and optional access level
 */
class Method : public Serializable {
public:
  /**
   * @brief Create a non-static method with no specified access level
   */
  Method() = default;

  /**
   * @brief Get the method name
   *
   * @return A copy of the name
   */
  std::string getName() const;

  /**
   * @brief Get the declared return type
   *
   * @return The return type as written in the declaration
   */
  std::string getReturnType() const;

  /**
   * @brief Check whether the method is static
   *
   * @return True if the method is static
   */
  bool isStatic() const;

  /**
   * @brief Get the access level, if specified
   *
   * @return The access level or @c std::nullopt if unspecified
   */
  std::optional<MemberProtection> getProtection() const;

  /**
   * @brief Access the parameters in declaration order
   *
   * @return The stored list by reference, or by value for a temporary object
   */
  std::vector<Parameter> &getParamList() &;
  const std::vector<Parameter> &getParamList() const &;
  std::vector<Parameter> getParamList() &&;
  std::vector<Parameter> getParamList() const && = delete;

  /**
   * @brief Rename the method
   *
   * @param p_new_name New name
   */
  void setName(std::string p_new_name);

  /**
   * @brief Set the declared return type
   *
   * @param p_new_return_type Return type as written in the declaration
   */
  void setReturnType(std::string p_new_return_type);

  /**
   * @brief Replace the entire parameter list
   *
   * @param p_new_parameters Parameters in declaration order
   */
  void setParamList(std::vector<Parameter> p_new_parameters);

  /**
   * @brief Set whether the method is static
   *
   * @param p_new_static True to mark the method as static
   */
  void setStatic(bool p_new_static);

  /**
   * @brief Specify an access level
   *
   * @param p_new_protection New access level
   */
  void setProtection(MemberProtection p_new_protection);

  /**
   * @brief Leave the access level unspecified
   */
  void clearProtection();

  /**
   * @brief Serialize the method to JSON
   */
  std::string toJSON() const override;

  /**
   * @brief Restore a method from JSON
   *
   * @param p_json JSON document to read
   * @return The restored object or @c std::nullopt for invalid input
   */
  static std::optional<Method> createFromJSON(std::string &p_json);

private:
  std::string m_name;
  std::string m_return_type;
  bool m_static = false;
  std::optional<MemberProtection> m_protection;
  std::vector<Parameter> m_param_list;
};

} // namespace model
