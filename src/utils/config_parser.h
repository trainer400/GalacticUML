#pragma once

#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>

#include <imgui.h>
#include <json.hpp>

namespace utils {

/**
 * @brief The class takes as input the config map with config_key, config
 * and allows the user to fetch config entries with their type, automatically
 * performing repetitive parsing checks
 */
class ConfigParser {
public:
  /**
   * @brief Construct a new ConfigParser object
   */
  ConfigParser(const std::map<std::string, std::string> &config)
      : m_config_map(config) {}

  /**
   * @brief Read the top-level entries of a JSON configuration object
   * @return Decoded strings and JSON text for all other values, or std::nullopt
   * if the input is invalid JSON or has a non-object root
   */
  static std::optional<std::map<std::string, std::string>> readConfig(std::string &p_config) {
    const auto object = nlohmann::json::parse(p_config, nullptr, false);
    if (!object.is_object())
      return std::nullopt;

    // Keep nested objects and arrays as single values for later parsing
    std::map<std::string, std::string> entries;
    for (const auto &[key, value] : object.items())
      entries.emplace(key, value.is_string() ? value.get<std::string>() : value.dump());

    return entries;
  }

  /**
   * @brief Build a JSON object, embedding serialized objects and arrays
   * All other values remain strings
   * @return The serialized configuration or std::nullopt for invalid UTF-8
   */
  static std::optional<std::string> buildConfig(std::map<std::string, std::string> &p_config) {
    auto object = nlohmann::json::object();
    for (const auto &[key, value] : p_config) {
      // Only a complete JSON object or array represents a nested configuration
      auto nested = nlohmann::json::parse(value, nullptr, false);
      if (nested.is_structured() && value.find('\0') == std::string::npos)
        object[key] = std::move(nested);
      else
        object[key] = value;
    }

    // Serialization validates the encoding of keys and string values
    try {
      return object.dump();
    } catch (const nlohmann::json::type_error &) {
      return std::nullopt;
    }
  }

  /**
   * @brief Get the desired configuration specified by the key.
   * The return optional may be empty in case of configuration parsing errors
   */
  template <typename T> std::optional<T> getConfig(const std::string &p_config_name);

private:
  // Internal copy map used as data source
  std::map<std::string, std::string> m_config_map;
};

// Float parsing implementation
template <> inline std::optional<float> ConfigParser::getConfig(const std::string &p_config_name) {
  float result = 0;

  // Key not present in config
  auto config_it = m_config_map.find(p_config_name);
  if (config_it == m_config_map.end())
    return std::nullopt;

  // Parse the result
  try {
    result = std::stof(config_it->second);
  } catch (...) {
    return std::nullopt;
  }

  return result;
}

// Double parsing implementation
template <> inline std::optional<double> ConfigParser::getConfig(const std::string &p_config_name) {
  double result = 0;

  // Key not present in config
  auto config_it = m_config_map.find(p_config_name);
  if (config_it == m_config_map.end())
    return std::nullopt;

  // Parse the result
  try {
    result = std::stod(config_it->second);
  } catch (...) {
    return std::nullopt;
  }

  return result;
}

// Int parsing implementation
template <> inline std::optional<int> ConfigParser::getConfig(const std::string &p_config_name) {
  int result = 0;

  // Key not present in config
  auto config_it = m_config_map.find(p_config_name);
  if (config_it == m_config_map.end())
    return std::nullopt;

  // Parse the result
  try {
    result = std::stoi(config_it->second);
  } catch (...) {
    return std::nullopt;
  }

  return result;
}

// Bool parsing implementation
template <> inline std::optional<bool> ConfigParser::getConfig(const std::string &p_config_name) {
  // Key not present in config
  auto config_it = m_config_map.find(p_config_name);
  if (config_it == m_config_map.end())
    return std::nullopt;

  return config_it->second != "0" && config_it->second != "false";
}

template <> inline std::optional<ImColor> ConfigParser::getConfig(const std::string &p_config_name) {
  ImColor result;

  // Key not present in config
  auto config_it = m_config_map.find(p_config_name);
  if (config_it == m_config_map.end())
    return std::nullopt;

  // Create the string stream
  std::string value;
  std::stringstream color_stream(config_it->second);

  // Parse the string using an arbitrary char as separator
  char separator;
  if (!(color_stream >> result.Value.x) || !(color_stream >> separator))
    return std::nullopt;
  if (!(color_stream >> result.Value.y) || !(color_stream >> separator))
    return std::nullopt;
  if (!(color_stream >> result.Value.z) || !(color_stream >> separator))
    return std::nullopt;
  if (!(color_stream >> result.Value.w))
    return std::nullopt;

  return result;
}

template <> inline std::optional<std::string> ConfigParser::getConfig(const std::string &p_config_name) {
  // Key not present in config
  auto config_it = m_config_map.find(p_config_name);
  if (config_it == m_config_map.end())
    return std::nullopt;

  return config_it->second;
}

} // namespace utils
