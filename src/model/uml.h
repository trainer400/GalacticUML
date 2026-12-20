#pragma once

#include "class.h"

#include <cstddef>
#include <map>
#include <mutex>
#include <optional>
#include <string>

namespace model {

/**
 * @brief A named UML diagram containing classes indexed by ID
 */
class UML {
public:
  /**
   * @brief Get the diagram name
   *
   * @return A copy of the name
   */
  std::string getName() const;

  /**
   * @brief Rename the diagram
   *
   * @param p_new_name New diagram name
   */
  void setName(std::string p_new_name);

  /**
   * @brief Add a class under its own ID
   *
   * @param p_new_class Class to add
   * @return True on insertion or false if the ID already exists
   */
  [[nodiscard]] bool addClass(Class p_new_class);

  /**
   * @brief Remove a class by ID if present
   *
   * @param p_id ID of the class to remove
   */
  void removeClass(size_t p_id);

  /**
   * @brief Find a class by ID
   *
   * @param p_id ID of the class to find
   * @return A copy of the class or @c std::nullopt if absent
   */
  std::optional<Class> getClass(size_t p_id) const;

  /**
   * @brief Get all classes indexed by ID
   *
   * @return An independent copy of the class map
   */
  std::map<size_t, Class> getClasses() const;

private:
  mutable std::mutex m_mutex;
  std::string m_name;
  std::map<size_t, Class> m_classes;
};

} // namespace model
