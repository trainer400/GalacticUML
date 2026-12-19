#pragma once

#include "variable.h"

namespace model {

/**
 * @brief A method parameter with independent const and pointer flags
 */
class Parameter : public Variable {
public:
  /**
   * @brief Create a parameter with the const and pointer flags cleared
   */
  Parameter() = default;

  /**
   * @brief Copy an existing parameter
   *
   * @param p_other Source parameter
   */
  Parameter(const Parameter &p_other);

  /**
   * @brief Copy the source parameter into this parameter
   *
   * @param p_other Source parameter
   * @return A reference to this parameter
   */
  Parameter &operator=(const Parameter &p_other);

  /**
   * @brief Check whether the parameter is const
   *
   * @return True if the parameter has the const qualifier
   */
  bool isConst() const;

  /**
   * @brief Check whether the parameter is a pointer
   *
   * @return True if the parameter is a pointer
   */
  bool isPtr() const;

  /**
   * @brief Set the const qualifier
   *
   * @param p_new_const True to apply the const qualifier
   */
  void setConst(bool p_new_const);

  /**
   * @brief Set whether the parameter is a pointer
   *
   * @param p_new_ptr True to declare a pointer parameter
   */
  void setPtr(bool p_new_ptr);

private:
  bool m_const = false;
  bool m_ptr   = false;
};

} // namespace model
