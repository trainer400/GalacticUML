#include "controller.h"

#include <algorithm>
#include <json.hpp>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace controller {

// A valid request can leave the diagram unchanged
enum class Edit { Rejected, Unchanged, Changed };

static Edit setValue(auto &p_object, auto p_get, auto p_set, auto &p_value) {
  if ((p_object.*p_get)() == p_value) {
    return Edit::Unchanged;
  }
  (p_object.*p_set)(std::move(p_value));
  return Edit::Changed;
}

static Edit removeAt(auto &p_items, size_t p_index) {
  if (p_index >= p_items.size()) {
    return Edit::Rejected;
  }
  p_items.erase(p_items.begin() + p_index);
  return Edit::Changed;
}

/**
 * @brief Move a declaration to its final index without disturbing unrelated rows
 */
static Edit moveToIndex(auto &p_items, size_t p_from, size_t p_to) {
  if (p_from >= p_items.size() || p_to >= p_items.size()) {
    return Edit::Rejected;
  }
  if (p_from == p_to) {
    return Edit::Unchanged;
  }

  // Rotate only the affected range so the intervening rows shift by one
  const auto from = p_items.begin() + p_from;
  const auto to   = p_items.begin() + p_to;
  if (p_from < p_to) {
    std::rotate(from, from + 1, to + 1);
  } else {
    std::rotate(to, from, from + 1);
  }
  return Edit::Changed;
}

// Attributes and parameters have unique names within their respective lists
static Edit appendVariable(auto &p_items, std::string &p_name) {
  if (std::ranges::find(p_items, p_name, &model::Variable::getName) != p_items.end()) {
    return Edit::Rejected;
  }
  p_items.emplace_back().setName(std::move(p_name));
  return Edit::Changed;
}

static Edit renameVariable(auto &p_items, size_t p_index, std::string &p_name) {
  if (p_index >= p_items.size()) {
    return Edit::Rejected;
  }

  const auto found = std::ranges::find(p_items, p_name, &model::Variable::getName);
  if (found != p_items.end()) {
    return found == p_items.begin() + p_index ? Edit::Unchanged : Edit::Rejected;
  }
  p_items[p_index].setName(std::move(p_name));
  return Edit::Changed;
}

static bool classNameTaken(const model::UML &p_diagram, const std::string &p_name) {
  return std::ranges::any_of(p_diagram.getClasses(), [&](const auto &p_entry) { return p_entry.second.getName() == p_name; });
}

static bool removeRelationTo(model::Class &p_class, size_t p_destination) {
  auto &relations = p_class.getRelations();
  return std::erase_if(relations, [p_destination](const model::Relation &p_relation) { return p_relation.getDestination() == p_destination; }) != 0;
}

model::UML Controller::getUML() {
  std::lock_guard l(m_mutex);
  model::UML snapshot = m_uml_diagram;
  m_changed           = false;
  return snapshot;
}

void Controller::changeUMLName(std::string p_new_name) {
  std::lock_guard l(m_mutex);
  if (m_uml_diagram.getName() != p_new_name) {
    m_uml_diagram.setName(std::move(p_new_name));
    m_changed = true;
  }
}

bool Controller::changedFromLastGet() const {
  std::lock_guard l(m_mutex);
  return m_changed;
}

// Keep references to the live diagram within the scope of the controller lock
bool Controller::editClass(size_t p_id, auto p_edit) {
  std::lock_guard l(m_mutex);
  const auto target = m_uml_diagram.getClass(p_id);
  if (!target) {
    return false;
  }

  const Edit result = p_edit(target->get());
  if (result == Edit::Changed) {
    m_changed = true;
  }
  return result != Edit::Rejected;
}

bool Controller::editMethod(size_t p_id, size_t p_method_idx, auto p_edit) {
  return editClass(p_id, [&](model::Class &p_class) {
    auto &methods = p_class.getMethods();
    if (p_method_idx >= methods.size()) {
      return Edit::Rejected;
    }
    return p_edit(methods[p_method_idx]);
  });
}

bool Controller::editAttributes(size_t p_id, auto p_edit) {
  return editClass(p_id, [&](model::Class &p_class) { return p_edit(p_class.getAttributes()); });
}

bool Controller::editParameters(size_t p_id, size_t p_method_idx, auto p_edit) {
  return editMethod(p_id, p_method_idx, [&](model::Method &p_method) { return p_edit(p_method.getParamList()); });
}

std::optional<size_t> Controller::addClass(std::string p_new_class_name) {
  std::lock_guard l(m_mutex);
  if (m_class_id_counter == std::numeric_limits<size_t>::max() || classNameTaken(m_uml_diagram, p_new_class_name)) {
    return std::nullopt;
  }

  model::Class value(m_class_id_counter);
  value.setName(std::move(p_new_class_name));
  if (!m_uml_diagram.addClass(std::move(value))) {
    return std::nullopt;
  }
  m_changed = true;
  return m_class_id_counter++;
}

bool Controller::removeClass(size_t p_id) {
  std::lock_guard l(m_mutex);
  if (!m_uml_diagram.getClass(p_id)) {
    return false;
  }

  // Removing the source also removes its outgoing relations
  m_uml_diagram.removeClass(p_id);
  for (auto &[id, value] : m_uml_diagram.getClasses()) {
    removeRelationTo(value, p_id);
  }
  m_changed = true;
  return true;
}

bool Controller::changeClassName(size_t p_id, std::string p_new_name) {
  return editClass(p_id, [&](model::Class &p_class) {
    if (p_class.getName() == p_new_name) {
      return Edit::Unchanged;
    }
    if (classNameTaken(m_uml_diagram, p_new_name)) {
      return Edit::Rejected;
    }
    p_class.setName(std::move(p_new_name));
    return Edit::Changed;
  });
}

bool Controller::changeClassPos(size_t p_id, glm::ivec2 p_new_pos) {
  return editClass(p_id, [&](model::Class &p_class) { return setValue(p_class, &model::Class::getPos, &model::Class::setPos, p_new_pos); });
}

bool Controller::changeClassDimensions(size_t p_id, glm::ivec2 p_new_class_dim) {
  return editClass(
      p_id, [&](model::Class &p_class) { return setValue(p_class, &model::Class::getDimensions, &model::Class::setDimensions, p_new_class_dim); });
}

bool Controller::setClassThreadSafety(size_t p_id, bool p_thread_safe) {
  return editClass(
      p_id, [&](model::Class &p_class) { return setValue(p_class, &model::Class::isThreadSafe, &model::Class::setThreadSafe, p_thread_safe); });
}

bool Controller::addMethod(size_t p_id, std::string p_new_name) {
  return editClass(p_id, [&](model::Class &p_class) {
    model::Method method;
    method.setName(std::move(p_new_name));
    p_class.addMethod(std::move(method));
    return Edit::Changed;
  });
}

bool Controller::removeMethod(size_t p_id, size_t p_method_idx) {
  // Removing by name would also erase other overloads
  return editClass(p_id, [&](model::Class &p_class) { return removeAt(p_class.getMethods(), p_method_idx); });
}

bool Controller::changeMethodName(size_t p_id, size_t p_method_idx, std::string p_new_name) {
  return editMethod(p_id, p_method_idx,
                    [&](model::Method &p_method) { return setValue(p_method, &model::Method::getName, &model::Method::setName, p_new_name); });
}

bool Controller::changeMethodReturnType(size_t p_id, size_t p_method_idx, std::string p_new_return_type) {
  return editMethod(p_id, p_method_idx, [&](model::Method &p_method) {
    return setValue(p_method, &model::Method::getReturnType, &model::Method::setReturnType, p_new_return_type);
  });
}

bool Controller::changeMethodProtection(size_t p_id, size_t p_method_idx, model::MemberProtection p_new_protection) {
  return editMethod(p_id, p_method_idx, [&](model::Method &p_method) {
    return setValue(p_method, &model::Method::getProtection, &model::Method::setProtection, p_new_protection);
  });
}

bool Controller::changeMethodPosition(size_t p_id, size_t p_method_idx, size_t p_new_method_idx) {
  return editClass(p_id, [&](model::Class &p_class) { return moveToIndex(p_class.getMethods(), p_method_idx, p_new_method_idx); });
}

bool Controller::setMethodStatic(size_t p_id, size_t p_method_idx, bool p_static) {
  return editMethod(p_id, p_method_idx,
                    [&](model::Method &p_method) { return setValue(p_method, &model::Method::isStatic, &model::Method::setStatic, p_static); });
}

bool Controller::addAttribute(size_t p_id, std::string p_new_attribute_name) {
  return editAttributes(p_id, [&](auto &p_attributes) { return appendVariable(p_attributes, p_new_attribute_name); });
}

bool Controller::removeAttribute(size_t p_id, size_t p_attribute_idx) {
  return editAttributes(p_id, [&](auto &p_attributes) { return removeAt(p_attributes, p_attribute_idx); });
}

bool Controller::changeAttributeName(size_t p_id, size_t p_attribute_idx, std::string p_new_name) {
  return editAttributes(p_id, [&](auto &p_attributes) { return renameVariable(p_attributes, p_attribute_idx, p_new_name); });
}

bool Controller::changeAttributeType(size_t p_id, size_t p_attribute_idx, std::string p_new_type) {
  return editAttributes(p_id, [&](auto &p_attributes) {
    if (p_attribute_idx >= p_attributes.size()) {
      return Edit::Rejected;
    }
    return setValue(p_attributes[p_attribute_idx], &model::Attribute::getType, &model::Attribute::setType, p_new_type);
  });
}

bool Controller::changeAttributeProtection(size_t p_id, size_t p_attribute_idx, model::MemberProtection p_new_protection) {
  return editAttributes(p_id, [&](auto &p_attributes) {
    if (p_attribute_idx >= p_attributes.size()) {
      return Edit::Rejected;
    }
    return setValue(p_attributes[p_attribute_idx], &model::Attribute::getProtection, &model::Attribute::setProtection, p_new_protection);
  });
}

bool Controller::changeAttributePosition(size_t p_id, size_t p_attribute_idx, size_t p_new_attribute_idx) {
  return editAttributes(p_id, [&](auto &p_attributes) { return moveToIndex(p_attributes, p_attribute_idx, p_new_attribute_idx); });
}

bool Controller::addParameter(size_t p_id, size_t p_method_idx, std::string p_new_param_name) {
  return editParameters(p_id, p_method_idx, [&](auto &p_parameters) { return appendVariable(p_parameters, p_new_param_name); });
}

bool Controller::removeParameter(size_t p_id, size_t p_method_idx, size_t p_param_idx) {
  return editParameters(p_id, p_method_idx, [&](auto &p_parameters) { return removeAt(p_parameters, p_param_idx); });
}

bool Controller::changeParameterName(size_t p_id, size_t p_method_idx, size_t p_parameter_idx, std::string p_new_param_name) {
  return editParameters(p_id, p_method_idx, [&](auto &p_parameters) { return renameVariable(p_parameters, p_parameter_idx, p_new_param_name); });
}

bool Controller::changeParameterType(size_t p_id, size_t p_method_idx, size_t p_parameter_idx, std::string p_new_param_type) {
  return editParameters(p_id, p_method_idx, [&](auto &p_parameters) {
    if (p_parameter_idx >= p_parameters.size()) {
      return Edit::Rejected;
    }
    return setValue(p_parameters[p_parameter_idx], &model::Parameter::getType, &model::Parameter::setType, p_new_param_type);
  });
}

bool Controller::setParameterConst(size_t p_id, size_t p_method_idx, size_t p_parameter_idx, bool p_const) {
  return editParameters(p_id, p_method_idx, [&](auto &p_parameters) {
    if (p_parameter_idx >= p_parameters.size()) {
      return Edit::Rejected;
    }
    return setValue(p_parameters[p_parameter_idx], &model::Parameter::isConst, &model::Parameter::setConst, p_const);
  });
}

bool Controller::addRelation(size_t p_from_id, size_t p_to_id, model::RelationType p_type) {
  return editClass(p_from_id, [&](model::Class &p_class) {
    if (m_relation_id_counter == std::numeric_limits<size_t>::max() || !m_uml_diagram.getClass(p_to_id)) {
      return Edit::Rejected;
    }

    model::Relation relation(m_relation_id_counter);
    relation.setDestination(p_to_id);
    relation.setType(p_type);
    if (!p_class.addRelation(relation)) {
      return Edit::Rejected;
    }
    ++m_relation_id_counter;
    return Edit::Changed;
  });
}

bool Controller::removeRelation(size_t p_from_id, size_t p_to_id) {
  return editClass(p_from_id, [&](model::Class &p_class) { return removeRelationTo(p_class, p_to_id) ? Edit::Changed : Edit::Rejected; });
}

/**
 * @brief Resolve the unique outgoing relation to the requested destination
 */
static Edit setRelationValue(model::Class &p_class, size_t p_to_id, auto p_get, auto p_set, auto &p_value) {
  auto &relations  = p_class.getRelations();
  const auto found = std::ranges::find(relations, p_to_id, &model::Relation::getDestination);
  return found == relations.end() ? Edit::Rejected : setValue(*found, p_get, p_set, p_value);
}

bool Controller::changeRelationType(size_t p_from_id, size_t p_to_id, model::RelationType p_new_type) {
  return editClass(p_from_id, [&](model::Class &p_class) {
    return setRelationValue(p_class, p_to_id, &model::Relation::getType, &model::Relation::setType, p_new_type);
  });
}

bool Controller::changeRelationJoints(size_t p_from_id, size_t p_to_id, std::vector<glm::ivec2> p_new_joints) {
  return editClass(p_from_id, [&](model::Class &p_class) {
    return setRelationValue(p_class, p_to_id, &model::Relation::getJoints, &model::Relation::setJoints, p_new_joints);
  });
}

static bool uniqueNames(const auto &p_variables) {
  std::set<std::string> names;
  for (const auto &variable : p_variables) {
    if (!names.insert(variable.getName()).second) {
      return false;
    }
  }
  return true;
}

static std::optional<std::string> serialize(const model::UML &p_diagram) {
  try {
    return p_diagram.toJSON();
  } catch (const nlohmann::json::exception &) {
    return std::nullopt;
  } catch (const std::out_of_range &) {
    return std::nullopt;
  }
}

bool Controller::createUMLFromJSON(std::string &p_json) {
  auto diagram = model::UML::createFromJSON(p_json);
  if (!diagram) {
    return false;
  }

  // Validate controller-specific uniqueness rules and recover both ID counters
  std::set<std::string> class_names;
  std::set<size_t> relation_ids;
  size_t next_class    = 0;
  size_t next_relation = 0;
  for (const auto &[id, value] : diagram->getClasses()) {
    if (id == std::numeric_limits<size_t>::max() || !class_names.insert(value.getName()).second || !uniqueNames(value.getAttributes())) {
      return false;
    }
    next_class = id + 1;
    for (const auto &method : value.getMethods()) {
      if (!uniqueNames(method.getParamList())) {
        return false;
      }
    }
    for (const auto &relation : value.getRelations()) {
      if (relation.getID() == std::numeric_limits<size_t>::max() || !relation_ids.insert(relation.getID()).second) {
        return false;
      }
      next_relation = std::max(next_relation, relation.getID() + 1);
    }
  }

  // Keep the counters and pending edits when reloading the same diagram
  std::lock_guard l(m_mutex);
  if (m_uml_diagram.getClasses().size() == diagram->getClasses().size() && m_uml_diagram.getName() == diagram->getName()) {
    const auto current = serialize(m_uml_diagram);
    if (current && (*current == p_json || *current == diagram->toJSON())) {
      return true;
    }
  }
  m_uml_diagram         = std::move(*diagram);
  m_class_id_counter    = next_class;
  m_relation_id_counter = next_relation;
  m_changed             = true;
  return true;
}

std::optional<std::string> Controller::exportUMLJSON() const {
  std::lock_guard l(m_mutex);
  return serialize(m_uml_diagram);
}

} // namespace controller
