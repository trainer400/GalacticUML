#include "model/uml.h"

#include <catch2/catch_test_macros.hpp>
#include <thread>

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
  CHECK(found->getId() == 42);
  CHECK(found->getName() == "Point");

  // Both lookup methods return independent copies
  found->setName("Vertex");
  auto classes = diagram.getClasses();
  REQUIRE(classes.size() == 1);
  CHECK(classes.at(42).getName() == "Point");
  classes.at(42).setName("Vector");
  CHECK(diagram.getClass(42).value().getName() == "Point");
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

TEST_CASE("Concurrent additions of the same class ID succeed exactly once") {
  model::UML diagram;
  bool firstAdded  = false;
  bool secondAdded = false;
  std::thread first([&] { firstAdded = diagram.addClass(model::Class(42)); });
  std::thread second([&] { secondAdded = diagram.addClass(model::Class(42)); });
  first.join();
  second.join();

  CHECK(firstAdded != secondAdded);
  CHECK(diagram.getClasses().size() == 1);
}
