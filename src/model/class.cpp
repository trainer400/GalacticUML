#include "class.h"

#include <algorithm>
#include <utility>

namespace model {

Class::Class(size_t p_id)
    : m_id(p_id) {}

Class::Class(const Class &p_other) { *this = p_other; }

Class &Class::operator=(const Class &p_other) {
  if (this != &p_other) {
    std::scoped_lock l(m_mutex, p_other.m_mutex);
    m_id          = p_other.m_id;
    m_name        = p_other.m_name;
    m_thread_safe = p_other.m_thread_safe;
    m_pos         = p_other.m_pos;
    m_dim         = p_other.m_dim;

    // Keep the copied members consistent with the class properties
    m_methods    = p_other.m_methods;
    m_attributes = p_other.m_attributes;
    m_relations  = p_other.m_relations;
  }
  return *this;
}

size_t Class::getId() const {
  std::lock_guard l(m_mutex);
  return m_id;
}

std::string Class::getName() const {
  std::lock_guard l(m_mutex);
  return m_name;
}

bool Class::isThreadSafe() const {
  std::lock_guard l(m_mutex);
  return m_thread_safe;
}

glm::vec2 Class::getPos() const {
  std::lock_guard l(m_mutex);
  return m_pos;
}

glm::vec2 Class::getDimensions() const {
  std::lock_guard l(m_mutex);
  return m_dim;
}

std::vector<Method> Class::getMethods() const {
  std::lock_guard l(m_mutex);
  return m_methods;
}

std::vector<Attribute> Class::getAttributes() const {
  std::lock_guard l(m_mutex);
  return m_attributes;
}

std::optional<Relation> Class::getRelation(size_t p_relation_id) const {
  std::lock_guard l(m_mutex);
  const auto relation = std::ranges::find(m_relations, p_relation_id, &Relation::getId);
  if (relation == m_relations.end()) {
    return std::nullopt;
  }
  return *relation;
}

std::vector<Relation> Class::getRelations() const {
  std::lock_guard l(m_mutex);
  return m_relations;
}

void Class::setName(std::string p_new_name) {
  std::lock_guard l(m_mutex);
  m_name = std::move(p_new_name);
}

void Class::setThreadSafe(bool p_new_thread_safe) {
  std::lock_guard l(m_mutex);
  m_thread_safe = p_new_thread_safe;
}

void Class::setPos(glm::vec2 p_new_pos) {
  std::lock_guard l(m_mutex);
  m_pos = p_new_pos;
}

void Class::setDimensions(glm::vec2 p_new_dimensions) {
  std::lock_guard l(m_mutex);
  m_dim = p_new_dimensions;
}

void Class::setMethods(std::vector<Method> p_new_methods) {
  std::lock_guard l(m_mutex);
  m_methods = std::move(p_new_methods);
}

void Class::setAttributes(std::vector<Attribute> p_new_attributes) {
  std::lock_guard l(m_mutex);
  m_attributes = std::move(p_new_attributes);
}

void Class::addMethod(Method p_new_method) {
  std::lock_guard l(m_mutex);
  m_methods.push_back(std::move(p_new_method));
}

void Class::addAttribute(Attribute p_new_attribute) {
  std::lock_guard l(m_mutex);
  m_attributes.push_back(p_new_attribute);
}

void Class::removeMethod(std::string p_to_remove_method) {
  std::lock_guard l(m_mutex);
  std::erase_if(m_methods, [&](const Method &p_method) { return p_method.getName() == p_to_remove_method; });
}

void Class::removeAttribute(std::string p_to_remove_attribute) {
  std::lock_guard l(m_mutex);
  std::erase_if(m_attributes, [&](const Attribute &p_attribute) { return p_attribute.getName() == p_to_remove_attribute; });
}

bool Class::addRelation(Relation p_new_relation) {
  const size_t id          = p_new_relation.getId();
  const size_t destination = p_new_relation.getDestination();

  // Check both keys and insert under one lock to prevent concurrent duplicates
  std::lock_guard l(m_mutex);
  for (const Relation &relation : m_relations) {
    if (relation.getId() == id || relation.getDestination() == destination) {
      return false;
    }
  }

  m_relations.push_back(std::move(p_new_relation));
  return true;
}

void Class::removeRelation(size_t p_relation_id) {
  std::lock_guard l(m_mutex);
  const auto relation = std::ranges::find(m_relations, p_relation_id, &Relation::getId);
  if (relation != m_relations.end()) {
    m_relations.erase(relation);
  }
}

} // namespace model
