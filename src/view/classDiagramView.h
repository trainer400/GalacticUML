#pragma once

#include "classView.h"
#include "drawableElement.h"
#include "relationView.h"

namespace view {

/**
 * @brief Display a UML snapshot in a pannable, zoomable diagram
 */
class ClassDiagramView : public DrawableElement {
public:
  /**
   * @brief Draw the grid, relations and classes in that order
   */
  void draw(DrawContext &p_context) override;

  /**
   * @brief Draw dots aligned with the diagram origin
   */
  void drawDottedPattern();

  /**
   * @brief Set the upper left corner and visible extent in diagram units
   */
  void onViewUpdate(glm::vec2 p_new_pos, glm::vec2 p_new_dim);

  /**
   * @brief Create a class where the user double-clicks an empty part of the diagram
   */
  void handleAddClass(model::UML &p_uml, DrawContext &p_context);

private:
  static constexpr size_t DOT_SPACING = 1;
  glm::vec2 m_view_dim{ 0.0f };
  glm::vec2 m_view_pos{ 0.0f };
  ClassView m_class_view;
  RelationView m_relation_view;
};

} // namespace view
