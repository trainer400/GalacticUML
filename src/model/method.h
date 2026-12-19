#pragma once

#include "memberProtection.h"
#include "parameter.h"

#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace model {

/**
 * @brief A method declaration with an ordered parameter list and optional access level
 */
class Method {
public:
  /**
   * @brief Create a non-static method with no specified access level
   */
  Method() = default;

  /**
   * @brief Copy an existing method
   *
   * @param p_other Source method
   */
  Method(const Method &p_other);

  /**
   * @brief Copy the source method into this method
   *
   * @param p_other Source method
   * @return A reference to this method
   */
  Method &operator=(const Method &p_other);

  /**
   * @brief Move an existing method
   *
   * @param p_other Source method
   */
  Method(Method &&p_other) noexcept;

  /**
   * @brief Move the source method into this method
   *
   * @param p_other Source method
   * @return A reference to this method
   */
  Method &operator=(Method &&p_other) noexcept;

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
   * @brief Copy the parameters in declaration order
   *
   * @return An independent copy of the parameter list
   */
  std::vector<Parameter> getParamList() const;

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

private:
  mutable std::mutex m_mutex;
  std::string m_name;
  std::string m_return_type;
  bool m_static = false;
  std::optional<MemberProtection> m_protection;
  std::vector<Parameter> m_param_list;
};

} // namespace model
