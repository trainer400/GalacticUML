#include "attribute.h"

namespace model {

MemberProtection Attribute::getProtection() const { return m_protection; }

void Attribute::setProtection(MemberProtection p_new_protection) { m_protection = p_new_protection; }

} // namespace model
