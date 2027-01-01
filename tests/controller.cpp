#include "controller/controller.h"

#include <catch2/catch_test_macros.hpp>
#include <thread>

TEST_CASE("Only taking a snapshot clears the controller change flag") {
  controller::Controller controller;
  CHECK_FALSE(controller.changedFromLastGet());
  controller.changeUMLName("Geometry");
  CHECK(controller.changedFromLastGet());
  CHECK(controller.changedFromLastGet());

  auto snapshot = controller.getUML();
  CHECK(snapshot.getName() == "Geometry");
  CHECK_FALSE(controller.changedFromLastGet());
  snapshot.setName("Local");
  REQUIRE(snapshot.addClass(model::Class(4)));
  controller.changeUMLName("Geometry");
  CHECK_FALSE(controller.changedFromLastGet());

  const auto id = controller.addClass("Point").value();
  CHECK(controller.changedFromLastGet());
  CHECK_FALSE(controller.addClass("Point").has_value());
  CHECK(controller.changedFromLastGet());
  const auto original = controller.getUML();
  CHECK(original.getName() == "Geometry");
  REQUIRE(original.getClasses().size() == 1);
  REQUIRE(controller.changeClassName(id, "Vertex"));
  CHECK(original.getClass(id).value().get().getName() == "Point");
  auto local = controller.getUML();
  local.getClass(id).value().get().setName("Local edit");
  CHECK_FALSE(controller.changedFromLastGet());
  CHECK(controller.getUML().getClass(id).value().getName() == "Vertex");
}

TEST_CASE("Class names are unique and editing a class preserves its ID") {
  controller::Controller controller;
  const auto point = controller.addClass("Point").value();
  const auto line  = controller.addClass("Line").value();
  REQUIRE(point != line);
  controller.getUML();

  CHECK_FALSE(controller.addClass("Point").has_value());
  CHECK_FALSE(controller.changeClassName(point, "Line"));
  CHECK(controller.changeClassName(point, "Point"));
  CHECK_FALSE(controller.changedFromLastGet());

  REQUIRE(controller.changeClassPos(point, { -2, 8 }));
  REQUIRE(controller.changeClassDimensions(point, { 100, 50 }));
  REQUIRE(controller.setClassThreadSafety(point, true));
  CHECK(controller.changedFromLastGet());
  const auto value = controller.getUML().getClass(point).value();
  CHECK(value.getID() == point);
  CHECK(value.getName() == "Point");
  CHECK(value.getPos() == glm::ivec2(-2, 8));
  CHECK(value.getDimensions() == glm::ivec2(100, 50));
  CHECK(value.isThreadSafe());
  CHECK(controller.setClassThreadSafety(point, true));
  CHECK_FALSE(controller.changedFromLastGet());
}

TEST_CASE("Controller edits and removes individual overloads by index") {
  controller::Controller controller;
  const auto id = controller.addClass("File").value();
  REQUIRE(controller.addMethod(id, "read"));
  REQUIRE(controller.addMethod(id, "read"));
  REQUIRE(controller.changeMethodName(id, 1, "readAll"));
  REQUIRE(controller.changeMethodReturnType(id, 1, "bool"));
  REQUIRE(controller.changeMethodProtection(id, 1, model::MemberProtection::PROTECTED));
  REQUIRE(controller.setMethodStatic(id, 1, true));

  const auto methods = controller.getUML().getClass(id).value().getMethods();
  REQUIRE(methods.size() == 2);
  CHECK(methods[0].getName() == "read");
  CHECK_FALSE(methods[0].getProtection().has_value());
  CHECK_FALSE(methods[0].isStatic());
  CHECK(methods[1].getName() == "readAll");
  CHECK(methods[1].getProtection() == model::MemberProtection::PROTECTED);
  CHECK(methods[1].isStatic());

  REQUIRE(controller.changeMethodName(id, 1, "read"));
  REQUIRE(controller.removeMethod(id, 0));
  const auto remaining = controller.getUML().getClass(id).value().getMethods();
  REQUIRE(remaining.size() == 1);
  CHECK(remaining[0].getName() == "read");
  CHECK(remaining[0].getReturnType() == "bool");
}

TEST_CASE("Attribute names are unique within each class") {
  controller::Controller controller;
  const auto id    = controller.addClass("Point").value();
  const auto other = controller.addClass("Vector").value();
  REQUIRE(controller.addAttribute(id, "x"));
  REQUIRE(controller.addAttribute(id, "y"));
  REQUIRE(controller.addAttribute(other, "x"));
  controller.getUML();
  CHECK_FALSE(controller.addAttribute(id, "x"));
  CHECK_FALSE(controller.changeAttributeName(id, 0, "y"));
  CHECK_FALSE(controller.changedFromLastGet());

  REQUIRE(controller.changeAttributeName(id, 1, "height"));
  REQUIRE(controller.changeAttributeType(id, 1, "float"));
  REQUIRE(controller.changeAttributeProtection(id, 1, model::MemberProtection::PUBLIC));
  REQUIRE(controller.removeAttribute(id, 0));
  const auto attributes = controller.getUML().getClass(id).value().getAttributes();
  REQUIRE(attributes.size() == 1);
  CHECK(attributes[0].getName() == "height");
  CHECK(attributes[0].getType() == "float");
  CHECK(attributes[0].getProtection() == model::MemberProtection::PUBLIC);
}

TEST_CASE("Reordering declarations preserves overloads and the order of intervening rows") {
  controller::Controller controller;
  const auto id = controller.addClass("File").value();
  REQUIRE(controller.addMethod(id, "read"));
  REQUIRE(controller.addParameter(id, 0, "length"));
  REQUIRE(controller.addMethod(id, "read"));
  REQUIRE(controller.addMethod(id, "close"));
  REQUIRE(controller.addAttribute(id, "path"));
  REQUIRE(controller.addAttribute(id, "size"));
  REQUIRE(controller.addAttribute(id, "open"));
  REQUIRE(controller.changeAttributeType(id, 2, "bool"));
  const auto original = controller.getUML();

  // Move the parameterized overload past both other methods
  REQUIRE(controller.changeMethodPosition(id, 0, 2));
  CHECK(controller.changedFromLastGet());
  const auto methods = controller.getUML().getClass(id).value().getMethods();
  REQUIRE(methods.size() == 3);
  CHECK(methods[0].getName() == "read");
  CHECK(methods[0].getParamList().empty());
  CHECK(methods[1].getName() == "close");
  CHECK(methods[2].getName() == "read");
  REQUIRE(methods[2].getParamList().size() == 1);
  CHECK(methods[2].getParamList()[0].getName() == "length");

  // Move the typed attribute to the front
  REQUIRE(controller.changeAttributePosition(id, 2, 0));
  CHECK(controller.changedFromLastGet());
  const auto attributes = controller.getUML().getClass(id).value().getAttributes();
  REQUIRE(attributes.size() == 3);
  CHECK(attributes[0].getName() == "open");
  CHECK(attributes[0].getType() == "bool");
  CHECK(attributes[1].getName() == "path");
  CHECK(attributes[2].getName() == "size");

  // Reversing both moves restores the complete diagram
  REQUIRE(controller.changeMethodPosition(id, 2, 0));
  REQUIRE(controller.changeAttributePosition(id, 0, 2));
  CHECK(controller.getUML().toJSON() == original.toJSON());
}

TEST_CASE("Reordering validates both indices before accepting an unchanged position") {
  controller::Controller controller;
  const auto id = controller.addClass("Point").value();
  REQUIRE(controller.addMethod(id, "draw"));
  REQUIRE(controller.addAttribute(id, "x"));
  const auto original = controller.getUML();

  for (auto move : { &controller::Controller::changeMethodPosition, &controller::Controller::changeAttributePosition }) {
    CHECK((controller.*move)(id, 0, 0));
    CHECK_FALSE((controller.*move)(id + 1, 0, 0));
    CHECK_FALSE((controller.*move)(id, 1, 0));
    CHECK_FALSE((controller.*move)(id, 0, 1));
    CHECK_FALSE((controller.*move)(id, 1, 1));
    CHECK_FALSE(controller.changedFromLastGet());
  }
  CHECK(controller.getUML().toJSON() == original.toJSON());
}

TEST_CASE("Parameter edits are scoped to a single overload") {
  controller::Controller controller;
  const auto id = controller.addClass("File").value();
  REQUIRE(controller.addMethod(id, "write"));
  REQUIRE(controller.addMethod(id, "write"));
  REQUIRE(controller.addParameter(id, 0, "data"));
  REQUIRE(controller.addParameter(id, 1, "data"));
  REQUIRE(controller.addParameter(id, 1, "length"));
  controller.getUML();
  CHECK_FALSE(controller.addParameter(id, 1, "data"));
  CHECK_FALSE(controller.changeParameterName(id, 1, 0, "length"));
  CHECK_FALSE(controller.changedFromLastGet());

  REQUIRE(controller.changeParameterName(id, 1, 0, "buffer"));
  REQUIRE(controller.changeParameterType(id, 1, 0, "char *"));
  REQUIRE(controller.setParameterConst(id, 1, 0, true));
  REQUIRE(controller.removeParameter(id, 1, 1));
  const auto methods = controller.getUML().getClass(id).value().getMethods();
  REQUIRE(methods.size() == 2);
  const auto first  = methods[0].getParamList();
  const auto second = methods[1].getParamList();
  REQUIRE(first.size() == 1);
  REQUIRE(second.size() == 1);
  CHECK_FALSE(first[0].isConst());
  CHECK(first[0].getName() == "data");
  CHECK(second[0].isConst());
  CHECK(second[0].getName() == "buffer");
  CHECK(second[0].getType() == "char *");
}

TEST_CASE("Missing targets fail without changing the diagram") {
  controller::Controller controller;
  const auto id = controller.addClass("Point").value();
  REQUIRE(controller.addMethod(id, "draw"));
  controller.getUML();
  CHECK_FALSE(controller.removeClass(id + 1));
  CHECK_FALSE(controller.changeClassPos(id + 1, { 1, 1 }));
  CHECK_FALSE(controller.removeMethod(id, 1));
  CHECK_FALSE(controller.setMethodStatic(id, 1, true));
  CHECK_FALSE(controller.removeAttribute(id, 0));
  CHECK_FALSE(controller.changeAttributeType(id, 0, "int"));
  CHECK_FALSE(controller.addParameter(id, 1, "missing"));
  CHECK_FALSE(controller.setParameterConst(id, 0, 0, true));
  CHECK_FALSE(controller.changeParameterName(id, 0, 0, "missing"));
  CHECK_FALSE(controller.removeParameter(id, 0, 0));
  CHECK_FALSE(controller.addRelation(id, id + 1, model::RelationType::USAGE));
  CHECK_FALSE(controller.addRelation(id + 1, id, model::RelationType::USAGE));
  CHECK_FALSE(controller.removeRelation(id, id + 1));
  CHECK_FALSE(controller.changeRelationType(id, id + 1, model::RelationType::USAGE));
  CHECK_FALSE(controller.changedFromLastGet());
}

TEST_CASE("Joint edits affect only the requested directed relation and preserve earlier snapshots") {
  controller::Controller controller;
  const auto a = controller.addClass("A").value();
  const auto b = controller.addClass("B").value();
  REQUIRE(controller.addRelation(a, b, model::RelationType::USAGE));
  REQUIRE(controller.addRelation(b, a, model::RelationType::DEPENDENCY));
  const auto original = controller.getUML();
  const std::vector<glm::ivec2> joints{ { -3, 5 }, { 7, 9 } };

  CHECK_FALSE(controller.changeRelationJoints(a, a, joints));
  CHECK_FALSE(controller.changeRelationJoints(b + 1, a, joints));
  CHECK_FALSE(controller.changedFromLastGet());
  REQUIRE(controller.changeRelationJoints(a, b, joints));
  CHECK(controller.changedFromLastGet());

  const auto edited    = controller.getUML();
  const auto &relation = edited.getClasses().at(a).getRelations().front();
  CHECK(relation.getJoints() == joints);
  CHECK(relation.getType() == model::RelationType::USAGE);
  CHECK(relation.getID() == original.getClasses().at(a).getRelations().front().getID());
  CHECK(original.getClasses().at(a).getRelations().front().getJoints().empty());
  CHECK(edited.getClasses().at(b).getRelations().front().getJoints().empty());
  REQUIRE(controller.changeRelationJoints(a, b, joints));
  CHECK_FALSE(controller.changedFromLastGet());
}

TEST_CASE("Relation edits preserve IDs and order and class removal cleans up incoming relations") {
  controller::Controller controller;
  controller.changeUMLName("Scene");
  const auto a = controller.addClass("A").value();
  const auto b = controller.addClass("B").value();
  const auto c = controller.addClass("C").value();
  REQUIRE(controller.addRelation(a, c, model::RelationType::USAGE));
  REQUIRE(controller.addRelation(a, b, model::RelationType::DEPENDENCY));
  REQUIRE(controller.addRelation(c, b, model::RelationType::COMPOSITION));
  REQUIRE(controller.addRelation(b, a, model::RelationType::AGGREGATION));
  const auto before   = controller.getUML();
  const auto original = before.getClass(a).value().get().getRelations();
  REQUIRE(original.size() == 2);
  CHECK(original[0].getID() != original[1].getID());
  CHECK(original[0].getID() != before.getClass(c).value().get().getRelations().at(0).getID());

  CHECK_FALSE(controller.addRelation(a, c, model::RelationType::REALIZATION));
  CHECK(controller.changeRelationType(a, c, model::RelationType::USAGE));
  CHECK_FALSE(controller.changedFromLastGet());
  REQUIRE(controller.changeRelationType(a, c, model::RelationType::REALIZATION));
  const auto updated = controller.getUML().getClass(a).value().getRelations();
  REQUIRE(updated.size() == 2);
  CHECK(updated[0].getID() == original[0].getID());
  CHECK(updated[0].getType() == model::RelationType::REALIZATION);
  CHECK(updated[1].getID() == original[1].getID());
  CHECK(updated[1].getType() == model::RelationType::DEPENDENCY);

  REQUIRE(controller.removeClass(b));
  CHECK(controller.changedFromLastGet());
  const auto after = controller.getUML();
  CHECK(after.getName() == "Scene");
  CHECK_FALSE(after.getClass(b).has_value());
  CHECK(after.getClass(c).value().get().getRelations().empty());
  const auto remaining = after.getClass(a).value().get().getRelations();
  REQUIRE(remaining.size() == 1);
  CHECK(remaining[0].getDestination() == c);
  CHECK(remaining[0].getID() == original[0].getID());
  REQUIRE(controller.removeRelation(a, c));
  CHECK_FALSE(controller.removeRelation(a, c));
  CHECK(controller.getUML().getClass(a).value().getRelations().empty());
  CHECK(controller.addClass("B").value() != b);
}

TEST_CASE("Concurrent edits preserve every overload and reject duplicate attributes") {
  controller::Controller controller;
  const auto id     = controller.addClass("File").value();
  const auto append = [&] {
    for (int i = 0; i < 30; ++i) {
      controller.addMethod(id, "read");
      controller.addAttribute(id, "name");
    }
  };

  std::thread first(append);
  std::thread second(append);
  const auto snapshot = controller.getUML();
  first.join();
  second.join();

  CHECK(snapshot.getClass(id).has_value());
  const auto value = controller.getUML().getClass(id).value();
  CHECK(value.getMethods().size() == 60);
  CHECK(value.getAttributes().size() == 1);
}
