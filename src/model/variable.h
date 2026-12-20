#pragma once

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
  std::string m_name;
  std::string m_type;
};

} // namespace model
