#include "view/gui.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <implot.h>
#include <vector>

TEST_CASE("A draw context borrows an optional controller") {
  controller::Controller controller;
  CHECK_FALSE(view::DrawContext().getController());
  view::DrawContext context(&controller);
  REQUIRE(context.getController());
  CHECK(&context.getController()->get() == &controller);
}

/**
 * @brief Exercise the same canvas and input handling without a display or Vulkan device
 */
struct DiagramFrame {
  controller::Controller controller;
  view::ClassDiagramView diagram;
  view::DrawContext context{ &controller };

  DiagramFrame() {
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGuiIO &io    = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = { 800, 600 };
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.ConfigInputTrickleEventQueue = false;
  }

  ~DiagramFrame() {
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
  }

  /**
   * @brief Submit one frame and return its draw commands
   */
  const ImDrawList &draw() {
    ImGui::NewFrame();
    ImGui::SetNextWindowPos({ 0, 0 });
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0, 0 });
    ImGui::Begin("Diagram", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    diagram.draw(context);
    const auto *list = ImGui::GetWindowDrawList();
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::Render();
    return *list;
  }

  /**
   * @brief Get the clip rectangle of a single class in the left half of the viewport
   */
  ImVec4 bounds() {
    for (const auto &cmd : draw().CmdBuffer) {
      if (cmd.ClipRect.z < ImGui::GetIO().DisplaySize.x / 2 && cmd.ElemCount > 0) {
        return cmd.ClipRect;
      }
    }
    FAIL("No class clip rectangle found");
    return {};
  }
};

TEST_CASE_METHOD(DiagramFrame, "A one-unit move shifts an automatically sized class by one grid interval") {
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.changeClassPos(id, { 2, 3 }));
  const auto initial = bounds();
  CHECK(initial.x == 32);
  CHECK(initial.y == 48);
  CHECK(initial.z == 32 + 13 * 16);
  CHECK(initial.w == 48 + 6 * 16);

  REQUIRE(controller.changeClassPos(id, { 3, 2 }));
  const auto moved = bounds();
  CHECK(moved.x == initial.x + 16);
  CHECK(moved.y == initial.y - 16);
  CHECK(moved.z == initial.z + 16);
  CHECK(moved.w == initial.w - 16);
}

TEST_CASE_METHOD(DiagramFrame, "Class text keeps the same proportions across zoom levels") {
  const size_t id = controller.addClass("MMMMMMMMMM").value();
  REQUIRE(controller.addAttribute(id, "x"));
  REQUIRE(controller.addAttribute(id, "y"));

  // Collect the top left vertex of each visible glyph in the title, "- x" and "- y"
  auto spacing = [&](float p_scale) {
    ImGui::GetIO().DisplaySize = { 320 * p_scale, 160 * p_scale };
    diagram.onViewUpdate({}, { 20, 10 });
    std::vector<ImVec2> glyphs;
    int vertices = 0;
    for (const auto &vertex : draw().VtxBuffer) {
      if (vertex.col == IM_COL32(19, 34, 52, 255) && vertices++ % 4 == 0) {
        glyphs.push_back(vertex.pos);
      }
    }

    // Measure between identical letters and between the two minus signs
    REQUIRE(glyphs.size() == 14);
    return ImVec2(glyphs[9].x - glyphs[0].x, glyphs[12].y - glyphs[10].y);
  };

  const auto initial = spacing(1.0f);
  for (float scale : { 0.25f, 0.5f, 1.15f, 4.0f }) {
    CAPTURE(scale);
    const auto zoomed = spacing(scale);
    CHECK(zoomed.x == Catch::Approx(initial.x * scale).margin(0.01));
    CHECK(zoomed.y == Catch::Approx(initial.y * scale).margin(0.01));
  }
}

TEST_CASE_METHOD(DiagramFrame, "Automatic class height includes every declaration row") {
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.changeClassPos(id, { 2, 2 }));
  REQUIRE(controller.addAttribute(id, "x"));
  REQUIRE(controller.addAttribute(id, "y"));
  REQUIRE(controller.addMethod(id, "move"));
  REQUIRE(controller.addMethod(id, "reset"));

  // A 28-pixel title and two compartments with 10 pixels of padding each
  const auto box = bounds();
  CHECK(box.w - box.y == 28 + 2 * 10 + 4 * 24);
}

TEST_CASE_METHOD(DiagramFrame, "A diagram renders each relation type between the closest class edges") {
  const size_t a = controller.addClass("Source").value();
  const size_t b = controller.addClass("Target").value();
  REQUIRE(controller.changeClassPos(a, { 3, 3 }));
  REQUIRE(controller.changeClassPos(b, { 28, 6 }));
  // The source uses its automatic width and the target fits its height to its rows
  REQUIRE(controller.changeClassDimensions(a, { 0, 8 }));
  REQUIRE(controller.changeClassDimensions(b, { 12, 0 }));
  REQUIRE(controller.addAttribute(a, "name"));
  REQUIRE(controller.addMethod(a, "load"));
  REQUIRE(controller.addParameter(a, 0, "id"));
  REQUIRE(controller.setParameterConst(a, 0, 0, true));
  REQUIRE(controller.setMethodStatic(a, 0, true));
  const int without_relation = draw().VtxBuffer.Size;
  CHECK_FALSE(controller.changedFromLastGet());

  // The shared vertical interval is [6, 11] units, so both endpoints lie at y = 136 pixels
  for (const auto type : { model::RelationType::GENERALIZATION, model::RelationType::AGGREGATION, model::RelationType::COMPOSITION,
                           model::RelationType::DEPENDENCY, model::RelationType::USAGE, model::RelationType::REALIZATION }) {
    CAPTURE(type);
    REQUIRE(controller.addRelation(a, b, type));
    const auto &list = draw();
    CHECK(list.VtxBuffer.Size > without_relation);
    bool start = false;
    bool end   = false;
    for (const auto &vertex : list.VtxBuffer) {
      if (vertex.pos.y > 133 && vertex.pos.y < 139) {
        start |= vertex.pos.x > 254 && vertex.pos.x < 258;
        end |= vertex.pos.x > 446 && vertex.pos.x < 450;
      }
    }
    CHECK(start);
    CHECK(end);
    REQUIRE(controller.removeRelation(a, b));
  }
}

TEST_CASE_METHOD(DiagramFrame, "Pan and cursor-centered zoom move the projected class without editing its geometry") {
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.changeClassPos(id, { 6, 6 }));
  REQUIRE(controller.changeClassDimensions(id, { 12, 6 }));

  ImGuiIO &io = ImGui::GetIO();
  io.AddMousePosEvent(96, 96);
  CHECK(bounds().z == 288);
  io.AddMouseWheelEvent(0, 1);
  CHECK(bounds().z == 288);

  io.AddKeyEvent(ImGuiMod_Ctrl, true);
  io.AddMouseWheelEvent(0, 1);
  const auto zoomed = bounds();
  CHECK(zoomed.x == Catch::Approx(96));
  CHECK(zoomed.z == Catch::Approx(96 + 192 * 1.15f));

  io.AddMouseButtonEvent(ImGuiMouseButton_Right, true);
  draw();
  io.AddMousePosEvent(130, 120);
  const auto moved = bounds();
  CHECK(moved.x == Catch::Approx(130));
  CHECK(moved.y == Catch::Approx(120));
  CHECK(moved.z == Catch::Approx(zoomed.z + 34));
  const auto value = controller.getUML().getClass(id);
  REQUIRE(value);
  CHECK(value->getPos() == glm::ivec2(6, 6));
  CHECK(value->getDimensions() == glm::ivec2(12, 6));
}

TEST_CASE_METHOD(DiagramFrame, "Dragging previews the class and its connector together and commits only on drop") {
  const size_t source = controller.addClass("Source").value();
  const size_t target = controller.addClass("Target").value();
  REQUIRE(controller.changeClassPos(source, { 2, 3 }));
  REQUIRE(controller.changeClassPos(target, { 28, 6 }));
  REQUIRE(controller.addRelation(source, target, model::RelationType::GENERALIZATION));

  // Grab inside the class at 20 pixels per unit with a shifted viewport
  diagram.onViewUpdate({ -1, 1 }, { 40, 30 });
  ImGuiIO &io = ImGui::GetIO();
  io.AddMousePosEvent(99, 74);
  draw();
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
  const auto initial = bounds();
  CHECK(initial.x == 60);
  CHECK(initial.y == 40);

  // Move by roughly three units on each axis, keeping the original grab offset
  io.AddMousePosEvent(156, 137);
  const auto &preview = draw();
  bool box            = false;
  bool connector      = false;
  for (const auto &cmd : preview.CmdBuffer) {
    box |= cmd.ClipRect.x == 120 && cmd.ClipRect.y == 100;
  }
  for (const auto &vertex : preview.VtxBuffer) {
    connector |= vertex.col == IM_COL32(184, 209, 229, 255) && vertex.pos.x > 378 && vertex.pos.x < 382 && vertex.pos.y > 158 && vertex.pos.y < 162;
  }
  CHECK(box);
  CHECK(connector);
  CHECK_FALSE(controller.changedFromLastGet());
  CHECK(controller.getUML().getClass(source)->getPos() == glm::ivec2(2, 3));

  // Account for motion on the release frame too
  io.AddMousePosEvent(136, 157);
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
  const auto dropped = bounds();
  CHECK(dropped.x == 100);
  CHECK(dropped.y == 120);
  CHECK(controller.changedFromLastGet());
  CHECK(controller.getUML().getClass(source)->getPos() == glm::ivec2(4, 7));
}

TEST_CASE_METHOD(DiagramFrame, "Dragging overlapping classes grabs only the topmost one and supports cancellation") {
  const size_t bottom = controller.addClass("Bottom").value();
  const size_t top    = controller.addClass("Top").value();
  ImGuiIO &io         = ImGui::GetIO();
  io.AddMousePosEvent(50, 20);
  draw();
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
  draw();
  io.AddMousePosEvent(98, 84);
  draw();

  SECTION("Release moves only the top class") {
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK(controller.getUML().getClass(top)->getPos() == glm::ivec2(3, 4));
  }
  SECTION("Escape discards the preview even if the mouse keeps moving") {
    io.AddKeyEvent(ImGuiKey_Escape, true);
    draw();
    io.AddMousePosEvent(150, 100);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK(controller.getUML().getClass(top)->getPos() == glm::ivec2(0, 0));
  }
  CHECK(controller.getUML().getClass(bottom)->getPos() == glm::ivec2(0, 0));
}

TEST_CASE_METHOD(DiagramFrame, "Grid dots stay at the same diagram coordinates across zoom levels") {
  // Show the same region at each scale, with the first dot at (-1, 1)
  for (float scale : { 0.25f, 1.0f, 4.0f }) {
    CAPTURE(scale);
    ImGui::GetIO().DisplaySize = { 128 * scale, 128 * scale };
    diagram.onViewUpdate({ -1.25f, 0.5f }, { 8, 8 });

    // Check the top left vertex of each two-pixel dot in drawing order
    int vertices = 0;
    for (const auto &vertex : draw().VtxBuffer) {
      if (vertex.col != IM_COL32(56, 66, 83, 255)) {
        continue;
      }
      if (vertices % 4 == 0) {
        const int index = vertices / 4;
        CHECK(vertex.pos.x + 1 == Catch::Approx((4 + 16 * (index % 8)) * scale));
        CHECK(vertex.pos.y + 1 == Catch::Approx((8 + 16 * (index / 8)) * scale));
      }
      ++vertices;
    }
    CHECK(vertices == 8 * 8 * 4);
  }
}

TEST_CASE_METHOD(DiagramFrame, "The empty GUI fills the viewport and redraws its grid after a resize") {
  view::GUI gui;
  auto frame = [&](ImVec2 p_size) {
    ImGui::GetIO().DisplaySize = p_size;
    ImGui::NewFrame();
    gui.draw();
    ImGui::Render();
    return ImGui::GetDrawData()->TotalVtxCount;
  };

  const int initial = frame({ 800, 600 });
  const int smaller = frame({ 400, 300 });
  CHECK(smaller > 0);
  // A proportional resize keeps the same diagram area and grid intersections visible
  CHECK(smaller == initial);
  CHECK(frame({ 800, 600 }) == initial);
}
