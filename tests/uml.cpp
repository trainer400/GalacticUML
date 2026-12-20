#include "model/uml.h"

#include <catch2/catch_test_macros.hpp>
#include <type_traits>

TEST_CASE("A diagram can be named and renamed") {
  model::UML diagram;
  CHECK(diagram.getName().empty());
  diagram.setName("Shapes");
  CHECK(diagram.getName() == "Shapes");
  diagram.setName("Geometry");
  CHECK(diagram.getName() == "Geometry");
}

TEST_CASE("A diagram indexes classes by ID and preserves the original on duplicate insertion") {
  model::UML diagram;
  model::Class point(42);
  point.setName("Point");
  REQUIRE(diagram.addClass(point));
  point.setName("Line");
  CHECK_FALSE(diagram.addClass(point));

  auto found = diagram.getClass(42);
  REQUIRE(found.has_value());
  CHECK(found->get().getID() == 42);
  CHECK(found->get().getName() == "Point");

  // Both lookup paths refer to the same stored class
  auto &classes = diagram.getClasses();
  REQUIRE(classes.size() == 1);
  CHECK(&found->get() == &classes.at(42));
  found->get().setName("Vertex");
  CHECK(classes.at(42).getName() == "Vertex");
  classes.at(42).setName("Vector");

  const model::UML &view = diagram;
  const auto stored      = view.getClass(42);
  REQUIRE(stored.has_value());
  static_assert(std::is_same_v<decltype(stored->get()), const model::Class &>);
  static_assert(std::is_same_v<decltype(view.getClasses()), const std::map<size_t, model::Class> &>);
  CHECK(&stored->get() == &view.getClasses().at(42));
  CHECK(stored->get().getName() == "Vector");
}

TEST_CASE("Removing a class frees its ID and leaves other classes in place") {
  model::UML diagram;
  REQUIRE(diagram.addClass(model::Class(7)));
  REQUIRE(diagram.addClass(model::Class(23)));
  diagram.removeClass(7);
  diagram.removeClass(7);
  CHECK(diagram.getClass(7) == std::nullopt);
  CHECK(diagram.getClass(23).has_value());
  CHECK(diagram.getClasses().size() == 1);
  CHECK(diagram.addClass(model::Class(7)));
}

TEST_CASE("A diagram copy retains its name and classes when the original changes") {
  model::UML diagram;
  diagram.setName("Geometry");
  REQUIRE(diagram.addClass(model::Class(42)));

  const model::UML copy = diagram;
  diagram.setName("Shapes");
  diagram.removeClass(42);

  CHECK(copy.getName() == "Geometry");
  CHECK(copy.getClass(42).has_value());
  CHECK(diagram.getClasses().empty());
}
