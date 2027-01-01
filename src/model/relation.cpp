#include "relation.h"

#include <utility>

namespace model {

Relation::Relation(size_t p_id)
    : m_relation_id(p_id) {}

size_t Relation::getID() const { return m_relation_id; }

size_t Relation::getDestination() const { return m_relation_dest; }

RelationType Relation::getType() const { return m_type; }

const std::vector<glm::ivec2> &Relation::getJoints() const { return m_joints; }

void Relation::setDestination(size_t p_new_destination) { m_relation_dest = p_new_destination; }

void Relation::setType(RelationType p_new_type) { m_type = p_new_type; }

void Relation::setJoints(std::vector<glm::ivec2> p_new_joints) { m_joints = std::move(p_new_joints); }

} // namespace model
