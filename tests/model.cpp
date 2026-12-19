#include "../src/model/class.h"

#include <catch2/catch_test_macros.hpp>
#include <thread>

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
  data.setType("char");
  data.setConst(true);
  data.setPtr(true);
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
  CHECK(parameters[0].getType() == "char");
  CHECK(parameters[0].isConst());
  CHECK(parameters[0].isPtr());
  CHECK(parameters[1].getName() == "length");
  CHECK_FALSE(parameters[1].isConst());
  CHECK_FALSE(parameters[1].isPtr());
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

  model::Class file;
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
  model::Class point;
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
  point.removeAttribute("x");
  auto attributes = point.getAttributes();
  REQUIRE(attributes.size() == 1);
  CHECK(attributes.front().getName() == "y");
  attributes.front().setName("z");
  CHECK(point.getAttributes().front().getName() == "y");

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

TEST_CASE("Concurrent additions retain each method") {
  model::Class value;
  const auto append = [&](const char *p_name) {
    model::Method method;
    method.setName(p_name);
    for (int i = 0; i < 100; ++i) {
      value.addMethod(method);
    }
  };

  std::thread first(append, "first");
  std::thread second(append, "second");
  first.join();
  second.join();

  CHECK(value.getMethods().size() == 200);
  value.removeMethod("first");
  CHECK(value.getMethods().size() == 100);
}

TEST_CASE("A class keeps the first relation to each destination") {
  model::Class source;
  model::Relation relation;
  relation.setDestination("Node");
  relation.setType(model::RelationType::COMPOSITION);
  REQUIRE(source.addRelation(relation));

  relation.setType(model::RelationType::DEPENDENCY);
  CHECK_FALSE(source.addRelation(relation));
  CHECK(source.getRelations().size() == 1);
  CHECK(source.getRelation("Other") == std::nullopt);

  auto found = source.getRelation("Node");
  REQUIRE(found.has_value());
  CHECK(found->getDestination() == "Node");
  CHECK(found->getType() == model::RelationType::COMPOSITION);
  found->setDestination("Other");
  CHECK(source.getRelation("Node").has_value());
}

TEST_CASE("Removing a relation by index preserves order and independent copies") {
  model::Class source;
  model::Relation relation;
  for (const char *destination : { "First", "Second", "Third" }) {
    relation.setDestination(destination);
    REQUIRE(source.addRelation(relation));
  }

  const model::Class copy = source;
  const auto original     = source.getRelations();
  source.removeRelation(3);
  CHECK(source.getRelations().size() == 3);
  source.removeRelation(1);
  CHECK_FALSE(source.getRelation("Second").has_value());
  const auto remaining = source.getRelations();
  REQUIRE(remaining.size() == 2);
  CHECK(remaining[0].getDestination() == "First");
  CHECK(remaining[1].getDestination() == "Third");

  CHECK(copy.getRelation("Second").has_value());
  REQUIRE(original.size() == 3);
  CHECK(original[1].getDestination() == "Second");
  relation.setDestination("Second");
  CHECK(source.addRelation(relation));
}

TEST_CASE("Concurrent additions to the same destination succeed exactly once") {
  model::Class source;
  model::Relation relation;
  relation.setDestination("Node");
  bool firstAdded  = false;
  bool secondAdded = false;
  std::thread first([&] { firstAdded = source.addRelation(relation); });
  std::thread second([&] { secondAdded = source.addRelation(relation); });
  first.join();
  second.join();

  CHECK(firstAdded != secondAdded);
  CHECK(source.getRelations().size() == 1);
}
