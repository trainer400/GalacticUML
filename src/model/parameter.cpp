#include "parameter.h"

namespace model {

bool Parameter::isConst() const { return m_const; }

bool Parameter::isPtr() const { return m_ptr; }

void Parameter::setConst(bool p_new_const) { m_const = p_new_const; }

void Parameter::setPtr(bool p_new_ptr) { m_ptr = p_new_ptr; }

} // namespace model
