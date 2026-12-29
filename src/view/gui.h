#pragma once

#include "classDiagramView.h"
#include "controller/controller.h"

namespace view {

/**
 * @brief Own the application diagram and its controller
 */
class GUI {
public:
  GUI() = default;

  /**
   * @brief Populate the diagram and set the initial view before the first frame
   */
  explicit GUI(void (&p_initialize)(controller::Controller &, ClassDiagramView &)) { p_initialize(m_controller, m_uml_view); }

  /**
   * @brief Apply the application defaults to the current ImGui context
   */
  static void applyDefaultStyle();

  /**
   * @brief Fill the application window with the diagram
   */
  void draw();

private:
  controller::Controller m_controller;
  ClassDiagramView m_uml_view;
};

} // namespace view
