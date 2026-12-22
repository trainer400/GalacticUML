#pragma once

#include <functional>
#include <optional>

namespace controller {
class Controller;
}

namespace view {

/**
 * @brief Borrow the controller for the duration of a draw call
 */
class DrawContext {
public:
  explicit DrawContext(controller::Controller *p_controller = nullptr)
      : m_controller(p_controller) {}

  /**
   * @brief Get the controller when a diagram is connected
   */
  std::optional<std::reference_wrapper<controller::Controller>> getController() const {
    if (!m_controller) {
      return std::nullopt;
    }
    return std::ref(*m_controller);
  }

private:
  controller::Controller *m_controller;
};

} // namespace view
