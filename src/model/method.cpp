#include "method.h"

#include <utility>

namespace model {

Method::Method(const Method &p_other) { *this = p_other; }

Method &Method::operator=(const Method &p_other) {
  if (this != &p_other) {
    std::scoped_lock l(m_mutex, p_other.m_mutex);
    m_name        = p_other.m_name;
    m_return_type = p_other.m_return_type;
    m_static      = p_other.m_static;
    m_protection  = p_other.m_protection;
    m_param_list  = p_other.m_param_list;
  }
  return *this;
}

Method::Method(Method &&p_other) noexcept { *this = std::move(p_other); }

Method &Method::operator=(Method &&p_other) noexcept {
  if (this != &p_other) {
    // Transfer the parameter storage when a class rearranges its methods
    std::scoped_lock l(m_mutex, p_other.m_mutex);
    m_name        = std::move(p_other.m_name);
    m_return_type = std::move(p_other.m_return_type);
    m_static      = p_other.m_static;
    m_protection  = p_other.m_protection;
    m_param_list  = std::move(p_other.m_param_list);
  }
  return *this;
}

std::string Method::getName() const {
  std::lock_guard l(m_mutex);
  return m_name;
}

std::string Method::getReturnType() const {
  std::lock_guard l(m_mutex);
  return m_return_type;
}

bool Method::isStatic() const {
  std::lock_guard l(m_mutex);
  return m_static;
}

std::optional<MemberProtection> Method::getProtection() const {
  std::lock_guard l(m_mutex);
  return m_protection;
}

std::vector<Parameter> Method::getParamList() const {
  std::lock_guard l(m_mutex);
  return m_param_list;
}

void Method::setName(std::string p_new_name) {
  std::lock_guard l(m_mutex);
  m_name = std::move(p_new_name);
}

void Method::setReturnType(std::string p_new_return_type) {
  std::lock_guard l(m_mutex);
  m_return_type = std::move(p_new_return_type);
}

void Method::setParamList(std::vector<Parameter> p_new_parameters) {
  std::lock_guard l(m_mutex);
  m_param_list = std::move(p_new_parameters);
}

void Method::setStatic(bool p_new_static) {
  std::lock_guard l(m_mutex);
  m_static = p_new_static;
}

void Method::setProtection(MemberProtection p_new_protection) {
  std::lock_guard l(m_mutex);
  m_protection = p_new_protection;
}

void Method::clearProtection() {
  std::lock_guard l(m_mutex);
  m_protection.reset();
}

} // namespace model
