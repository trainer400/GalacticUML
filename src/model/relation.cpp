#include "relation.h"

namespace model {

Relation::Relation(size_t p_id)
    : m_relation_id(p_id) {}

size_t Relation::getId() const { return m_relation_id; }

size_t Relation::getDestination() const { return m_relation_dest; }

RelationType Relation::getType() const { return m_type; }

void Relation::setDestination(size_t p_new_destination) { m_relation_dest = p_new_destination; }

void Relation::setType(RelationType p_new_type) { m_type = p_new_type; }

} // namespace model
