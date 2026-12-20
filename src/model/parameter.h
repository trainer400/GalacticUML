#pragma once

#include "variable.h"

namespace model {

/**
 * @brief A method parameter with a const qualifier
 */
class Parameter : public Variable {
public:
  /**
   * @brief Create a parameter without a const qualifier
   */
  Parameter() = default;

  /**
   * @brief Check whether the parameter is const
   *
   * @return True if the parameter has the const qualifier
   */
  bool isConst() const;

  /**
   * @brief Set the const qualifier
   *
   * @param p_new_const True to apply the const qualifier
   */
  void setConst(bool p_new_const);

private:
  bool m_const = false;
};

} // namespace model
