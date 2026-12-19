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
