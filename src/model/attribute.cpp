#include "attribute.h"

namespace model {

Attribute::Attribute(const Attribute &p_other)
    : Variable() {
  std::lock_guard l(p_other.m_mutex);
  copyVariable(p_other);
  m_protection = p_other.m_protection;
}

Attribute &Attribute::operator=(const Attribute &p_other) {
  if (this != &p_other) {
    std::scoped_lock l(m_mutex, p_other.m_mutex);
    copyVariable(p_other);
    m_protection = p_other.m_protection;
  }
  return *this;
}

MemberProtection Attribute::getProtection() const {
  std::lock_guard l(m_mutex);
  return m_protection;
}

void Attribute::setProtection(MemberProtection p_new_protection) {
  std::lock_guard l(m_mutex);
  m_protection = p_new_protection;
}

} // namespace model
