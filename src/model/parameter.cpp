#include "parameter.h"

namespace model {

Parameter::Parameter(const Parameter &p_other)
    : Variable() {
  std::lock_guard l(p_other.m_mutex);
  copyVariable(p_other);
  m_const = p_other.m_const;
  m_ptr   = p_other.m_ptr;
}

Parameter &Parameter::operator=(const Parameter &p_other) {
  if (this != &p_other) {
    std::scoped_lock l(m_mutex, p_other.m_mutex);
    copyVariable(p_other);
    m_const = p_other.m_const;
    m_ptr   = p_other.m_ptr;
  }
  return *this;
}

bool Parameter::isConst() const {
  std::lock_guard l(m_mutex);
  return m_const;
}

bool Parameter::isPtr() const {
  std::lock_guard l(m_mutex);
  return m_ptr;
}

void Parameter::setConst(bool p_new_const) {
  std::lock_guard l(m_mutex);
  m_const = p_new_const;
}

void Parameter::setPtr(bool p_new_ptr) {
  std::lock_guard l(m_mutex);
  m_ptr = p_new_ptr;
}

} // namespace model
