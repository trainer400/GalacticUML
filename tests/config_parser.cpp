#include "utils/config_parser.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Configuration entries retain their top-level keys and decoded string values") {
  std::string config = R"({"name":"A \"quoted\" name","count":42,"visible":false,"other":null})";
  const auto entries = utils::ConfigParser::readConfig(config);
  REQUIRE(entries);
  CHECK(entries->at("name") == R"(A "quoted" name)");
  CHECK(entries->at("count") == "42");
  CHECK(entries->at("visible") == "false");
  CHECK(entries->at("other") == "null");

  utils::ConfigParser parser(*entries);
  CHECK(parser.getConfig<int>("count") == 42);
  CHECK(parser.getConfig<bool>("visible") == false);
}

TEST_CASE("Nested configurations stay intact until explicitly parsed") {
  std::string config = R"({"style":{"font":{"size":14},"name":"a,b}"},"colors":[1,2,3]})";
  auto entries       = utils::ConfigParser::readConfig(config);
  REQUIRE(entries);
  REQUIRE(entries->size() == 2);
  CHECK(entries->at("colors") == "[1,2,3]");

  const auto style = utils::ConfigParser::readConfig(entries->at("style"));
  REQUIRE(style);
  CHECK(style->at("font") == R"({"size":14})");
  CHECK(style->at("name") == "a,b}");
}

TEST_CASE("An empty configuration is distinct from invalid or non-object JSON") {
  std::string config = "{}";
  const auto entries = utils::ConfigParser::readConfig(config);
  REQUIRE(entries);
  CHECK(entries->empty());

  for (std::string invalid : { "", "{", R"({"key":})", "[]", "null", "42" })
    CHECK_FALSE(utils::ConfigParser::readConfig(invalid));
}

TEST_CASE("Building a configuration embeds nested objects and arrays") {
  std::map<std::string, std::string> entries{ { "style", R"({"font":{"size":14}})" }, { "colors", "[1,2,3]" }, { "label", "A \"quoted\" name\n" } };
  auto config = utils::ConfigParser::buildConfig(entries);
  REQUIRE(config);

  const auto object = nlohmann::json::parse(*config);
  CHECK(object.at("style").at("font").at("size") == 14);
  CHECK(object.at("colors").is_array());
  CHECK(utils::ConfigParser::readConfig(*config) == entries);
}

TEST_CASE("Building a configuration preserves scalar text and escapes keys") {
  std::map<std::string, std::string> entries{ { "a\"b", "42" },        { "visible", "false" }, { "other", "null" },
                                              { "text", "{literal}" }, { "empty", "" },        { "binary", std::string("{}\0suffix", 9) } };
  const auto config = utils::ConfigParser::buildConfig(entries);
  REQUIRE(config);
  CHECK(nlohmann::json::parse(*config) == nlohmann::json(entries));
}

TEST_CASE("Building an empty configuration succeeds and invalid UTF-8 fails") {
  std::map<std::string, std::string> entries;
  CHECK(utils::ConfigParser::buildConfig(entries) == "{}");

  entries["name"] = "\xff";
  CHECK_FALSE(utils::ConfigParser::buildConfig(entries));
}
