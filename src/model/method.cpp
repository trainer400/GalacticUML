#include "method.h"

#include <utility>

namespace model {

std::string Method::getName() const { return m_name; }

std::string Method::getReturnType() const { return m_return_type; }

bool Method::isStatic() const { return m_static; }

std::optional<MemberProtection> Method::getProtection() const { return m_protection; }

std::vector<Parameter> &Method::getParamList() & { return m_param_list; }

const std::vector<Parameter> &Method::getParamList() const & { return m_param_list; }

std::vector<Parameter> Method::getParamList() && { return std::move(m_param_list); }

void Method::setName(std::string p_new_name) { m_name = std::move(p_new_name); }

void Method::setReturnType(std::string p_new_return_type) { m_return_type = std::move(p_new_return_type); }

void Method::setParamList(std::vector<Parameter> p_new_parameters) { m_param_list = std::move(p_new_parameters); }

void Method::setStatic(bool p_new_static) { m_static = p_new_static; }

void Method::setProtection(MemberProtection p_new_protection) { m_protection = p_new_protection; }

void Method::clearProtection() { m_protection.reset(); }

} // namespace model
