#include "model/class.h"

#include <catch2/catch_test_macros.hpp>
#include <type_traits>

template <typename T>
concept HasProtection = requires(T &p_value) {
  p_value.getProtection();
  p_value.setProtection(model::MemberProtection::PUBLIC);
};

static_assert(!HasProtection<model::Variable>);
static_assert(!HasProtection<model::Parameter>);
static_assert(HasProtection<model::Attribute>);
static_assert(HasProtection<model::Method>);

TEST_CASE("A method can return to an unspecified access level") {
  model::Method method;
  CHECK_FALSE(method.getProtection().has_value());
  method.setProtection(model::MemberProtection::PROTECTED);
  CHECK(method.getProtection() == model::MemberProtection::PROTECTED);
  method.clearProtection();
  method.clearProtection();
  CHECK_FALSE(method.getProtection().has_value());
}

TEST_CASE("Method parameters retain their declaration order and qualifiers") {
  model::Parameter data;
  data.setName("data");
  data.setType("char *");
  data.setConst(true);
  model::Parameter length;
  length.setName("length");
  length.setType("int");

  model::Method method;
  method.setName("write");
  method.setReturnType("bool");
  method.setStatic(true);
  method.setParamList({ data, length });
  data.setName("changed");

  const auto parameters = method.getParamList();
  REQUIRE(parameters.size() == 2);
  CHECK(parameters[0].getName() == "data");
  CHECK(parameters[0].getType() == "char *");
  CHECK(parameters[0].isConst());
  CHECK(parameters[1].getName() == "length");
  CHECK_FALSE(parameters[1].isConst());
  CHECK(method.getName() == "write");
  CHECK(method.getReturnType() == "bool");
  CHECK(method.isStatic());
}

TEST_CASE("Removing a method removes every overload and preserves unrelated methods in order") {
  model::Method read;
  read.setName("read");
  model::Method readAll;
  readAll.setName("readAll");
  model::Method close;
  close.setName("close");

  model::Class file(1);
  file.setMethods({ read, readAll });
  model::Parameter count;
  count.setType("int");
  read.setParamList({ count });
  file.addMethod(read);
  file.addMethod(close);

  file.removeMethod("missing");
  REQUIRE(file.getMethods().size() == 4);
  file.removeMethod("read");
  const auto remaining = file.getMethods();
  REQUIRE(remaining.size() == 2);
  CHECK(remaining[0].getName() == "readAll");
  CHECK(remaining[1].getName() == "close");
}

TEST_CASE("Class copies retain their geometry and own their members") {
  model::Class point(42);
  point.setName("Point");
  point.setThreadSafe(true);
  point.setPos({ -3.5f, 4.0f });
  point.setDimensions({ 120.0f, 80.0f });

  model::Attribute coordinate;
  coordinate.setName("x");
  coordinate.setType("float");
  coordinate.setProtection(model::MemberProtection::PUBLIC);
  point.setAttributes({ coordinate });
  coordinate.setName("y");
  point.addAttribute(coordinate);

  const model::Class copy = point;
  static_assert(std::is_same_v<decltype(copy.getAttributes()), const std::vector<model::Attribute> &>);
  static_assert(std::is_same_v<decltype(copy.getMethods()), const std::vector<model::Method> &>);
  static_assert(std::is_same_v<decltype(copy.getMethods().front().getParamList()), const std::vector<model::Parameter> &>);
  point.removeAttribute("x");
  auto &attributes = point.getAttributes();
  REQUIRE(attributes.size() == 1);
  CHECK(attributes.front().getName() == "y");
  attributes.front().setName("z");
  CHECK(point.getAttributes().front().getName() == "z");

  CHECK(copy.getID() == 42);
  CHECK(copy.getName() == "Point");
  CHECK(copy.isThreadSafe());
  CHECK(copy.getPos() == glm::vec2(-3.5f, 4.0f));
  CHECK(copy.getDimensions() == glm::vec2(120.0f, 80.0f));
  const auto original = copy.getAttributes();
  REQUIRE(original.size() == 2);
  CHECK(original.front().getName() == "x");
  CHECK(original.front().getType() == "float");
  CHECK(original.front().getProtection() == model::MemberProtection::PUBLIC);
}

TEST_CASE("Method and parameter references update the owning class") {
  model::Class value(1);
  model::Parameter parameter;
  parameter.setName("count");
  model::Method method;
  method.setName("read");
  method.setParamList({ parameter });
  value.addMethod(method);

  auto &methods = value.getMethods();
  REQUIRE(methods.size() == 1);
  auto &parameters = methods.front().getParamList();
  REQUIRE(parameters.size() == 1);
  parameters.front().setName("size");
  CHECK(value.getMethods().front().getParamList().front().getName() == "size");
  methods.front().setName("write");
  CHECK(value.getMethods().front().getName() == "write");
  CHECK(method.getName() == "read");
  CHECK(method.getParamList().front().getName() == "count");
}

TEST_CASE("A class rejects duplicate relation IDs and duplicate destinations independently") {
  model::Class source(1);
  model::Class destination(2);
  model::Relation relation(10);
  relation.setDestination(destination.getID());
  relation.setType(model::RelationType::COMPOSITION);
  REQUIRE(source.addRelation(relation));

  // Reuse the ID with a different destination, then the destination with a different ID
  relation.setDestination(3);
  relation.setType(model::RelationType::DEPENDENCY);
  CHECK_FALSE(source.addRelation(relation));
  model::Relation duplicateDestination(11);
  duplicateDestination.setDestination(destination.getID());
  CHECK_FALSE(source.addRelation(duplicateDestination));
  CHECK(source.getRelations().size() == 1);
  CHECK(source.getRelation(11) == std::nullopt);
  CHECK(source.getRelation(destination.getID()) == std::nullopt);

  auto found = source.getRelation(10);
  REQUIRE(found.has_value());
  CHECK(found->get().getID() == 10);
  CHECK(found->get().getDestination() == 2);
  CHECK(found->get().getType() == model::RelationType::COMPOSITION);
  found->get().setDestination(3);
  CHECK(source.getRelations().front().getDestination() == 3);
  source.getRelations().front().setType(model::RelationType::USAGE);
  const model::Class &view = source;
  CHECK(view.getRelation(10).value().get().getType() == model::RelationType::USAGE);
  static_assert(std::is_same_v<decltype(view.getRelation(10).value().get()), const model::Relation &>);
  static_assert(std::is_same_v<decltype(view.getRelations()), const std::vector<model::Relation> &>);
  CHECK(&view.getRelation(10).value().get() == &view.getRelations().front());
}

TEST_CASE("Removing a relation by ID preserves order and independent copies") {
  model::Class source(1);
  for (const size_t id : { 50, 20, 70 }) {
    model::Relation relation(id);
    relation.setDestination(id + 1);
    REQUIRE(source.addRelation(relation));
  }

  const model::Class copy = source;
  const auto original     = source.getRelations();
  // Neither a vector index nor a destination ID identifies the relation
  source.removeRelation(1);
  source.removeRelation(21);
  CHECK(source.getRelations().size() == 3);
  source.removeRelation(20);
  CHECK_FALSE(source.getRelation(20).has_value());
  const auto remaining = source.getRelations();
  REQUIRE(remaining.size() == 2);
  CHECK(remaining[0].getID() == 50);
  CHECK(remaining[1].getID() == 70);
  CHECK(remaining[1].getDestination() == 71);

  CHECK(copy.getRelation(20).has_value());
  REQUIRE(original.size() == 3);
  CHECK(original[1].getID() == 20);
  CHECK(source.addRelation(original[1]));
}
