#include "uml.h"

#include <algorithm>
#include <array>
#include <json.hpp>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace model {

// Keep the wire names in the declaration order of each enumeration
static constexpr std::array<std::string_view, 3> PROTECTIONS{ "PRIVATE", "PUBLIC", "PROTECTED" };
static constexpr std::array<std::string_view, 6> RELATION_TYPES{
  "GENERALIZATION", "AGGREGATION", "COMPOSITION", "DEPENDENCY", "USAGE", "REALIZATION"
};

static void to_json(nlohmann::json &p_json, const Parameter &p_parameter) {
  p_json = { { "name", p_parameter.getName() }, { "type", p_parameter.getType() }, { "const", p_parameter.isConst() } };
}

static void to_json(nlohmann::json &p_json, const Attribute &p_attribute) {
  p_json = { { "name", p_attribute.getName() },
             { "type", p_attribute.getType() },
             { "protection", PROTECTIONS.at(static_cast<size_t>(p_attribute.getProtection())) } };
}

static void to_json(nlohmann::json &p_json, const Method &p_method) {
  const auto protection = p_method.getProtection();
  p_json                = { { "name", p_method.getName() },
                            { "return_type", p_method.getReturnType() },
                            { "static", p_method.isStatic() },
                            { "protection", nullptr },
                            { "param_list", p_method.getParamList() } };
  if (protection) {
    p_json["protection"] = PROTECTIONS.at(static_cast<size_t>(*protection));
  }
}

static void to_json(nlohmann::json &p_json, const Relation &p_relation) {
  p_json = { { "relation_id", p_relation.getID() },
             { "relation_dest", p_relation.getDestination() },
             { "type", RELATION_TYPES.at(static_cast<size_t>(p_relation.getType())) } };

  // Keep the original document format for automatic routes
  for (const auto joint : p_relation.getJoints()) {
    p_json["joints"].push_back({ joint.x, joint.y });
  }
}

static void to_json(nlohmann::json &p_json, const Class &p_class) {
  const auto pos = p_class.getPos();
  const auto dim = p_class.getDimensions();
  p_json         = { { "id", p_class.getID() },
                     { "name", p_class.getName() },
                     { "thread_safe", p_class.isThreadSafe() },
                     { "pos", { pos.x, pos.y } },
                     { "dim", { dim.x, dim.y } },
                     { "methods", p_class.getMethods() },
                     { "attributes", p_class.getAttributes() },
                     { "relations", p_class.getRelations() } };
}

std::string Method::toJSON() const { return nlohmann::json(*this).dump(); }

std::string Relation::toJSON() const { return nlohmann::json(*this).dump(); }

std::string Class::toJSON() const { return nlohmann::json(*this).dump(); }

std::string UML::toJSON() const {
  // The ID in each class is also its map key
  nlohmann::json classes = nlohmann::json::array();
  for (const auto &[id, value] : m_classes) {
    classes.push_back(value);
  }
  return nlohmann::json{ { "name", m_name }, { "classes", std::move(classes) } }.dump();
}

template <typename Enum> static Enum readEnum(const nlohmann::json &p_value, const auto &p_names) {
  const auto &name = p_value.get_ref<const std::string &>();
  const auto found = std::ranges::find(p_names, name);
  if (found == p_names.end()) {
    throw std::invalid_argument("Unknown enumeration value");
  }
  return static_cast<Enum>(found - p_names.begin());
}

// The JSON library otherwise converts fractional and out-of-range numbers silently
template <typename Integer> static Integer readInteger(const nlohmann::json &p_value) {
  if (p_value.is_number_unsigned()) {
    const auto value = p_value.get<nlohmann::json::number_unsigned_t>();
    if (std::in_range<Integer>(value)) {
      return static_cast<Integer>(value);
    }
  } else if (p_value.is_number_integer()) {
    const auto value = p_value.get<nlohmann::json::number_integer_t>();
    if (std::in_range<Integer>(value)) {
      return static_cast<Integer>(value);
    }
  }
  throw std::invalid_argument("Expected an integer in range");
}

static glm::ivec2 readVector(const nlohmann::json &p_value) {
  if (!p_value.is_array() || p_value.size() != 2) {
    throw std::invalid_argument("Expected two coordinates");
  }
  return { readInteger<int>(p_value[0]), readInteger<int>(p_value[1]) };
}

static Method readMethod(const nlohmann::json &p_json) {
  Method method;
  method.setName(p_json.at("name").get<std::string>());
  method.setReturnType(p_json.at("return_type").get<std::string>());
  method.setStatic(p_json.at("static").get<bool>());

  // A null access level leaves the declaration unspecified
  const auto &protection = p_json.at("protection");
  if (!protection.is_null()) {
    method.setProtection(readEnum<MemberProtection>(protection, PROTECTIONS));
  }

  const auto &parameters = p_json.at("param_list").get_ref<const nlohmann::json::array_t &>();
  method.getParamList().reserve(parameters.size());
  for (const auto &entry : parameters) {
    Parameter &parameter = method.getParamList().emplace_back();
    parameter.setName(entry.at("name").get<std::string>());
    parameter.setType(entry.at("type").get<std::string>());
    parameter.setConst(entry.at("const").get<bool>());
  }
  return method;
}

static Relation readRelation(const nlohmann::json &p_json) {
  Relation relation(readInteger<size_t>(p_json.at("relation_id")));
  relation.setDestination(readInteger<size_t>(p_json.at("relation_dest")));
  relation.setType(readEnum<RelationType>(p_json.at("type"), RELATION_TYPES));

  // Older diagrams have no intermediate points
  if (p_json.contains("joints")) {
    const auto &points = p_json.at("joints").get_ref<const nlohmann::json::array_t &>();
    std::vector<glm::ivec2> joints;
    joints.reserve(points.size());
    for (const auto &point : points) {
      joints.push_back(readVector(point));
    }
    relation.setJoints(std::move(joints));
  }
  return relation;
}

static Class readClass(const nlohmann::json &p_json) {
  Class value(readInteger<size_t>(p_json.at("id")));
  value.setName(p_json.at("name").get<std::string>());
  value.setThreadSafe(p_json.at("thread_safe").get<bool>());
  value.setPos(readVector(p_json.at("pos")));
  value.setDimensions(readVector(p_json.at("dim")));

  for (const auto &entry : p_json.at("methods").get_ref<const nlohmann::json::array_t &>()) {
    value.addMethod(readMethod(entry));
  }
  for (const auto &entry : p_json.at("attributes").get_ref<const nlohmann::json::array_t &>()) {
    Attribute &attribute = value.getAttributes().emplace_back();
    attribute.setName(entry.at("name").get<std::string>());
    attribute.setType(entry.at("type").get<std::string>());
    attribute.setProtection(readEnum<MemberProtection>(entry.at("protection"), PROTECTIONS));
  }

  // Apply the same ID and destination checks as interactive edits
  for (const auto &entry : p_json.at("relations").get_ref<const nlohmann::json::array_t &>()) {
    if (!value.addRelation(readRelation(entry))) {
      throw std::invalid_argument("Duplicate relation ID or destination");
    }
  }
  return value;
}

static UML readUML(const nlohmann::json &p_json) {
  UML diagram;
  diagram.setName(p_json.at("name").get<std::string>());
  for (const auto &entry : p_json.at("classes").get_ref<const nlohmann::json::array_t &>()) {
    if (!diagram.addClass(readClass(entry))) {
      throw std::invalid_argument("Duplicate class ID");
    }
  }

  // A relation may refer to a class declared later in the document
  for (const auto &[id, value] : diagram.getClasses()) {
    for (const Relation &relation : value.getRelations()) {
      if (!diagram.getClass(relation.getDestination())) {
        throw std::invalid_argument("Missing relation destination");
      }
    }
  }
  return diagram;
}

// Parse once per document and discard the whole result on any nested error
template <typename T> static std::optional<T> parseJSON(const std::string &p_json, T (*p_read)(const nlohmann::json &)) {
  // The parser treats a raw null byte as the end of the document
  if (p_json.find('\0') != std::string::npos) {
    return std::nullopt;
  }
  try {
    return p_read(nlohmann::json::parse(p_json));
  } catch (const nlohmann::json::exception &) {
    return std::nullopt;
  } catch (const std::invalid_argument &) {
    return std::nullopt;
  }
}

std::optional<Method> Method::createFromJSON(std::string &p_json) { return parseJSON(p_json, readMethod); }

std::optional<Relation> Relation::createFromJSON(std::string &p_json) { return parseJSON(p_json, readRelation); }

std::optional<Class> Class::createFromJSON(std::string &p_json) { return parseJSON(p_json, readClass); }

std::optional<UML> UML::createFromJSON(std::string &p_json) { return parseJSON(p_json, readUML); }

} // namespace model
