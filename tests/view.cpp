#include "view/gui.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <implot.h>

TEST_CASE("A draw context borrows an optional controller") {
  controller::Controller controller;
  CHECK_FALSE(view::DrawContext().getController());
  view::DrawContext context(&controller);
  REQUIRE(context.getController());
  CHECK(&context.getController()->get() == &controller);
}

/** @brief Exercise the same canvas and input handling without a display or Vulkan device */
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

  /** @brief Submit one frame and return its draw commands */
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
};

TEST_CASE_METHOD(DiagramFrame, "A diagram renders each relation type between the closest class edges") {
  const size_t a = controller.addClass("Source").value();
  const size_t b = controller.addClass("Target").value();
  REQUIRE(controller.changeClassPos(a, { 50, 50 }));
  REQUIRE(controller.changeClassPos(b, { 450, 90 }));
  REQUIRE(controller.changeClassDimensions(a, { 200, 120 }));
  REQUIRE(controller.changeClassDimensions(b, { 180, 120 }));
  REQUIRE(controller.addAttribute(a, "name"));
  REQUIRE(controller.addMethod(a, "load"));
  REQUIRE(controller.addParameter(a, 0, "id"));
  REQUIRE(controller.setParameterConst(a, 0, 0, true));
  REQUIRE(controller.setMethodStatic(a, 0, true));
  const int without_relation = draw().VtxBuffer.Size;
  CHECK_FALSE(controller.changedFromLastGet());

  // The shared vertical interval is [90, 170], so both endpoints lie at y = 130
  for (const auto type : { model::RelationType::GENERALIZATION, model::RelationType::AGGREGATION, model::RelationType::COMPOSITION,
                           model::RelationType::DEPENDENCY, model::RelationType::USAGE, model::RelationType::REALIZATION }) {
    CAPTURE(type);
    REQUIRE(controller.addRelation(a, b, type));
    const auto &list = draw();
    CHECK(list.VtxBuffer.Size > without_relation);
    bool start = false;
    bool end   = false;
    for (const auto &vertex : list.VtxBuffer) {
      if (vertex.pos.y > 127 && vertex.pos.y < 133) {
        start |= vertex.pos.x > 248 && vertex.pos.x < 252;
        end |= vertex.pos.x > 448 && vertex.pos.x < 452;
      }
    }
    CHECK(start);
    CHECK(end);
    REQUIRE(controller.removeRelation(a, b));
  }
}

TEST_CASE_METHOD(DiagramFrame, "Pan and cursor-centered zoom move the projected class without editing its geometry") {
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.changeClassPos(id, { 100, 100 }));
  REQUIRE(controller.changeClassDimensions(id, { 200, 100 }));

  // Each class clips its declarations to its projected rectangle
  auto bounds = [&]() {
    for (const auto &cmd : draw().CmdBuffer) {
      if (cmd.ClipRect.z < 400 && cmd.ElemCount > 0) {
        return cmd.ClipRect;
      }
    }
    FAIL("No class clip rectangle found");
    return ImVec4{};
  };

  ImGuiIO &io = ImGui::GetIO();
  io.AddMousePosEvent(100, 100);
  CHECK(bounds().z == 300);
  io.AddMouseWheelEvent(0, 1);
  CHECK(bounds().z == 300);

  io.AddKeyEvent(ImGuiMod_Ctrl, true);
  io.AddMouseWheelEvent(0, 1);
  const auto zoomed = bounds();
  CHECK(zoomed.x == Catch::Approx(100));
  CHECK(zoomed.z > 300);

  io.AddMouseButtonEvent(ImGuiMouseButton_Right, true);
  draw();
  io.AddMousePosEvent(130, 120);
  const auto moved = bounds();
  CHECK(moved.x == Catch::Approx(130));
  CHECK(moved.y == Catch::Approx(120));
  CHECK(moved.z == Catch::Approx(zoomed.z + 30));
  const auto value = controller.getUML().getClass(id);
  REQUIRE(value);
  CHECK(value->getPos() == glm::ivec2(100, 100));
  CHECK(value->getDimensions() == glm::ivec2(200, 100));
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
  CHECK(smaller < initial);
  CHECK(frame({ 800, 600 }) == initial);
}
