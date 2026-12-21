#include "class.h"

#include <algorithm>
#include <utility>

namespace model {

Class::Class(size_t p_id)
    : m_id(p_id) {}

size_t Class::getID() const { return m_id; }

std::string Class::getName() const { return m_name; }

bool Class::isThreadSafe() const { return m_thread_safe; }

glm::ivec2 Class::getPos() const { return m_pos; }

glm::ivec2 Class::getDimensions() const { return m_dim; }

std::vector<Method> &Class::getMethods() & { return m_methods; }

const std::vector<Method> &Class::getMethods() const & { return m_methods; }

std::vector<Method> Class::getMethods() && { return std::move(m_methods); }

std::vector<Attribute> &Class::getAttributes() & { return m_attributes; }

const std::vector<Attribute> &Class::getAttributes() const & { return m_attributes; }

std::vector<Attribute> Class::getAttributes() && { return std::move(m_attributes); }

std::optional<std::reference_wrapper<Relation>> Class::getRelation(size_t p_relation_id) & {
  const auto relation = std::ranges::find(m_relations, p_relation_id, &Relation::getID);
  if (relation == m_relations.end()) {
    return std::nullopt;
  }
  return *relation;
}

std::optional<std::reference_wrapper<const Relation>> Class::getRelation(size_t p_relation_id) const & {
  const auto relation = std::ranges::find(m_relations, p_relation_id, &Relation::getID);
  if (relation == m_relations.end()) {
    return std::nullopt;
  }
  return *relation;
}

std::optional<Relation> Class::getRelation(size_t p_relation_id) && {
  const auto found = getRelation(p_relation_id);
  if (!found) {
    return std::nullopt;
  }
  return found->get();
}

std::vector<Relation> &Class::getRelations() & { return m_relations; }

const std::vector<Relation> &Class::getRelations() const & { return m_relations; }

std::vector<Relation> Class::getRelations() && { return std::move(m_relations); }

void Class::setName(std::string p_new_name) { m_name = std::move(p_new_name); }

void Class::setThreadSafe(bool p_new_thread_safe) { m_thread_safe = p_new_thread_safe; }

void Class::setPos(glm::ivec2 p_new_pos) { m_pos = p_new_pos; }

void Class::setDimensions(glm::ivec2 p_new_dimensions) { m_dim = p_new_dimensions; }

void Class::setMethods(std::vector<Method> p_new_methods) { m_methods = std::move(p_new_methods); }

void Class::setAttributes(std::vector<Attribute> p_new_attributes) { m_attributes = std::move(p_new_attributes); }

void Class::addMethod(Method p_new_method) { m_methods.push_back(std::move(p_new_method)); }

void Class::addAttribute(Attribute p_new_attribute) { m_attributes.push_back(p_new_attribute); }

void Class::removeMethod(std::string p_to_remove_method) {
  std::erase_if(m_methods, [&](const Method &p_method) { return p_method.getName() == p_to_remove_method; });
}

void Class::removeAttribute(std::string p_to_remove_attribute) {
  std::erase_if(m_attributes, [&](const Attribute &p_attribute) { return p_attribute.getName() == p_to_remove_attribute; });
}

bool Class::addRelation(Relation p_new_relation) {
  const size_t id          = p_new_relation.getID();
  const size_t destination = p_new_relation.getDestination();

  for (const Relation &relation : m_relations) {
    if (relation.getID() == id || relation.getDestination() == destination) {
      return false;
    }
  }

  m_relations.push_back(std::move(p_new_relation));
  return true;
}

void Class::removeRelation(size_t p_relation_id) {
  const auto relation = std::ranges::find(m_relations, p_relation_id, &Relation::getID);
  if (relation != m_relations.end()) {
    m_relations.erase(relation);
  }
}

} // namespace model
