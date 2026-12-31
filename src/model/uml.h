#pragma once

#include "class.h"
#include "serializable.h"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>

namespace model {

/**
 * @brief A named UML diagram containing classes indexed by ID
 */
class UML : public Serializable {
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
   * @brief Find a stored class by ID
   *
   * @param p_id ID of the class to find
   * @return A reference valid until the class is erased or the diagram is
   * replaced or destroyed, or @c std::nullopt if absent
   */
  std::optional<std::reference_wrapper<Class>> getClass(size_t p_id) &;
  std::optional<std::reference_wrapper<const Class>> getClass(size_t p_id) const &;

  /**
   * @brief Take a class from a temporary diagram without borrowing its storage
   *
   * @param p_id ID of the class to find
   * @return The class or @c std::nullopt if absent
   */
  std::optional<Class> getClass(size_t p_id) &&;
  std::optional<Class> getClass(size_t p_id) const && = delete;

  /**
   * @brief Access classes indexed by ID
   *
   * @return The stored map by reference, or by value for a temporary diagram
   */
  std::map<size_t, Class> &getClasses() &;
  const std::map<size_t, Class> &getClasses() const &;
  std::map<size_t, Class> getClasses() &&;
  std::map<size_t, Class> getClasses() const && = delete;

  /**
   * @brief Serialize the diagram to JSON
   */
  std::string toJSON() const override;

  /**
   * @brief Restore a diagram from JSON
   *
   * @param p_json JSON document to read
   * @return The restored object or @c std::nullopt for invalid input
   */
  static std::optional<UML> createFromJSON(std::string &p_json);

private:
  std::string m_name;
  std::map<size_t, Class> m_classes;
};

} // namespace model
