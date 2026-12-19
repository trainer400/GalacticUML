#pragma once

#include <mutex>
#include <string>

namespace model {

/**
 * @brief Name and type shared by attributes and parameters
 */
class Variable {
public:
  /**
   * @brief Create a variable with an empty name and type
   */
  Variable() = default;

  /**
   * @brief Copy an existing variable
   *
   * @param p_other Source variable
   */
  Variable(const Variable &p_other);

  /**
   * @brief Copy the source variable into this variable
   *
   * @param p_other Source variable
   * @return A reference to this variable
   */
  Variable &operator=(const Variable &p_other);

  /**
   * @brief Get the variable name
   *
   * @return A copy of the name
   */
  std::string getName() const;

  /**
   * @brief Get the declared type
   *
   * @return The type as written in the declaration
   */
  std::string getType() const;

  /**
   * @brief Rename the variable
   *
   * @param p_new_name New name
   */
  void setName(std::string p_new_name);

  /**
   * @brief Set the declared type
   *
   * @param p_new_type Type as written in the declaration
   */
  void setType(std::string p_new_type);

private:
  // Derived values use the same lock to copy the entire declaration
  friend class Attribute;
  friend class Parameter;
  mutable std::mutex m_mutex;
  std::string m_name;
  std::string m_type;

  /**
   * @brief Copy the name and type while the caller holds the required locks
   *
   * @param p_other Variable whose name and type are copied
   */
  void copyVariable(const Variable &p_other);
};

} // namespace model
