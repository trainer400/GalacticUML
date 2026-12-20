#include "variable.h"

#include <utility>

namespace model {

std::string Variable::getName() const { return m_name; }

std::string Variable::getType() const { return m_type; }

void Variable::setName(std::string p_new_name) { m_name = std::move(p_new_name); }

void Variable::setType(std::string p_new_type) { m_type = std::move(p_new_type); }

} // namespace model
