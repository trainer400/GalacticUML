#include "model/class.h"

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
  point.removeAttribute("x");
  auto attributes = point.getAttributes();
  REQUIRE(attributes.size() == 1);
  CHECK(attributes.front().getName() == "y");
  attributes.front().setName("z");
  CHECK(point.getAttributes().front().getName() == "y");

  CHECK(copy.getId() == 42);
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
  model::Class value(1);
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

TEST_CASE("A class rejects duplicate relation IDs and duplicate destinations independently") {
  model::Class source(1);
  model::Class destination(2);
  model::Relation relation(10);
  relation.setDestination(destination.getId());
  relation.setType(model::RelationType::COMPOSITION);
  REQUIRE(source.addRelation(relation));

  // Reuse the ID with a different destination, then the destination with a different ID
  relation.setDestination(3);
  relation.setType(model::RelationType::DEPENDENCY);
  CHECK_FALSE(source.addRelation(relation));
  model::Relation duplicateDestination(11);
  duplicateDestination.setDestination(destination.getId());
  CHECK_FALSE(source.addRelation(duplicateDestination));
  CHECK(source.getRelations().size() == 1);
  CHECK(source.getRelation(11) == std::nullopt);
  CHECK(source.getRelation(destination.getId()) == std::nullopt);

  auto found = source.getRelation(10);
  REQUIRE(found.has_value());
  CHECK(found->getId() == 10);
  CHECK(found->getDestination() == 2);
  CHECK(found->getType() == model::RelationType::COMPOSITION);
  found->setDestination(3);
  CHECK(source.getRelation(10).value().getDestination() == 2);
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
  CHECK(remaining[0].getId() == 50);
  CHECK(remaining[1].getId() == 70);
  CHECK(remaining[1].getDestination() == 71);

  CHECK(copy.getRelation(20).has_value());
  REQUIRE(original.size() == 3);
  CHECK(original[1].getId() == 20);
  CHECK(source.addRelation(original[1]));
}

TEST_CASE("Concurrent additions to the same destination succeed exactly once") {
  model::Class source(1);
  model::Relation firstRelation(10);
  model::Relation secondRelation(11);
  firstRelation.setDestination(2);
  secondRelation.setDestination(2);
  bool firstAdded  = false;
  bool secondAdded = false;
  std::thread first([&] { firstAdded = source.addRelation(firstRelation); });
  std::thread second([&] { secondAdded = source.addRelation(secondRelation); });
  first.join();
  second.join();

  CHECK(firstAdded != secondAdded);
  CHECK(source.getRelations().size() == 1);
}
