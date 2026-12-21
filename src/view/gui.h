#pragma once

#include "classDiagramView.h"
#include "controller/controller.h"

namespace view {

/** @brief Own the application diagram and its controller */
class GUI {
public:
  /** @brief Fill the application window with the diagram */
  void draw();

private:
  controller::Controller m_controller;
  ClassDiagramView m_uml_view;
};

} // namespace view
