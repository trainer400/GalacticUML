#include "uml.h"

#include <utility>

namespace model {

std::string UML::getName() const { return m_name; }

void UML::setName(std::string p_new_name) { m_name = std::move(p_new_name); }

bool UML::addClass(Class p_new_class) {
  const size_t id = p_new_class.getId();

  // Keep the existing class intact when its ID is already in use
  return m_classes.try_emplace(id, p_new_class).second;
}

void UML::removeClass(size_t p_id) { m_classes.erase(p_id); }

std::optional<Class> UML::getClass(size_t p_id) const {
  const auto found = m_classes.find(p_id);
  if (found == m_classes.end()) {
    return std::nullopt;
  }
  return found->second;
}

std::map<size_t, Class> UML::getClasses() const { return m_classes; }

} // namespace model
