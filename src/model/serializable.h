#pragma once

#include <string>

namespace model {

/**
 * @brief A model object that can be written as a JSON document
 */
class Serializable {
public:
  virtual ~Serializable() = default;

  /**
   * @brief Serialize this object and its owned members
   *
   * @return A UTF-8 JSON string
   */
  virtual std::string toJSON() const = 0;
};

} // namespace model
