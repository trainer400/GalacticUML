#include "galacticUML.h"

#include <cstdlib>
#include <exception>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>

namespace fixture {

/**
 * @brief A typed attribute or parameter in the reference diagram
 */
struct Field {
  const char *type;
  const char *name;
};

/**
 * @brief An operation as written in the diagram
 */
struct Operation {
  const char *name;
  std::initializer_list<Field> parameters{};
  const char *result                 = "";
  model::MemberProtection protection = model::MemberProtection::PUBLIC;
};

/**
 * @brief Fail at startup if the controller rejects part of the fixture
 */
static void check(bool p_success, const char *p_name) {
  if (!p_success) {
    throw std::runtime_error(std::string("Could not add diagram element ") + p_name);
  }
}

/**
 * @brief Populate the viewer through the same controller used for ordinary edits
 */
static void populate(controller::Controller &p_controller, view::ClassDiagramView &p_view) {
  p_controller.changeUMLName("GalacticUML");

  // Widths fit 30 px titles and 24 px declarations with 8 px of padding on each side
  // Leave the height at zero so the view fits all declarations to the grid
  auto box = [&](const char *p_name, glm::ivec2 p_pos, int p_width, std::initializer_list<Field> p_fields, std::initializer_list<Operation> p_methods,
                 model::MemberProtection p_access = model::MemberProtection::PRIVATE) {
    const auto id = p_controller.addClass(p_name);
    check(id.has_value(), p_name);
    check(p_controller.changeClassPos(*id, p_pos), p_name);
    check(p_controller.changeClassDimensions(*id, { p_width, 0 }), p_name);

    size_t index = 0;
    for (const auto &field : p_fields) {
      check(p_controller.addAttribute(*id, field.name), field.name);
      check(p_controller.changeAttributeType(*id, index, field.type), field.name);
      check(p_controller.changeAttributeProtection(*id, index, p_access), field.name);
      ++index;
    }

    index = 0;
    for (const auto &method : p_methods) {
      check(p_controller.addMethod(*id, method.name), method.name);
      check(p_controller.changeMethodProtection(*id, index, method.protection), method.name);
      check(p_controller.changeMethodReturnType(*id, index, method.result), method.name);

      size_t parameter = 0;
      for (const auto &arg : method.parameters) {
        check(p_controller.addParameter(*id, index, arg.name), arg.name);
        check(p_controller.changeParameterType(*id, index, parameter++, arg.type), arg.name);
      }
      ++index;
    }
    return *id;
  };

  // Common parameter declarations keep the long controller signatures readable
  const Field id{ "size_t", "p_id" };
  const Field name{ "std::string", "p_new_name" };
  const Field type{ "std::string", "p_new_type" };
  const Field protection{ "MemberProtection", "p_new_protection" };
  const Field return_type{ "std::string", "p_new_return_type" };
  const Field method_index{ "size_t", "p_method_idx" };
  const Field attribute_index{ "size_t", "p_attribute_idx" };
  const Field parameter_index{ "size_t", "p_parameter_idx" };
  const Field param_name{ "std::string", "p_new_param_name" };
  const Field from{ "size_t", "p_from_id" };
  const Field to{ "size_t", "p_to_id" };
  const Field position{ "Vec2", "p_new_pos" };

  // Model and enumerations in the upper right
  const auto relation_type =
      box("<<enumeration>> RelationType", { 60, 4 }, 26,
          { { "", "GENERALIZATION" }, { "", "AGGREGATION" }, { "", "COMPOSITION" }, { "", "DEPENDENCY" }, { "", "USAGE" }, { "", "REALIZATION" } },
          {}, model::MemberProtection::PUBLIC);
  const auto access = box("<<enumeration>> MemberProtection", { 170, 23 }, 30, { { "", "PRIVATE" }, { "", "PUBLIC" }, { "", "PROTECTED" } }, {},
                          model::MemberProtection::PUBLIC);

  const auto variable = box("Variable", { 210, 4 }, 26, { { "std::string", "m_name" }, { "std::string", "m_type" } },
                            { { "getName" }, { "getType" }, { "setName", { name } }, { "setType", { type } } });
  const auto attribute =
      box("Attribute", { 166, 6 }, 37, { { "MemberProtection", "m_protection" } }, { { "getProtection" }, { "setProtection", { protection } } });
  const auto parameter =
      box("Parameter", { 211, 46 }, 24, { { "bool", "m_const" } }, { { "isConst" }, { "setConst", { { "bool", "p_new_const" } } } });

  const auto method = box("Method", { 166, 40 }, 37,
                          { { "std::string", "m_name" },
                            { "std::string", "m_return_type" },
                            { "bool", "m_static" },
                            { "std::optional<MemberProtection>", "m_protection" },
                            { "Parameter[]", "m_param_list" } },
                          { { "getName" },
                            { "getReturnType" },
                            { "isStatic" },
                            { "getProtection" },
                            { "getParamList" },
                            { "setName", { name } },
                            { "setReturnType", { return_type } },
                            { "setParamList", { { "Parameter[]", "p_new_parameters" } } },
                            { "setStatic", { { "bool", "p_new_static" } } },
                            { "setProtection", { protection } },
                            { "clearProtection" } });

  const auto relation =
      box("Relation", { 57, 25 }, 32,
          { { "size_t", "m_relation_id" }, { "size_t", "m_relation_dest" }, { "RelationType", "m_type" }, { "Vec2[]", "m_joints" } },
          { { "getID" },
            { "getDestination" },
            { "getType" },
            { "getJoints" },
            { "setDestination", { { "size_t", "p_new_destination" } } },
            { "setType", { { "RelationType", "p_new_type" } } },
            { "setJoints", { { "Vec2[]", "p_new_joints" } } } });

  const Field relation_id{ "size_t", "p_relation_id" };
  const auto klass = box("Class", { 96, 4 }, 64,
                         { { "size_t", "m_id" },
                           { "std::string", "m_name" },
                           { "bool", "m_thread_safe" },
                           { "Vec2", "m_pos" },
                           { "Vec2", "m_dim" },
                           { "Method[]", "m_methods" },
                           { "Attribute[]", "m_attributes" },
                           { "Relation[]", "m_relations" } },
                         { { "getID" },
                           { "getName" },
                           { "isThreadSafe" },
                           { "getPos" },
                           { "getDimensions" },
                           { "getMethods" },
                           { "getAttributes" },
                           { "getRelation", { relation_id }, "std::optional<std::reference_wrapper<Relation>>" },
                           { "getRelations", {}, "std::vector" },
                           { "setName", { name } },
                           { "setThreadSafe", { { "bool", "p_new_thread_safe" } } },
                           { "setPos", { position } },
                           { "setDimensions", { { "Vec2", "p_new_dimensions" } } },
                           { "setMethods", { { "Methods", "p_new_methods" } } },
                           { "setAttributes", { { "Attributes", "p_new_attributes" } } },
                           { "addMethod", { { "Method", "p_new_method" } } },
                           { "addAttribute", { { "Attribute", "p_new_attribute" } } },
                           { "removeMethod", { { "std::string", "p_to_remove_method" } } },
                           { "removeAttribute", { { "std::string", "p_to_remove_attribute" } } },
                           { "[[nodiscard]] addRelation", { { "Relation", "p_new_relation" } }, "bool" },
                           { "removeRelation", { relation_id } } });

  const auto uml = box("UML", { 109, 58 }, 52, { { "std::string", "m_name" }, { "std::map<size_t, Class>", "m_classes" } },
                       { { "getName" },
                         { "setName", { { "std::string", "p_name" } } },
                         { "[[nodiscard]] addClass", { { "Class", "p_new_class" } }, "bool" },
                         { "removeClass", { id } },
                         { "getClass", { id }, "std::optional<std::reference_wrapper<Class>>" },
                         { "getClasses", {}, "std::map<size_t, Class>" } });

  // Controller in the lower right
  const auto controller =
      box("Controller", { 106, 80 }, 86,
          { { "UML", "m_uml_diagram" }, { "size_t", "m_class_id_counter" }, { "size_t", "m_relation_id_counter" }, { "bool", "m_changed" } },
          { { "getUML", {}, "UML" },
            { "changeUMLName", { name } },
            { "changedFromLastGet", {}, "bool" },
            { "addClass", { { "std::string", "p_new_class_name" } }, "std::optional<size_t>" },
            { "removeClass", { id }, "bool" },
            { "changeClassName", { id, name }, "bool" },
            { "changeClassPos", { id, position }, "bool" },
            { "changeClassDimensions", { id, { "Vec2", "p_new_class_dim" } }, "bool" },
            { "setClassThreadSafety", { id, { "bool", "p_thread_safe" } }, "bool" },
            { "addMethod", { id, name }, "bool" },
            { "removeMethod", { id, method_index }, "bool" },
            { "changeMethodName", { id, method_index, name }, "bool" },
            { "changeMethodReturnType", { id, method_index, return_type }, "bool" },
            { "changeMethodProtection", { id, method_index, protection }, "bool" },
            { "changeMethodPosition", { id, method_index, { "size_t", "p_new_method_idx" } }, "bool" },
            { "setMethodStatic", { id, method_index, { "bool", "p_static" } }, "bool" },
            { "addAttribute", { id, { "std::string", "p_new_attribute_name" } }, "bool" },
            { "removeAttribute", { id, attribute_index }, "bool" },
            { "changeAttributeName", { id, attribute_index, name }, "bool" },
            { "changeAttributeType", { id, attribute_index, type }, "bool" },
            { "changeAttributeProtection", { id, attribute_index, protection }, "bool" },
            { "changeAttributePosition", { id, attribute_index, { "size_t", "p_new_attribute_idx" } }, "bool" },
            { "addParameter", { id, method_index, param_name }, "bool" },
            { "removeParameter", { id, method_index, { "size_t", "p_param_idx" } }, "bool" },
            { "changeParameterName", { id, method_index, parameter_index, param_name }, "bool" },
            { "changeParameterType", { id, method_index, parameter_index, { "std::string", "p_new_param_type" } }, "bool" },
            { "setParameterConst", { id, method_index, parameter_index, { "bool", "p_const" } }, "bool" },
            { "addRelation", { from, to, { "RelationType", "p_type" } }, "bool" },
            { "removeRelation", { from, to }, "bool" },
            { "changeRelationType", { from, to, { "RelationType", "p_new_type" } }, "bool" },
            { "changeRelationJoints", { from, to, { "Vec2[]", "p_new_joints" } }, "bool" } });

  // Preserve the pictured view signatures as sample data
  const Field context{ "DrawContext&", "p_context" };
  const Field uml_arg{ "UML&", "p_uml" };
  const Field class_arg{ "Class", "p_class" };
  const Field relation_arg{ "Relation&", "p_relation" };
  const auto draw_context = box("DrawContext", { 5, 4 }, 52, { { "Controller*", "m_controller" } },
                                { { "getController", {}, "std::optional<std::reference_wrapper<Controller>>" } });
  const auto drawable     = box("<<Interface>> DrawableElement", { 18, 24 }, 26, {}, { { "draw", { context } } });
  const auto class_view   = box("ClassView", { 54, 50 }, 50,
                                { { "std::optional<size_t>", "m_changed_method" },
                                  { "std::optional<size_t>", "m_changed_attribute" },
                                  { "std::optional<size_t>", "m_modified_class" },
                                  { "std::optional<std::string>", "m_changed_title" },
                                  { "Vec2", "m_drag_offset" },
                                  { "Vec2", "m_resize_offset" },
                                  { "ImFont*", "m_font" } },
                                { { "drawClass", { class_arg, uml_arg, context } },
                                  { "handleDrag", { uml_arg, context } },
                                  { "handleResize", { uml_arg, context } },
                                  { "handleMethodChange", { uml_arg, context } },
                                  { "handleAttributeChange", { uml_arg, context } },
                                  { "handleTitleChange", { uml_arg, context } },
                                  { "handleAddAttribute", { uml_arg, context } },
                                  { "handleAddMethod", { uml_arg, context } },
                                  { "handleRemoveAttribute", { uml_arg, context } },
                                  { "handleRemoveMethod", { uml_arg, context } },
                                  { "handleChangeAttributePosition", { uml_arg, context } },
                                  { "handleChangeMethodPosition", { uml_arg, context } },
                                  { "handleRemoveClass", { uml_arg, context } } });
  const auto relation_view =
      box("RelationView", { 54, 88 }, 50,
          { { "std::optional<size_t>", "m_selected_relation" }, { "std::optional<size_t>", "m_selected_joint" }, { "Vec2", "m_drag_offset" } },
          { { "drawRelation", { relation_arg, uml_arg, context } },
            { "handleAddJoint", { uml_arg, context } },
            { "handleDragJoint", { uml_arg, context } },
            { "handleRemoveJoint", { uml_arg, context } },
            { "handleRemoveRelation", { uml_arg, context } } });
  const auto diagram =
      box("ClassDiagramView", { 14, 62 }, 34,
          { { "static constexpr size_t", "DOT_SPACING = 1" },
            { "Vec2", "m_view_dim" },
            { "Vec2", "m_view_pos" },
            { "ClassView", "m_class_view" },
            { "RelationView", "m_relation_view" } },
          { { "drawDottedPattern" }, { "onViewUpdate", { position, { "Vec2", "p_new_dim" } } }, { "handleAddClass", { uml_arg, context } } });

  const auto gui            = box("GUI", { 19, 84 }, 24, { { "Controller", "m_controller" }, { "ClassDiagramView", "m_uml_view" } }, { { "draw" } });
  const auto private_access = model::MemberProtection::PRIVATE;
  const auto app            = box("GalacticUML", { 3, 104 }, 56,
                                  { { "std::shared_ptr<framework::Vulkan>", "m_vulkan" },
                                    { "std::shared_ptr<framework::Window>", "m_window" },
                                    { "std::shared_ptr<framework::LogicalDevice>", "m_logical_device" },
                                    { "std::shared_ptr<framework::CommandPool>", "m_command_pool" },
                                    { "std::unique_ptr<framework::CommandBuffer>", "m_command_buffer" },
                                    { "std::unique_ptr<framework::SwapChain>", "m_swap_chain" },
                                    { "std::unique_ptr<framework::RenderPass>", "m_render_pass" },
                                    { "std::unique_ptr<framework::FrameBufferCollection>", "m_frame_buffer_collection" },
                                    { "std::unique_ptr<framework::DefaultRenderer>", "m_renderer" },
                                    { "GUI", "m_gui" } },
                                  { { "onUpdate", {}, "", private_access },
                                    { "onUpdateSize", {}, "", private_access },
                                    { "onGUIUpdate", {}, "", private_access },
                                    { "onClose", {}, "", private_access },
                                    { "run" },
                                    { "init" } });

  // Diamonds belong to the owning class, arrows point to the base or dependency
  auto connect = [&](size_t p_from, size_t p_to, model::RelationType p_type) { check(p_controller.addRelation(p_from, p_to, p_type), "relation"); };
  connect(attribute, variable, model::RelationType::GENERALIZATION);
  connect(parameter, variable, model::RelationType::GENERALIZATION);
  connect(attribute, access, model::RelationType::AGGREGATION);
  connect(method, access, model::RelationType::AGGREGATION);
  connect(method, parameter, model::RelationType::AGGREGATION);
  connect(relation, relation_type, model::RelationType::AGGREGATION);
  connect(klass, attribute, model::RelationType::AGGREGATION);
  connect(klass, method, model::RelationType::AGGREGATION);
  connect(klass, relation, model::RelationType::AGGREGATION);
  connect(uml, klass, model::RelationType::AGGREGATION);
  connect(controller, uml, model::RelationType::COMPOSITION);

  connect(drawable, draw_context, model::RelationType::USAGE);
  connect(diagram, drawable, model::RelationType::REALIZATION);
  connect(diagram, class_view, model::RelationType::COMPOSITION);
  connect(diagram, relation_view, model::RelationType::COMPOSITION);
  connect(gui, diagram, model::RelationType::COMPOSITION);
  connect(gui, controller, model::RelationType::COMPOSITION);
  connect(app, gui, model::RelationType::COMPOSITION);

  // Route the GUI connector below RelationView with two editable bends
  check(p_controller.changeRelationJoints(gui, controller, { { 49, 90 }, { 49, 107 } }), "GUI connector joints");

  // Show the entire diagram at startup, leaving pan and zoom to the viewer
  p_view.onViewUpdate({ 0, 0 }, { 240, 135 });
}

} // namespace fixture

/**
 * @brief Run the interactive view test until its window is closed
 */
int main() {
  try {
    GalacticUML application(fixture::populate);
    application.init();
    application.run();
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "GalacticUML view test: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
