#include "parameter.h"

namespace model {

bool Parameter::isConst() const { return m_const; }

void Parameter::setConst(bool p_new_const) { m_const = p_new_const; }

} // namespace model
