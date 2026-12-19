#include "variable.h"

#include <utility>

namespace model {

Variable::Variable(const Variable &p_other) {
  std::lock_guard l(p_other.m_mutex);
  copyVariable(p_other);
}

Variable &Variable::operator=(const Variable &p_other) {
  if (this != &p_other) {
    std::scoped_lock l(m_mutex, p_other.m_mutex);
    copyVariable(p_other);
  }
  return *this;
}

void Variable::copyVariable(const Variable &p_other) {
  m_name = p_other.m_name;
  m_type = p_other.m_type;
}

std::string Variable::getName() const {
  std::lock_guard l(m_mutex);
  return m_name;
}

std::string Variable::getType() const {
  std::lock_guard l(m_mutex);
  return m_type;
}

void Variable::setName(std::string p_new_name) {
  std::lock_guard l(m_mutex);
  m_name = std::move(p_new_name);
}

void Variable::setType(std::string p_new_type) {
  std::lock_guard l(m_mutex);
  m_type = std::move(p_new_type);
}

} // namespace model
