#include "relation.h"

#include <utility>

namespace model {

Relation::Relation(const Relation &p_other) { *this = p_other; }

Relation &Relation::operator=(const Relation &p_other) {
  if (this != &p_other) {
    std::scoped_lock l(m_mutex, p_other.m_mutex);
    m_relation_dest = p_other.m_relation_dest;
    m_type          = p_other.m_type;
  }
  return *this;
}

Relation::Relation(Relation &&p_other) noexcept { *this = std::move(p_other); }

Relation &Relation::operator=(Relation &&p_other) noexcept {
  if (this != &p_other) {
    std::scoped_lock l(m_mutex, p_other.m_mutex);
    m_relation_dest = std::move(p_other.m_relation_dest);
    m_type          = p_other.m_type;
  }
  return *this;
}

std::string Relation::getDestination() const {
  std::lock_guard l(m_mutex);
  return m_relation_dest;
}

RelationType Relation::getType() const {
  std::lock_guard l(m_mutex);
  return m_type;
}

void Relation::setDestination(std::string p_new_destination) {
  std::lock_guard l(m_mutex);
  m_relation_dest = std::move(p_new_destination);
}

void Relation::setType(RelationType p_new_type) {
  std::lock_guard l(m_mutex);
  m_type = p_new_type;
}

} // namespace model
