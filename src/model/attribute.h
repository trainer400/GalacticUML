#pragma once

#include "memberProtection.h"
#include "variable.h"

namespace model {

/**
 * @brief A data member with an explicit access level
 */
class Attribute : public Variable {
public:
  /**
   * @brief Create a private attribute
   */
  Attribute() = default;

  /**
   * @brief Get the attribute's access level
   *
   * @return The access level of the attribute
   */
  MemberProtection getProtection() const;

  /**
   * @brief Set the attribute's access level
   *
   * @param p_new_protection New access level
   */
  void setProtection(MemberProtection p_new_protection);

private:
  MemberProtection m_protection = MemberProtection::PRIVATE;
};

} // namespace model
