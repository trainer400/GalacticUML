#include "controller/controller.h"

#include <catch2/catch_test_macros.hpp>
#include <json.hpp>
#include <limits>

static nlohmann::json diagramDocument() {
  return nlohmann::json::parse(R"({
    "name": "Geometry",
    "classes": [
      {
        "id": 4, "name": "Line", "thread_safe": true, "pos": [-5, 6], "dim": [20, 12],
        "attributes": [{"name": "length", "type": "double", "protection": "PRIVATE"}],
        "methods": [
          {"name": "draw", "return_type": "void", "static": true, "protection": "PROTECTED",
           "param_list": [
             {"name": "point", "type": "Point &", "const": true},
             {"name": "scale", "type": "float", "const": false}
           ]},
          {"name": "draw", "return_type": "void", "static": false, "protection": null, "param_list": []}
        ],
        "relations": [{"relation_id": 37, "relation_dest": 19, "type": "AGGREGATION"}]
      },
      {
        "id": 19, "name": "Point", "thread_safe": false, "pos": [0, 0], "dim": [0, 0],
        "attributes": [], "methods": [], "relations": []
      }
    ]
  })");
}

template <typename T> static void checkDocument(const nlohmann::json &p_document) {
  auto text           = p_document.dump();
  const auto restored = T::createFromJSON(text);
  REQUIRE(restored);
  const model::Serializable &serializable = *restored;
  CHECK(nlohmann::json::parse(serializable.toJSON()) == p_document);
}

TEST_CASE("Each serializable model object can be read and written independently") {
  const auto document = diagramDocument();
  const auto &line    = document.at("classes").at(0);
  checkDocument<model::UML>(document);
  checkDocument<model::Class>(line);
  checkDocument<model::Method>(line.at("methods").at(0));
  checkDocument<model::Method>(line.at("methods").at(1));
  checkDocument<model::Relation>(line.at("relations").at(0));
}

TEST_CASE("Relation joints round-trip in source order using diagram coordinates") {
  auto document      = diagramDocument();
  auto &relation     = document["classes"][0]["relations"][0];
  relation["joints"] = { { -3, 6 }, { 9, 6 }, { 9, 4 } };
  checkDocument<model::Relation>(relation);
  checkDocument<model::UML>(document);
}

TEST_CASE("Model factories reject malformed input and invalid nested fields") {
  std::string broken = "{";
  CHECK_FALSE(model::UML::createFromJSON(broken));
  CHECK_FALSE(model::Class::createFromJSON(broken));
  CHECK_FALSE(model::Method::createFromJSON(broken));
  CHECK_FALSE(model::Relation::createFromJSON(broken));

  auto document = diagramDocument();
  auto &line    = document["classes"][0];
  SECTION("Missing field") { line.erase("name"); }
  SECTION("Wrong collection type") { line["attributes"] = nullptr; }
  SECTION("Wrong boolean type") { line["methods"][0]["param_list"][0]["const"] = 1; }
  SECTION("Unknown protection") { line["methods"][0]["protection"] = "INTERNAL"; }
  SECTION("Unknown relation type") { line["relations"][0]["type"] = "OTHER"; }
  SECTION("Invalid joint list") { line["relations"][0]["joints"] = nullptr; }
  SECTION("Incomplete joint") { line["relations"][0]["joints"] = { { 1, 2 }, { 3 } }; }
  SECTION("Fractional joint") { line["relations"][0]["joints"] = { { 5, 2.5 } }; }
  SECTION("Negative ID") { line["id"] = -1; }
  SECTION("Fractional ID") { line["relations"][0]["relation_id"] = 1.5; }
  SECTION("Oversized coordinate") { line["pos"][0] = std::numeric_limits<unsigned int>::max(); }
  SECTION("Wrong vector size") { line["dim"] = { 1, 2, 3 }; }
  SECTION("Duplicate class ID") { line["id"] = 19; }
  SECTION("Missing destination") { line["relations"][0]["relation_dest"] = 20; }
  SECTION("Duplicate relation destination") { line["relations"].push_back({ { "relation_id", 45 }, { "relation_dest", 19 }, { "type", "USAGE" } }); }
  auto text = document.dump();
  CHECK_FALSE(model::UML::createFromJSON(text));
}

TEST_CASE("Controller import replaces the diagram and resumes editing after sparse IDs") {
  controller::Controller controller;
  REQUIRE(controller.addClass("Old"));
  controller.getUML();

  const auto document = diagramDocument();
  auto text           = document.dump(2);
  REQUIRE(controller.createUMLFromJSON(text));
  CHECK(controller.exportUMLJSON() == document.dump());
  CHECK(controller.changedFromLastGet());

  const auto snapshot = controller.getUML();
  REQUIRE(snapshot.getClasses().size() == 2);
  const auto &line = snapshot.getClasses().at(4);
  CHECK(line.getPos() == glm::ivec2(-5, 6));
  CHECK(line.getDimensions() == glm::ivec2(20, 12));
  CHECK(line.isThreadSafe());
  REQUIRE(line.getMethods().size() == 2);
  CHECK(line.getMethods()[0].getProtection() == model::MemberProtection::PROTECTED);
  CHECK_FALSE(line.getMethods()[1].getProtection());
  CHECK(line.getRelation(37).value().get().getType() == model::RelationType::AGGREGATION);

  REQUIRE(controller.createUMLFromJSON(text));
  CHECK_FALSE(controller.changedFromLastGet());
  REQUIRE(controller.addClass("Plane") == 20);
  REQUIRE(controller.addRelation(19, 20, model::RelationType::USAGE));
  CHECK(controller.getUML().getClasses().at(19).getRelation(38).has_value());
}

TEST_CASE("Failed imports preserve controller state, counters and pending changes") {
  controller::Controller controller;
  REQUIRE(controller.addClass("First") == 0);
  const auto original = controller.exportUMLJSON();
  REQUIRE(original);

  auto document = diagramDocument();
  auto &line    = document["classes"][0];
  auto &point   = document["classes"][1];
  SECTION("Invalid model") { point.erase("dim"); }
  SECTION("Duplicate class name") { point["name"] = "Line"; }
  SECTION("Duplicate attribute name") { line["attributes"].push_back(nlohmann::json(line["attributes"][0])); }
  SECTION("Duplicate parameter name") { line["methods"][0]["param_list"][1]["name"] = "point"; }
  SECTION("Duplicate relation ID across classes") { point["relations"] = line["relations"]; }
  SECTION("Class counter would overflow") {
    point["id"] = std::numeric_limits<size_t>::max();
    line["relations"].clear();
  }
  SECTION("Relation counter would overflow") { line["relations"][0]["relation_id"] = std::numeric_limits<size_t>::max(); }

  auto text = document.dump();
  CHECK_FALSE(controller.createUMLFromJSON(text));
  CHECK(controller.changedFromLastGet());
  CHECK(controller.exportUMLJSON() == original);
  controller.getUML();
  CHECK_FALSE(controller.createUMLFromJSON(text));
  CHECK_FALSE(controller.changedFromLastGet());
  REQUIRE(controller.addClass("Second") == 1);
  REQUIRE(controller.addRelation(0, 1, model::RelationType::DEPENDENCY));
  CHECK(controller.getUML().getClasses().at(0).getRelation(0).has_value());
}

TEST_CASE("An identical import preserves pending edits and retired IDs") {
  controller::Controller controller;
  REQUIRE(controller.addClass("First") == 0);
  REQUIRE(controller.addClass("Second") == 1);
  REQUIRE(controller.addRelation(0, 1, model::RelationType::USAGE));
  REQUIRE(controller.removeClass(1));
  auto text = controller.exportUMLJSON().value();

  REQUIRE(controller.createUMLFromJSON(text));
  CHECK(controller.changedFromLastGet());
  REQUIRE(controller.addClass("Third") == 2);
  REQUIRE(controller.addRelation(0, 2, model::RelationType::USAGE));
  CHECK(controller.getUML().getClasses().at(0).getRelation(1).has_value());
}

TEST_CASE("A raw null byte cannot hide trailing data after a diagram") {
  auto text = diagramDocument().dump();
  text.push_back('\0');
  text += "trailing data";
  CHECK_FALSE(model::UML::createFromJSON(text));
}

TEST_CASE("Controller JSON preserves escaped text, empty diagrams and export failures") {
  controller::Controller controller;
  controller.changeUMLName("a \"quoted\" name\nπ");
  auto text = controller.exportUMLJSON().value();
  controller::Controller copy;
  REQUIRE(copy.createUMLFromJSON(text));
  CHECK(copy.getUML().getName() == controller.getUML().getName());
  CHECK(copy.addClass("First") == 0);

  controller.changeUMLName("\xff");
  CHECK_FALSE(controller.exportUMLJSON());
  CHECK(controller.changedFromLastGet());
}
