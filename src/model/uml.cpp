#include "uml.h"

#include <utility>

namespace model {

std::string UML::getName() const { return m_name; }

void UML::setName(std::string p_new_name) { m_name = std::move(p_new_name); }

bool UML::addClass(Class p_new_class) {
  const size_t id = p_new_class.getID();

  // Keep the existing class intact when its ID is already in use
  return m_classes.try_emplace(id, std::move(p_new_class)).second;
}

void UML::removeClass(size_t p_id) { m_classes.erase(p_id); }

std::optional<std::reference_wrapper<Class>> UML::getClass(size_t p_id) & {
  const auto found = m_classes.find(p_id);
  if (found == m_classes.end()) {
    return std::nullopt;
  }
  return found->second;
}

std::optional<std::reference_wrapper<const Class>> UML::getClass(size_t p_id) const & {
  const auto found = m_classes.find(p_id);
  if (found == m_classes.end()) {
    return std::nullopt;
  }
  return found->second;
}

std::optional<Class> UML::getClass(size_t p_id) && {
  const auto found = getClass(p_id);
  if (!found) {
    return std::nullopt;
  }
  return std::move(found->get());
}

std::map<size_t, Class> &UML::getClasses() & { return m_classes; }

const std::map<size_t, Class> &UML::getClasses() const & { return m_classes; }

std::map<size_t, Class> UML::getClasses() && { return std::move(m_classes); }

} // namespace model
