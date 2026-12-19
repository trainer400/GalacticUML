#include "relation.h"

namespace model {

Relation::Relation(size_t p_id)
    : m_relation_id(p_id) {}

Relation::Relation(const Relation &p_other) { *this = p_other; }

Relation &Relation::operator=(const Relation &p_other) {
  if (this != &p_other) {
    std::scoped_lock l(m_mutex, p_other.m_mutex);
    m_relation_id   = p_other.m_relation_id;
    m_relation_dest = p_other.m_relation_dest;
    m_type          = p_other.m_type;
  }
  return *this;
}

// Moving a relation copies its scalar fields under the same locks as a copy
Relation::Relation(Relation &&p_other) noexcept
    : Relation(p_other) {}

Relation &Relation::operator=(Relation &&p_other) noexcept { return *this = p_other; }

size_t Relation::getId() const {
  std::lock_guard l(m_mutex);
  return m_relation_id;
}

size_t Relation::getDestination() const {
  std::lock_guard l(m_mutex);
  return m_relation_dest;
}

RelationType Relation::getType() const {
  std::lock_guard l(m_mutex);
  return m_type;
}

void Relation::setDestination(size_t p_new_destination) {
  std::lock_guard l(m_mutex);
  m_relation_dest = p_new_destination;
}

void Relation::setType(RelationType p_new_type) {
  std::lock_guard l(m_mutex);
  m_type = p_new_type;
}

} // namespace model
