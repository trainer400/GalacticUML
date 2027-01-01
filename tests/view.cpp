#include "view/gui.h"

#include <algorithm>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cmath>
#include <implot.h>
#include <string_view>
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
    ImGui::GetIO().Fonts->AddFontDefault(); // Match the Vulkan renderer's initial atlas
    view::GUI::applyDefaultStyle();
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
   * @brief Move the mouse and submit both frames of a left click
   */
  void click(ImVec2 p_position) {
    auto &io = ImGui::GetIO();
    io.AddMousePosEvent(p_position.x, p_position.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    draw();
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
  }

  /**
   * @brief Check that only the expected row has the settings highlight
   */
  bool highlighted(float p_top, float p_height = 24) {
    int vertices = 0;
    for (const auto &vertex : draw().VtxBuffer) {
      if (vertex.col == IM_COL32(255, 218, 147, 255)) {
        CHECK((vertex.pos.y == p_top || vertex.pos.y == p_top + p_height));
        ++vertices;
      }
    }
    return vertices == 4;
  }

  /**
   * @brief Locate the controls without depending on the popup position or font size
   */
  std::vector<ImVec2> controls(ImGuiCol p_color) {
    std::vector<ImVec2> fields;
    const auto &list  = *ImGui::GetDrawData()->CmdLists.back();
    const ImU32 color = ImGui::GetColorU32(p_color);

    // Only the first triangle of a filled rectangle uses three new vertices, even with rounded corners
    std::vector<bool> used(list.VtxBuffer.Size);
    for (int i = 0; i < list.IdxBuffer.Size; i += 3) {
      const auto a = list.IdxBuffer[i];
      const auto b = list.IdxBuffer[i + 1];
      const auto c = list.IdxBuffer[i + 2];
      if (!used[a] && !used[b] && !used[c] && list.VtxBuffer[a].col == color) {
        const auto &corner = list.VtxBuffer[a].pos;
        fields.emplace_back(corner.x + 5, corner.y + 5);
      }
      used[a] = used[b] = used[c] = true;
    }
    return fields;
  }

  /**
   * @brief Select all text in an input and type its replacement
   */
  void replace(ImVec2 p_field, const char *p_text) {
    click(p_field);
    auto &io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl, true);
    io.AddKeyEvent(ImGuiKey_A, true);
    draw();
    io.AddKeyEvent(ImGuiKey_A, false);
    io.AddKeyEvent(ImGuiMod_Ctrl, false);
    io.AddInputCharactersUTF8(p_text);
    draw();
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

TEST_CASE_METHOD(DiagramFrame, "Class titles and declarations use the embedded bold and regular faces") {
  auto &io        = ImGui::GetIO();
  const int count = io.Fonts->Fonts.Size;
  view::GUI::applyDefaultStyle();
  CHECK(io.Fonts->Fonts.Size == count);
  REQUIRE(io.FontDefault);
  auto *bold = view::detail::titleFont();
  REQUIRE(bold);
  CHECK(std::string_view(io.FontDefault->GetDebugName()) == "Droid Sans Regular");
  CHECK(std::string_view(bold->GetDebugName()) == "Droid Sans Bold");

  // Compare the actual advance between consecutive letters in the title and method
  const size_t id = controller.addClass("MM").value();
  REQUIRE(controller.addMethod(id, "MM"));
  std::vector<float> positions;
  int vertices = 0;
  for (const auto &vertex : draw().VtxBuffer) {
    if (vertex.col == IM_COL32(19, 34, 52, 255) && vertices++ % 4 == 0) {
      positions.push_back(vertex.pos.x);
    }
  }
  REQUIRE(positions.size() == 6);
  CHECK(ImGui::GetStyle().FontSizeBase == 16);
  CHECK(positions[1] - positions[0] == Catch::Approx(bold->CalcTextSizeA(30, 1000, 0, "M").x).margin(0.01));
  CHECK(positions[3] - positions[2] == Catch::Approx(io.FontDefault->CalcTextSizeA(24, 1000, 0, "M").x).margin(0.01));
}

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

  // A 32-pixel title and two compartments with 8 pixels of padding each
  const auto box = bounds();
  CHECK(box.w - box.y == 32 + 2 * 8 + 4 * 24);
}

TEST_CASE_METHOD(DiagramFrame, "Each separator button appears on approach and disappears when the pointer leaves") {
  const auto id = controller.addClass("Box").value();
  draw();

  // Identify each button by the position of its dark or highlighted circle
  const auto visible = [&](float p_x, float p_y) {
    ImGui::GetIO().AddMousePosEvent(p_x, p_y);
    int buttons = 0;
    for (const auto &vertex : draw().VtxBuffer) {
      if (vertex.col == IM_COL32(38, 84, 119, 255) || vertex.col == IM_COL32(0, 111, 173, 255)) {
        buttons |= vertex.pos.y < 48 ? 1 : 2;
      }
    }
    return buttons;
  };
  CHECK(visible(100, 32) == 0);
  CHECK(visible(176, 32) == 1);
  CHECK(ImGui::GetMouseCursor() != ImGuiMouseCursor_Hand);
  click({ 176, 32 });
  CHECK(controller.getUML().getClass(id)->getAttributes().empty());
  CHECK(visible(192, 32) == 1);
  CHECK(ImGui::GetMouseCursor() == ImGuiMouseCursor_Hand);
  CHECK(visible(210, 64) == 2);
  CHECK(visible(192, 64) == 2);
  CHECK(visible(400, 200) == 0);

  const auto front = controller.addClass("Front").value();
  REQUIRE(controller.changeClassPos(front, { 8, 0 }));
  CHECK(visible(192, 32) == 0);

  auto &io = ImGui::GetIO();
  SECTION("Resizing past both separators hides the buttons until release") {
    CHECK(visible(336, 32) == 1);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    CHECK(visible(336, 32) == 0);
    CHECK(visible(368, 64) == 0);
    CHECK(ImGui::GetMouseCursor() == ImGuiMouseCursor_ResizeEW);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    CHECK(visible(368, 64) == 2);
  }

  SECTION("Dragging the class beside a separator button hides it until release") {
    CHECK(visible(304, 32) == 1);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    CHECK(visible(304, 32) == 0);
    CHECK(visible(336, 32) == 0);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    CHECK(visible(336, 32) == 1);
    CHECK(controller.getUML().getClass(front)->getPos() == glm::ivec2(10, 0));
  }
}

TEST_CASE_METHOD(DiagramFrame, "The separator buttons add distinct declarations and follow the attribute rows") {
  const auto id = controller.addClass("Box").value();
  REQUIRE(controller.changeClassDimensions(id, { 13, 6 }));
  draw();

  // Both halves of the attribute button belong to it, including the title side
  click({ 192, 30 });
  click({ 192, 30 });
  auto value = controller.getUML().getClass(id).value();
  REQUIRE(value.getAttributes().size() == 2);
  CHECK(value.getAttributes()[0].getName() == "attribute");
  CHECK(value.getAttributes()[1].getName() == "attribute2");
  CHECK(value.getMethods().empty());
  CHECK_FALSE(ImGui::GetIO().WantTextInput);

  // The method separator moved down one row and a fixed height must still fit each addition
  click({ 192, 90 });
  click({ 192, 90 });
  value = controller.getUML().getClass(id).value();
  REQUIRE(value.getMethods().size() == 2);
  CHECK(value.getMethods()[0].getName() == "method");
  CHECK(value.getMethods()[1].getName() == "method2");
  CHECK(value.getDimensions() == glm::ivec2(13, 6));
  CHECK(bounds().w == 144);

  REQUIRE(controller.changeAttributeName(id, 0, "x"));
  click({ 192, 37 });
  value = controller.getUML().getClass(id).value();
  REQUIRE(value.getAttributes().size() == 3);
  CHECK(value.getAttributes().back().getName() == "attribute");
}

TEST_CASE_METHOD(DiagramFrame, "Separator buttons stay on top of the right class after pan and zoom") {
  const float scale = GENERATE(0.5f, 1.0f, 2.0f);
  const auto back   = controller.addClass("Back").value();
  const auto front  = controller.addClass("Front").value();
  diagram.onViewUpdate({ -2, -1 }, { 50 / scale, 37.5f / scale });
  draw();

  // The inset keeps the buttons clear of the right resize grip
  const float x = 240 * scale - 10 * scale - std::max(6.0f, 6 * scale);
  ImGui::GetIO().AddMousePosEvent(x, 48 * scale);
  draw();
  CHECK(ImGui::GetMouseCursor() == ImGuiMouseCursor_Hand);
  click({ x, 48 * scale });
  click({ x, 80 * scale });
  const auto snapshot = controller.getUML();
  const auto &top     = snapshot.getClasses().at(front);
  const auto &bottom  = snapshot.getClasses().at(back);
  CHECK(top.getAttributes().size() == 1);
  CHECK(top.getMethods().size() == 1);
  CHECK(bottom.getAttributes().empty());
  CHECK(bottom.getMethods().empty());
  CHECK(top.getPos() == glm::ivec2(0));
  CHECK(top.getDimensions() == glm::ivec2(0));
}

TEST_CASE_METHOD(DiagramFrame, "Pressing a separator button cannot start a drag or resize") {
  const auto id   = controller.addClass("Box").value();
  const int width = GENERATE(0, 1);
  REQUIRE(controller.changeClassDimensions(id, { width, 0 }));
  draw();
  auto &io = ImGui::GetIO();
  io.AddMousePosEvent(width == 0 ? 199 : 14, 64);
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
  draw();
  io.AddMousePosEvent(260, 120);
  draw();
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
  draw();
  const auto value = controller.getUML().getClass(id).value();
  CHECK(value.getPos() == glm::ivec2(0));
  CHECK(value.getDimensions() == glm::ivec2(width, 0));
  CHECK(value.getMethods().size() == 1);
}

TEST_CASE_METHOD(DiagramFrame, "The title stays centered when entering, typing and committing a rename") {
  const float scale = GENERATE(0.5f, 1.0f, 1.15f, 2.0f);
  const size_t id   = controller.addClass("Box").value();
  diagram.onViewUpdate({}, { 50 / scale, 37.5f / scale });

  // Give the title glyphs the same color in both modes so the caret and selection are excluded
  constexpr auto ink                      = IM_COL32(19, 34, 52, 255);
  ImGui::GetStyle().Colors[ImGuiCol_Text] = ImGui::ColorConvertU32ToFloat4(ink);
  const auto center                       = [&]() {
    float left  = ImGui::GetIO().DisplaySize.x;
    float right = 0;
    for (const auto &vertex : draw().VtxBuffer) {
      if (vertex.col == ink) {
        left  = std::min(left, vertex.pos.x);
        right = std::max(right, vertex.pos.x);
      }
    }
    REQUIRE(left < right);
    return (left + right) / 2;
  };

  const float original = center();
  click({ 40 * scale, 14 * scale });
  click({ 40 * scale, 14 * scale });
  CHECK(center() == Catch::Approx(original).margin(1));

  // Measure the very frame that replaces the selected text with a wider name
  ImGui::GetIO().AddInputCharactersUTF8("Rectangle");
  const float edited = center();
  ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, true);
  draw();
  CHECK(center() == Catch::Approx(edited).margin(1));
  CHECK(controller.getUML().getClass(id)->getName() == "Rectangle");
}

TEST_CASE_METHOD(DiagramFrame, "Double clicking the topmost class title edits a private draft") {
  const size_t bottom = controller.addClass("Point").value();
  const size_t top    = controller.addClass("Old name").value();
  diagram.onViewUpdate({ -2, -2 }, { 25, 18.75f });
  auto &io = ImGui::GetIO();
  draw();

  // At double zoom the title runs from y = 64 to y = 128
  click({ 140, 103 });
  click({ 140, 103 });
  io.AddInputCharactersUTF8("Vertex");
  draw();
  CHECK_FALSE(controller.changedFromLastGet());
  CHECK(controller.getUML().getClass(top)->getName() == "Old name");

  const auto press = [&](ImGuiKey p_key) {
    io.AddKeyEvent(p_key, true);
    draw();
    io.AddKeyEvent(p_key, false);
    draw();
  };
  SECTION("Enter accepts the replacement") {
    press(ImGuiKey_Enter);
    CHECK(controller.getUML().getClass(top)->getName() == "Vertex");
  }
  SECTION("An outside click accepts the replacement") {
    click({ 720, 550 });
    CHECK(controller.getUML().getClass(top)->getName() == "Vertex");
  }
  SECTION("Escape discards the replacement") {
    press(ImGuiKey_Escape);
    click({ 720, 550 });
    CHECK(controller.getUML().getClass(top)->getName() == "Old name");
  }
  SECTION("A duplicate stays editable") {
    replace({ 140, 103 }, "Point");
    press(ImGuiKey_Enter);
    CHECK(std::ranges::any_of(draw().VtxBuffer, [](const ImDrawVert &p_vertex) { return p_vertex.col == IM_COL32(232, 63, 63, 255); }));
    CHECK(controller.getUML().getClass(top)->getName() == "Old name");
    replace({ 140, 103 }, "Vector");
    press(ImGuiKey_Enter);
    CHECK(controller.getUML().getClass(top)->getName() == "Vector");
  }
  SECTION("Dragging from the title or its edge selects text without moving or resizing the class") {
    io.AddMousePosEvent(GENERATE(65.0f, 142.0f), 90);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    draw();
    io.AddMousePosEvent(210, 156);
    draw();
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK_FALSE(controller.changedFromLastGet());
    press(ImGuiKey_Enter);
    const auto value = controller.getUML().getClass(top);
    REQUIRE(value);
    CHECK(value->getName() == "Vertex");
    CHECK(value->getPos() == glm::ivec2(0));
    CHECK(value->getDimensions() == glm::ivec2(0));
  }
  SECTION("The draft stays active while panning") {
    diagram.onViewUpdate({ 25, 20 }, { 25, 18.75f });
    draw();
    draw();
    press(ImGuiKey_Enter);
    CHECK(controller.getUML().getClass(top)->getName() == "Vertex");
  }
  SECTION("Removing the class cancels the draft") {
    REQUIRE(controller.removeClass(top));
    press(ImGuiKey_Enter);
    CHECK_FALSE(controller.getUML().getClass(top));
  }
  CHECK(controller.getUML().getClass(bottom)->getName() == "Point");
}

TEST_CASE_METHOD(DiagramFrame, "Only an already selected class accepts a single click on a declaration") {
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.addAttribute(id, "x"));
  REQUIRE(controller.addMethod(id, "move"));
  draw();
  const int initial = ImGui::GetDrawData()->CmdListsCount;
  click({ 60, 48 });
  CHECK_FALSE(highlighted(36));
  click({ 90, 48 });
  REQUIRE(highlighted(36));
  click({ 60, 80 });
  REQUIRE(highlighted(68));
  CHECK(ImGui::GetDrawData()->CmdListsCount == initial);
  CHECK_FALSE(controller.changedFromLastGet());

  SECTION("Clicking empty space clears the row") {
    click({ 700, 500 });
    CHECK_FALSE(highlighted(68));
    click({ 60, 80 });
    CHECK_FALSE(highlighted(68));
  }
  SECTION("Switching classes selects only the new class") {
    const auto other = controller.addClass("Other").value();
    REQUIRE(controller.changeClassPos(other, { 20, 0 }));
    REQUIRE(controller.addMethod(other, "draw"));
    draw();
    click({ 380, 80 });
    CHECK_FALSE(highlighted(68));
    click({ 410, 80 });
    CHECK(highlighted(68));
    click({ 60, 80 });
    CHECK_FALSE(highlighted(68));
  }
  SECTION("Adding an attribute remains available") {
    click({ 192, 32 });
    CHECK(controller.getUML().getClass(id)->getAttributes().size() == 2);
    CHECK_FALSE(highlighted(68));
    click({ 60, 72 });
    CHECK(highlighted(60));
  }
  SECTION("Adding a method keeps the class ready for a single row click") {
    click({ 192, 70 });
    CHECK(controller.getUML().getClass(id)->getMethods().size() == 2);
    CHECK_FALSE(highlighted(68));
    click({ 60, 104 });
    CHECK(highlighted(92));
  }
  SECTION("Removing the selected row clears it before the index is reused") {
    REQUIRE(controller.removeMethod(id, 0));
    CHECK_FALSE(highlighted(68));
    REQUIRE(controller.addMethod(id, "draw"));
    CHECK_FALSE(highlighted(68));
  }
  SECTION("Resizing takes priority over a declaration at the edge") {
    auto &io = ImGui::GetIO();
    io.AddMousePosEvent(207, 80);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    draw();
    io.AddMousePosEvent(239, 80);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    CHECK_FALSE(highlighted(68));
    CHECK(controller.getUML().getClass(id)->getDimensions().x == 15);
  }
  SECTION("Dragging from the declaration moves the class") {
    auto &io = ImGui::GetIO();
    io.AddMousePosEvent(90, 80);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    draw();
    io.AddMousePosEvent(122, 96);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK(controller.getUML().getClass(id)->getPos() == glm::ivec2(2, 1));
    CHECK(highlighted(84));
  }
}

TEST_CASE_METHOD(DiagramFrame, "Plain arrows select declarations in order without changing the diagram") {
  auto &io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.addAttribute(id, "x"));
  REQUIRE(controller.addMethod(id, "move"));
  const auto original = controller.getUML();
  draw();

  const auto press = [&](ImGuiKey p_key, float p_top) {
    io.AddKeyEvent(p_key, true);
    CHECK(highlighted(p_top));
    CHECK_FALSE(controller.changedFromLastGet());
    io.AddKeyEvent(p_key, false);
    draw();
  };

  click({ 60, 16 });
  SECTION("Down starts at the first row and both directions stop at the ends") {
    press(ImGuiKey_DownArrow, 36);
    press(ImGuiKey_DownArrow, 68);
    press(ImGuiKey_DownArrow, 68);
    press(ImGuiKey_UpArrow, 36);
    press(ImGuiKey_UpArrow, 36);
    CHECK(controller.getUML().toJSON() == original.toJSON());
  }
  SECTION("Up starts at the last row and Delete acts on that selection") {
    press(ImGuiKey_UpArrow, 68);
    io.AddKeyEvent(ImGuiKey_Delete, true);
    draw();
    io.AddKeyEvent(ImGuiKey_Delete, false);
    draw();
    CHECK(controller.getUML().getClass(id)->getMethods().empty());
    CHECK(highlighted(36));
  }
  SECTION("An empty attribute compartment is skipped") {
    REQUIRE(controller.removeAttribute(id, 0));
    press(ImGuiKey_DownArrow, 68);
    press(ImGuiKey_UpArrow, 68);
  }
  SECTION("An empty class has no row to select") {
    REQUIRE(controller.removeAttribute(id, 0));
    REQUIRE(controller.removeMethod(id, 0));
    io.AddKeyEvent(ImGuiKey_UpArrow, true);
    CHECK_FALSE(highlighted(36));
    CHECK_FALSE(controller.changedFromLastGet());
  }
}

TEST_CASE_METHOD(DiagramFrame, "Enter opens settings for the highlighted declaration") {
  auto &io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.addAttribute(id, "x"));
  REQUIRE(controller.addMethod(id, "move"));
  draw();
  const auto press = [&](ImGuiKey p_key) {
    io.AddKeyEvent(p_key, true);
    draw();
    io.AddKeyEvent(p_key, false);
    draw();
  };

  // Selecting only the class leaves Enter without a target
  click({ 60, 16 });
  press(ImGuiKey_Enter);
  REQUIRE(controls(ImGuiCol_PopupBg).empty());

  const bool method = GENERATE(false, true);
  if (method) {
    click({ 60, 80 });
  } else {
    // Keep the pointer over the add button while navigating to the new attribute
    click({ 192, 32 });
    press(ImGuiKey_DownArrow);
    press(ImGuiKey_DownArrow);
  }
  const float top = method ? 68 : 60;
  REQUIRE(highlighted(top));
  press(GENERATE(ImGuiKey_Enter, ImGuiKey_KeypadEnter));
  REQUIRE(highlighted(top));
  REQUIRE(controls(ImGuiCol_FrameBg).size() == (method ? 4 : 3));

  // Reopening the same popup starts at the end even after moving the caret
  press(ImGuiKey_Home);
  press(ImGuiKey_Escape);
  REQUIRE(controls(ImGuiCol_PopupBg).empty());
  press(ImGuiKey_Enter);
  io.AddInputCharactersUTF8("More");
  draw();
  const auto value = controller.getUML().getClass(id);
  REQUIRE(value);
  CHECK(value->getAttributes()[0].getName() == "x");
  CHECK(value->getAttributes().back().getName() == (method ? "x" : "attributeMore"));
  CHECK(value->getMethods()[0].getName() == (method ? "moveMore" : "move"));
}

TEST_CASE_METHOD(DiagramFrame, "Ctrl and vertical arrows move the highlighted declaration within its compartment") {
  const bool method = GENERATE(false, true);
  const size_t id   = controller.addClass("Point").value();
  REQUIRE(controller.addAttribute(id, "x"));
  REQUIRE(controller.addAttribute(id, "y"));
  REQUIRE(controller.addMethod(id, "move"));
  REQUIRE(controller.addMethod(id, "move"));
  REQUIRE(controller.addParameter(id, 0, "offset"));
  draw();

  // Inspect the highlight and change flag on the same frame as the key press
  auto &io           = ImGui::GetIO();
  const float first  = method ? 92 : 36;
  const float second = first + 24;
  const auto press   = [&](ImGuiKey p_key, float p_top, bool p_changed) {
    io.AddKeyEvent(p_key, true);
    CHECK(highlighted(p_top));
    CHECK(controller.changedFromLastGet() == p_changed);
    io.AddKeyEvent(p_key, false);
    draw();
  };

  // Plain arrows move the highlight and Ctrl moves the selected declaration
  click({ 60, 16 });
  click({ 60, first + 12 });
  REQUIRE(highlighted(first));
  press(ImGuiKey_DownArrow, second, false);
  press(ImGuiKey_UpArrow, first, false);
  io.AddKeyEvent(ImGuiMod_Ctrl, true);
  press(ImGuiKey_UpArrow, first, false);
  press(ImGuiKey_DownArrow, second, true);
  press(ImGuiKey_DownArrow, second, false);

  // Only the selected list changes, including when both overloads have the same name
  const auto moved = controller.getUML().getClass(id).value();
  CHECK(moved.getAttributes()[0].getName() == (method ? "x" : "y"));
  CHECK(moved.getAttributes()[1].getName() == (method ? "y" : "x"));
  CHECK(moved.getMethods()[0].getParamList().empty() == method);
  CHECK(moved.getMethods()[1].getParamList().empty() == !method);

  press(ImGuiKey_UpArrow, first, true);
  io.AddKeyEvent(ImGuiMod_Ctrl, false);
  const auto restored = controller.getUML().getClass(id).value();
  CHECK(restored.getAttributes()[0].getName() == "x");
  CHECK(restored.getMethods()[0].getParamList().size() == 1);
}

TEST_CASE_METHOD(DiagramFrame, "Double clicking empty space centers a new class on the pointer") {
  const float scale = GENERATE(0.5f, 1.0f, 1.25f);
  diagram.onViewUpdate({ -10, -5 }, { 50 / scale, 37.5f / scale });
  draw();

  // The center of a 13-unit wide class lies halfway between grid lines
  const ImVec2 center(184 * scale, 144 * scale);
  click(center);
  click(center);
  const auto box = bounds();
  CHECK((box.x + box.z) / 2 == Catch::Approx(center.x));
  CHECK((box.y + box.w) / 2 == Catch::Approx(center.y));
}

TEST_CASE_METHOD(DiagramFrame, "New classes snap to the nearest grid position after centering") {
  diagram.onViewUpdate({ -10, -5 }, { 25, 18.75f });
  draw();
  click({ 99, 60 });
  CHECK(controller.getUML().getClasses().empty());
  click({ 99, 60 });
  auto classes = controller.getUML().getClasses();
  REQUIRE(classes.size() == 1);
  CHECK(classes.begin()->second.getPos() == glm::ivec2(-13, -6));
  CHECK(classes.begin()->second.getName() == "Class");

  click({ 552, 291 });
  click({ 552, 291 });
  classes = controller.getUML().getClasses();
  REQUIRE(classes.size() == 2);
  CHECK(classes.rbegin()->second.getPos() == glm::ivec2(1, 1));
  CHECK(classes.rbegin()->second.getName() == "Class2");
}

TEST_CASE_METHOD(DiagramFrame, "Double clicking a class, grip or relation never creates a class") {
  const size_t a = controller.addClass("Source").value();
  const size_t b = controller.addClass("Target").value();
  REQUIRE(controller.changeClassPos(a, { 0, 6 }));
  REQUIRE(controller.changeClassPos(b, { 24, 6 }));
  REQUIRE(controller.addRelation(a, b, model::RelationType::USAGE));
  REQUIRE(controller.addRelation(a, a, model::RelationType::DEPENDENCY));
  draw();

  // Class body, resize grip, usage connector, label and self-relation
  for (const ImVec2 pos : { ImVec2(60, 140), ImVec2(211, 170), ImVec2(300, 144), ImVec2(296, 132), ImVec2(180, 64) }) {
    CAPTURE(pos.x, pos.y);
    click(pos);
    click(pos);
    REQUIRE(controller.getUML().getClasses().size() == 2);
  }
}

TEST_CASE_METHOD(DiagramFrame, "A connector selects, previews and commits individual joints in path order") {
  const size_t a = controller.addClass("Source").value();
  const size_t b = controller.addClass("Target").value();
  REQUIRE(controller.changeClassPos(a, { 0, 6 }));
  REQUIRE(controller.changeClassPos(b, { 28, 6 }));
  REQUIRE(controller.addRelation(a, b, model::RelationType::GENERALIZATION));
  auto &io = ImGui::GetIO();
  draw();

  const auto joints     = [&] { return controller.getUML().getClass(a).value().getRelations().front().getJoints(); };
  const auto selectedAt = [&](float p_x, float p_y) {
    for (const auto &vertex : draw().VtxBuffer) {
      if (vertex.col == IM_COL32(255, 218, 147, 255) && std::abs(vertex.pos.x - p_x) <= 4 && std::abs(vertex.pos.y - p_y) <= 4) {
        return true;
      }
    }
    return false;
  };

  click({ 320, 144 });
  CHECK(joints().empty());
  click({ 320, 144 });
  REQUIRE(joints() == std::vector<glm::ivec2>{ { 20, 9 } });
  REQUIRE(selectedAt(320, 144));
  CHECK(controller.getUML().getClasses().size() == 2);

  SECTION("Dragging preserves the grab offset and writes only on release") {
    io.AddMousePosEvent(324, 144);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    draw();
    io.AddMousePosEvent(327, 288);
    REQUIRE(selectedAt(320, 288));
    CHECK_FALSE(controller.changedFromLastGet());
    CHECK(joints() == std::vector<glm::ivec2>{ { 20, 9 } });

    SECTION("Escape discards the preview even while the mouse is held") {
      io.AddKeyEvent(ImGuiKey_Escape, true);
      draw();
      io.AddKeyEvent(ImGuiKey_Escape, false);
      io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
      draw();
      CHECK(joints() == std::vector<glm::ivec2>{ { 20, 9 } });
    }
    SECTION("The release position determines the new joint") {
      io.AddMousePosEvent(327, 304);
      io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
      draw();
      CHECK(controller.changedFromLastGet());
      CHECK(joints() == std::vector<glm::ivec2>{ { 20, 19 } });
      REQUIRE(selectedAt(320, 304));

      // Split the first diagonal halfway between the source corner and the joint
      click({ 264, 248 });
      click({ 264, 248 });
      REQUIRE(joints() == std::vector<glm::ivec2>{ { 17, 16 }, { 20, 19 } });
      CHECK(controller.getUML().getClasses().size() == 2);
    }
  }

  SECTION("Selecting a segment reveals its handles and Delete removes only the chosen joint") {
    click({ 384, 144 });
    click({ 384, 144 });
    REQUIRE(joints() == std::vector<glm::ivec2>{ { 20, 9 }, { 24, 9 } });
    click({ 320, 320 });
    click({ 256, 144 });
    CHECK_FALSE(selectedAt(320, 144));
    const auto &list = draw();
    CHECK(std::ranges::any_of(list.VtxBuffer, [](const ImDrawVert &p_v) {
      return p_v.col == IM_COL32(130, 207, 240, 255) && p_v.pos.x > 316 && p_v.pos.x < 324 && p_v.pos.y > 146;
    }));
    click({ 320, 144 });
    REQUIRE(selectedAt(320, 144));
    io.AddKeyEvent(ImGuiKey_Delete, true);
    draw();
    io.AddKeyEvent(ImGuiKey_Delete, false);
    draw();
    REQUIRE(joints() == std::vector<glm::ivec2>{ { 24, 9 } });
    CHECK(controller.getUML().getClasses().size() == 2);
  }

  SECTION("Pan and zoom preserve joint picking in diagram space") {
    diagram.onViewUpdate({ 10, 4 }, { 25, 18.75f });
    draw();
    io.AddMousePosEvent(320, 160);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    draw();
    io.AddMousePosEvent(352, 224);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK(joints() == std::vector<glm::ivec2>{ { 21, 11 } });
  }
}

TEST_CASE_METHOD(DiagramFrame, "Delete removes only the selected connector when no joint is selected") {
  const size_t a = controller.addClass("Source").value();
  const size_t b = controller.addClass("Target").value();
  REQUIRE(controller.changeClassPos(a, { 0, 6 }));
  REQUIRE(controller.changeClassPos(b, { 28, 6 }));
  REQUIRE(controller.addRelation(a, a, model::RelationType::DEPENDENCY));
  REQUIRE(controller.addRelation(a, b, model::RelationType::GENERALIZATION));
  if (GENERATE(false, true)) {
    REQUIRE(controller.changeRelationJoints(a, b, { { 20, 9 } }));
  }
  draw();

  // Transfer selection from the source class to the segment before the optional joint
  click({ 60, 140 });
  click({ 280, 144 });
  ImGui::GetIO().AddKeyEvent(ImGuiKey_Delete, true);
  draw();
  const auto uml = controller.getUML();
  REQUIRE(uml.getClass(a));
  REQUIRE(uml.getClass(b));
  const auto &relations = uml.getClass(a)->get().getRelations();
  REQUIRE(relations.size() == 1);
  CHECK(relations.front().getDestination() == a);
}

TEST_CASE_METHOD(DiagramFrame, "A self-relation accepts a joint on its return segment and restores its loop after deletion") {
  const size_t id = controller.addClass("Loop").value();
  REQUIRE(controller.changeClassPos(id, { 0, 6 }));
  REQUIRE(controller.addRelation(id, id, model::RelationType::DEPENDENCY));
  draw();
  click({ 160, 64 });
  click({ 160, 64 });
  REQUIRE(controller.getUML().getClass(id).value().getRelations().front().getJoints() == std::vector<glm::ivec2>{ { 10, 4 } });

  ImGui::GetIO().AddKeyEvent(ImGuiKey_Delete, true);
  draw();
  ImGui::GetIO().AddKeyEvent(ImGuiKey_Delete, false);
  draw();
  CHECK(controller.getUML().getClass(id).value().getRelations().front().getJoints().empty());
  click({ 240, 96 });
  click({ 240, 96 });
  CHECK(controller.getUML().getClass(id).value().getRelations().front().getJoints() == std::vector<glm::ivec2>{ { 15, 6 } });
}

TEST_CASE_METHOD(DiagramFrame, "Delete removes the selected class and its relations only when no declaration is selected") {
  const size_t a = controller.addClass("Source").value();
  const size_t b = controller.addClass("Target").value();
  REQUIRE(controller.changeClassPos(b, { 24, 0 }));
  REQUIRE(controller.addAttribute(a, "x"));
  REQUIRE(controller.addMethod(a, "move"));
  REQUIRE(controller.addRelation(b, a, model::RelationType::GENERALIZATION));
  draw();
  auto &io = ImGui::GetIO();
  io.AddKeyEvent(ImGuiKey_Delete, true);
  draw();
  io.AddKeyEvent(ImGuiKey_Delete, false);
  draw();
  REQUIRE(controller.getUML().getClasses().size() == 2);

  // The first click on a declaration selects the class alone
  click({ 60, 48 });
  io.AddKeyEvent(ImGuiKey_Delete, true);
  draw();
  const auto uml = controller.getUML();
  CHECK_FALSE(uml.getClass(a));
  REQUIRE(uml.getClass(b));
  CHECK(uml.getClass(b)->get().getRelations().empty());
}

TEST_CASE_METHOD(DiagramFrame, "Delete follows declarations in display order before removing an empty class") {
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.addAttribute(id, "x"));
  REQUIRE(controller.addAttribute(id, "y"));
  REQUIRE(controller.addMethod(id, "move"));
  REQUIRE(controller.addMethod(id, "move"));
  REQUIRE(controller.addParameter(id, 1, "offset"));
  draw();

  auto &io               = ImGui::GetIO();
  const auto pressDelete = [&]() {
    io.AddKeyEvent(ImGuiKey_Delete, true);
    draw();
    io.AddKeyEvent(ImGuiKey_Delete, false);
    draw();
  };

  // The next attribute moves up and inherits the highlight
  click({ 60, 16 });
  click({ 90, 48 });
  REQUIRE(highlighted(36));
  pressDelete();
  CHECK(highlighted(36));
  auto value = controller.getUML().getClass(id);
  REQUIRE(value);
  REQUIRE(value->getAttributes().size() == 1);
  CHECK(value->getAttributes()[0].getName() == "y");
  REQUIRE(value->getMethods().size() == 2);

  // Crossing the separator must not remove the newly selected overload
  pressDelete();
  REQUIRE(highlighted(68));
  pressDelete();
  REQUIRE(highlighted(68));
  value = controller.getUML().getClass(id);
  REQUIRE(value);
  REQUIRE(value->getMethods().size() == 1);
  REQUIRE(value->getMethods()[0].getParamList().size() == 1);
  CHECK(value->getMethods()[0].getParamList()[0].getName() == "offset");
  CHECK(value->getAttributes().empty());

  // Holding Delete on the final member leaves the empty class selected
  io.AddKeyEvent(ImGuiKey_Delete, true);
  draw();
  io.DeltaTime = 0.5f;
  CHECK_FALSE(highlighted(68));
  io.AddKeyEvent(ImGuiKey_Delete, false);
  draw();
  value = controller.getUML().getClass(id);
  REQUIRE(value);
  CHECK(value->getMethods().empty());
  pressDelete();
  CHECK_FALSE(controller.getUML().getClass(id));
}

TEST_CASE_METHOD(DiagramFrame, "Double clicking an overload highlights and edits only that method") {
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.addMethod(id, "move"));
  REQUIRE(controller.addMethod(id, "move"));
  REQUIRE(controller.addParameter(id, 1, "x"));
  draw();

  // The second row occupies pixels 92 to 116 at the default zoom
  const int initial = ImGui::GetDrawData()->CmdListsCount;
  click({ 60, 103 });
  CHECK_FALSE(highlighted(92));
  CHECK(ImGui::GetDrawData()->CmdListsCount == initial);
  click({ 60, 103 });
  REQUIRE(highlighted(92));
  REQUIRE_FALSE(controller.changedFromLastGet());

  SECTION("Typing immediately appends to the selected overload name") {
    ImGui::GetIO().AddInputCharactersUTF8("By");
    draw();
    CHECK(controller.getUML().getClass(id)->getMethods()[1].getName() == "moveBy");
  }
  SECTION("Each field updates the controller") {
    const auto fields = controls(ImGuiCol_FrameBg);
    REQUIRE(fields.size() == 7);
    CHECK(fields[2].x < fields[3].x);
    CHECK(fields[2].y == fields[3].y);

    // The checkbox label ends at the same right edge as the square add button
    const auto buttons = controls(ImGuiCol_Button);
    REQUIRE(buttons.size() == 3);
    const float label_width = ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize("Static method").x;
    CHECK(fields[3].x + label_width == Catch::Approx(buttons[1].x).margin(1));

    // Both ends of the parameter row have equal padding and the checkbox sits below the center of Const
    const float padding     = ImGui::GetStyle().CellPadding.x;
    const float square      = ImGui::GetFrameHeight();
    const float const_width = std::max(square, ImGui::CalcTextSize("Const").x);
    CHECK(fields[4].x - fields[0].x == Catch::Approx(padding).margin(1));
    CHECK(buttons[1].x - buttons[2].x == Catch::Approx(padding).margin(1));
    CHECK(buttons[2].x - fields[6].x == Catch::Approx((const_width + square) / 2 + 2 * padding + 1).margin(1));
    CHECK(fields[4].y == fields[5].y);
    CHECK(fields[5].y == fields[6].y);
    CHECK(fields[6].y == buttons[2].y);

    replace(fields[0], "translate");
    replace(fields[1], "Point");
    click(fields[3]);
    replace(fields[4], "offset");
    replace(fields[5], "std::vector<float>");
    click(fields[6]);

    const auto value = controller.getUML().getClass(id);
    REQUIRE(value);
    const auto &methods = value->getMethods();
    REQUIRE(methods.size() == 2);
    CHECK(methods[0].getName() == "move");
    CHECK(methods[0].getReturnType().empty());
    CHECK_FALSE(methods[0].isStatic());
    CHECK(methods[1].getName() == "translate");
    CHECK(methods[1].getReturnType() == "Point");
    CHECK(methods[1].isStatic());
    const auto &parameters = methods[1].getParamList();
    REQUIRE(parameters.size() == 1);
    CHECK(parameters[0].getName() == "offset");
    CHECK(parameters[0].getType() == "std::vector<float>");
    CHECK(parameters[0].isConst());
  }
  SECTION("Protection stays unspecified until a level is selected") {
    const auto fields = controls(ImGuiCol_FrameBg);
    REQUIRE(fields.size() == 7);
    click(fields[2]);
    draw();
    CHECK_FALSE(controller.getUML().getClass(id)->getMethods()[1].getProtection());

    // Click the second entry in the open protection menu
    const auto menu = controls(ImGuiCol_PopupBg);
    REQUIRE_FALSE(menu.empty());
    click({ menu.front().x + 10, menu.front().y + ImGui::GetStyle().WindowPadding.y + ImGui::GetTextLineHeightWithSpacing() });
    const auto value = controller.getUML().getClass(id);
    REQUIRE(value);
    CHECK_FALSE(value->getMethods()[0].getProtection());
    CHECK(value->getMethods()[1].getProtection() == model::MemberProtection::PUBLIC);
    CHECK_FALSE(value->getMethods()[1].isStatic());
    CHECK(highlighted(92));
  }
  SECTION("The add button appends unique parameters and each minus removes its own row") {
    // The combo arrow precedes the add and remove buttons
    auto buttons = controls(ImGuiCol_Button);
    REQUIRE(buttons.size() == 3);
    click(buttons[1]);
    click(buttons[1]);
    const auto added = controller.getUML().getClass(id)->getMethods()[1].getParamList();
    REQUIRE(added.size() == 3);
    CHECK(added[0].getName() == "x");
    CHECK(added[1].getName() == "param");
    CHECK(added[2].getName() == "param2");

    // Let the popup grow to fit the new rows and clear the button hover
    ImGui::GetIO().AddMousePosEvent(60, 103);
    draw();
    draw();
    buttons = controls(ImGuiCol_Button);
    REQUIRE(buttons.size() == 5);
    click(buttons[3]);
    const auto value = controller.getUML().getClass(id);
    REQUIRE(value);
    CHECK(value->getMethods()[0].getParamList().empty());
    const auto &remaining = value->getMethods()[1].getParamList();
    REQUIRE(remaining.size() == 2);
    CHECK(remaining[0].getName() == "x");
    CHECK(remaining[1].getName() == "param2");
    CHECK(highlighted(92));
  }
  SECTION("Plain arrows leave the selected method in place while settings are open") {
    ImGui::GetIO().AddKeyEvent(ImGuiKey_UpArrow, true);
    CHECK(highlighted(92));
    CHECK_FALSE(controller.changedFromLastGet());
  }
  SECTION("Ctrl and arrows leave the method in place while settings are open") {
    auto &io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl, true);
    io.AddKeyEvent(ImGuiKey_UpArrow, true);
    CHECK(highlighted(92));
    CHECK_FALSE(controller.changedFromLastGet());
    CHECK(controller.getUML().getClass(id)->getMethods()[1].getParamList().size() == 1);
  }
  SECTION("Delete leaves the method intact while settings are open") {
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Delete, true);
    CHECK(highlighted(92));
    CHECK(controller.getUML().getClass(id)->getMethods().size() == 2);
  }
  SECTION("Escape closes settings before clearing the row") {
    auto &io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiKey_Escape, true);
    draw();
    io.AddKeyEvent(ImGuiKey_Escape, false);
    CHECK(highlighted(92));
    CHECK(ImGui::GetDrawData()->CmdListsCount == initial);
    io.AddKeyEvent(ImGuiKey_Escape, true);
    CHECK_FALSE(highlighted(92));
  }
  SECTION("Clicking a visible row outside the popup transfers the selection") {
    click({ 60, 80 });
    CHECK(highlighted(68));
    CHECK(ImGui::GetDrawData()->CmdListsCount == initial);
  }
  SECTION("Removing the class dismisses its editor") {
    REQUIRE(controller.removeClass(id));
    draw();
    draw();
    CHECK(ImGui::GetDrawData()->CmdListsCount == initial);
    const auto next = controller.addClass("Next").value();
    REQUIRE(controller.addAttribute(next, "x"));
    draw();
    click({ 60, 48 });
    CHECK_FALSE(highlighted(36));
    click({ 90, 48 });
    CHECK(highlighted(36));
  }
  SECTION("Removing the selected method closes the editor") {
    REQUIRE(controller.removeMethod(id, 1));
    CHECK_FALSE(highlighted(92));
  }
  SECTION("Dismissing the editor releases the class for dragging") {
    click({ 750, 550 });
    CHECK_FALSE(highlighted(92));
    auto &io = ImGui::GetIO();
    io.AddMousePosEvent(40, 20);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    draw();
    io.AddMousePosEvent(72, 36);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK(controller.getUML().getClass(id)->getPos() == glm::ivec2(2, 1));
  }
}

TEST_CASE_METHOD(DiagramFrame, "Double clicking an attribute highlights and edits only that row") {
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.addAttribute(id, "x"));
  REQUIRE(controller.addAttribute(id, "y"));
  REQUIRE(controller.addMethod(id, "move"));
  draw();
  const int initial = ImGui::GetDrawData()->CmdListsCount;

  // The second attribute occupies pixels 60 to 84
  click({ 60, 69 });
  CHECK_FALSE(highlighted(60));
  CHECK(ImGui::GetDrawData()->CmdListsCount == initial);
  click({ 60, 69 });
  REQUIRE(highlighted(60));
  REQUIRE_FALSE(controller.changedFromLastGet());
  const auto fields = controls(ImGuiCol_FrameBg);
  REQUIRE(fields.size() == 3);

  SECTION("Typing appends to the name and the caret can still move") {
    auto &io = ImGui::GetIO();
    io.AddInputCharactersUTF8("Pos");
    draw();
    CHECK(controller.getUML().getClass(id)->getAttributes()[1].getName() == "yPos");
    io.AddKeyEvent(ImGuiKey_Home, true);
    draw();
    io.AddKeyEvent(ImGuiKey_Home, false);
    io.AddInputCharactersUTF8("_");
    draw();
    CHECK(controller.getUML().getClass(id)->getAttributes()[1].getName() == "_yPos");
  }
  SECTION("Name, type and protection are applied through the controller") {
    replace(fields[0], "height");
    replace(fields[1], "float");
    click(fields[2]);
    draw();

    // Select Protected from the third row of the menu
    const auto menu = controls(ImGuiCol_PopupBg);
    REQUIRE_FALSE(menu.empty());
    click({ menu.front().x + 10, menu.front().y + ImGui::GetStyle().WindowPadding.y + 2 * ImGui::GetTextLineHeightWithSpacing() });
    const auto value = controller.getUML().getClass(id);
    REQUIRE(value);
    const auto &attributes = value->getAttributes();
    REQUIRE(attributes.size() == 2);
    CHECK(attributes[0].getName() == "x");
    CHECK(attributes[0].getType().empty());
    CHECK(attributes[0].getProtection() == model::MemberProtection::PRIVATE);
    CHECK(attributes[1].getName() == "height");
    CHECK(attributes[1].getType() == "float");
    CHECK(attributes[1].getProtection() == model::MemberProtection::PROTECTED);
    CHECK(value->getMethods()[0].getName() == "move");
    CHECK(value->getPos() == glm::ivec2(0));
    CHECK(value->getDimensions() == glm::ivec2(0));
  }
  SECTION("Delete edits the text field without removing the attribute") {
    replace(fields[1], "int");
    auto &io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiKey_Home, true);
    draw();
    io.AddKeyEvent(ImGuiKey_Home, false);
    io.AddKeyEvent(ImGuiKey_Delete, true);
    CHECK(highlighted(60));
    const auto value = controller.getUML().getClass(id);
    REQUIRE(value);
    REQUIRE(value->getAttributes().size() == 2);
    CHECK(value->getAttributes()[1].getType() == "nt");
  }
  SECTION("A duplicate name can be corrected in the same editor") {
    replace(fields[0], "x");
    CHECK(controller.getUML().getClass(id)->getAttributes()[1].getName() == "y");
    ImGui::GetIO().AddInputCharactersUTF8("2");
    draw();
    CHECK(controller.getUML().getClass(id)->getAttributes()[1].getName() == "x2");
  }
  SECTION("Removing the selected attribute dismisses the editor") {
    REQUIRE(controller.removeAttribute(id, 1));
    draw();
    draw();
    CHECK(ImGui::GetDrawData()->CmdListsCount == initial);
  }
}

TEST_CASE_METHOD(DiagramFrame, "Member selection respects zoom and overlapping classes near the viewport edge") {
  ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  const size_t bottom = controller.addClass("Bottom").value();
  const size_t top    = controller.addClass("Top").value();
  for (const size_t id : { bottom, top }) {
    REQUIRE(controller.changeClassPos(id, { 18, 11 }));
    REQUIRE(controller.addMethod(id, "move"));
  }
  REQUIRE(controller.addAttribute(top, "x"));
  REQUIRE(controller.addAttribute(top, "y"));
  diagram.onViewUpdate({}, { 25, 18.75f });
  draw();
  const int initial = ImGui::GetDrawData()->CmdListsCount;

  // At double zoom the second attribute covers the method of the lower class
  click({ 650, 510 });
  click({ 650, 510 });
  draw();
  REQUIRE(ImGui::GetDrawData()->CmdListsCount == initial + 1);
  CHECK(controls(ImGuiCol_FrameBg).size() == 3);
  click({ 30, 30 });
  draw();
  CHECK(ImGui::GetDrawData()->CmdListsCount == initial);

  // The upper class has one method, occupying pixels 536 to 584
  click({ 650, 558 });
  click({ 650, 558 });
  draw();
  REQUIRE(ImGui::GetDrawData()->CmdListsCount == initial + 1);
  const auto &popup = ImGui::GetDrawData()->CmdLists.back()->VtxBuffer;
  // The border extends half its thickness plus half a pixel of antialiasing beyond the popup
  const float fringe = (ImGui::GetStyle().PopupBorderSize + 1) / 2;
  const float right  = ImGui::GetIO().DisplaySize.x;
  CHECK(std::ranges::all_of(popup, [&](const ImDrawVert &p_vertex) { return p_vertex.pos.y <= 536 + fringe && p_vertex.pos.x <= right + fringe; }));

  // Escape returns the edge to the resize handler
  auto &io = ImGui::GetIO();
  io.AddKeyEvent(ImGuiKey_Escape, true);
  draw();
  io.AddKeyEvent(ImGuiKey_Escape, false);
  io.AddMousePosEvent(576, 500);
  draw();
  CHECK(ImGui::GetDrawData()->CmdListsCount == initial);
  CHECK(ImGui::GetMouseCursor() == ImGuiMouseCursor_ResizeEW);
  CHECK(highlighted(536, 48));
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

TEST_CASE_METHOD(DiagramFrame, "Ctrl plus and minus zoom the focused diagram in wheel-sized steps") {
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.changeClassPos(id, { 6, 6 }));
  REQUIRE(controller.changeClassDimensions(id, { 12, 6 }));
  auto &io           = ImGui::GetIO();
  const bool hovered = GENERATE(true, false);
  if (hovered) {
    io.AddMousePosEvent(96, 96);
  }
  draw();

  const auto press = [&](ImGuiKey p_key) {
    io.AddKeyEvent(p_key, true);
    draw();
    io.AddKeyEvent(p_key, false);
    return bounds();
  };
  const auto plus  = GENERATE(ImGuiKey_Equal, ImGuiKey_KeypadAdd);
  const auto minus = plus == ImGuiKey_Equal ? ImGuiKey_Minus : ImGuiKey_KeypadSubtract;
  CHECK(press(plus).z == 288);
  CHECK(press(minus).z == 288);

  // The main keyboard may require Shift to type plus
  io.AddKeyEvent(ImGuiMod_Ctrl, true);
  io.AddKeyEvent(ImGuiMod_Shift, plus == ImGuiKey_Equal && GENERATE(false, true));
  const auto zoomed = press(plus);
  CHECK(zoomed.z - zoomed.x == Catch::Approx(192 * 1.15f));
  CHECK(zoomed.x == Catch::Approx(hovered ? 96.0f : 400 + (96 - 400) * 1.15f));
  CHECK(zoomed.y == Catch::Approx(hovered ? 96.0f : 300 + (96 - 300) * 1.15f));

  io.AddKeyEvent(ImGuiMod_Shift, false);
  const auto restored = press(minus);
  CHECK(restored.x == Catch::Approx(96));
  CHECK(restored.z == Catch::Approx(288));
  CHECK_FALSE(controller.changedFromLastGet());
}

TEST_CASE_METHOD(DiagramFrame, "Keyboard zoom leaves the diagram still while editing text") {
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.addAttribute(id, "x"));
  const auto initial = bounds();
  const float y      = GENERATE(16.0f, 48.0f);
  click({ 60, y });
  click({ 60, y });
  draw();

  auto &io = ImGui::GetIO();
  REQUIRE(io.WantTextInput);
  io.AddKeyEvent(ImGuiMod_Ctrl, true);
  io.AddKeyEvent(ImGuiKey_Minus, true);
  CHECK(bounds().z == initial.z);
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

TEST_CASE_METHOD(DiagramFrame, "Class alignment uses five percent of each reference dimension before grid rounding") {
  const size_t moving = controller.addClass("Moving").value();
  const size_t below  = controller.addClass("Below").value();
  const size_t right  = controller.addClass("Right").value();
  REQUIRE(controller.changeClassDimensions(moving, { 8, 6 }));
  REQUIRE(controller.changeClassPos(below, { 6, 23 }));
  REQUIRE(controller.changeClassDimensions(below, { 20, 8 }));
  REQUIRE(controller.changeClassPos(right, { 31, 8 }));
  REQUIRE(controller.changeClassDimensions(right, { 10, 20 }));

  ImGuiIO &io = ImGui::GetIO();
  io.AddMousePosEvent(16, 16);
  draw();
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
  draw();

  // The center of Below and the top edge of Right are each one unit away
  io.AddMousePosEvent(14 * 16, 10 * 16);
  const auto snapped = bounds();
  CHECK(snapped.x == 12 * 16);
  CHECK(snapped.y == 8 * 16);
  CHECK_FALSE(controller.changedFromLastGet());

  // Each guide reaches both outer edges and crosses the gap between classes
  const auto &guides = ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->VtxBuffer;
  const auto reaches = [&](int p_x, int p_y) {
    return std::ranges::any_of(
        guides, [&](const ImDrawVert &p_vertex) { return std::abs(p_vertex.pos.x - p_x * 16) < 3 && std::abs(p_vertex.pos.y - p_y * 16) < 3; });
  };
  CHECK(reaches(16, 8));
  CHECK(reaches(16, 15));
  CHECK(reaches(16, 31));
  CHECK(reaches(12, 8));
  CHECK(reaches(26, 8));
  CHECK(reaches(41, 8));

  SECTION("Holding Shift bypasses both alignments without moving the mouse") {
    io.AddKeyEvent(ImGuiMod_Shift, true);
    const auto free = bounds();
    CHECK(free.x == 13 * 16);
    CHECK(free.y == 9 * 16);
    CHECK(ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->VtxBuffer.empty());
    CHECK_FALSE(controller.changedFromLastGet());

    SECTION("Dropping with Shift commits the unaligned position") {
      io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
      draw();
      CHECK(controller.getUML().getClass(moving)->getPos() == glm::ivec2(13, 9));
    }
    SECTION("Releasing Shift restores alignment and guides during the same drag") {
      io.AddKeyEvent(ImGuiMod_Shift, false);
      const auto restored = bounds();
      CHECK(restored.x == snapped.x);
      CHECK(restored.y == snapped.y);
      CHECK_FALSE(ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->VtxBuffer.empty());
    }
  }
  SECTION("One pixel beyond the threshold returns to normal grid snapping") {
    io.AddMousePosEvent(14 * 16 + 1, 10 * 16 + 1);
    const auto outside = bounds();
    CHECK(outside.x == 13 * 16);
    CHECK(outside.y == 9 * 16);
    CHECK(ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->VtxBuffer.empty());
  }
  SECTION("Dropping commits both alignments and removes the guides") {
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK(controller.getUML().getClass(moving)->getPos() == glm::ivec2(12, 8));
    CHECK(ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->VtxBuffer.empty());
  }
}

TEST_CASE_METHOD(DiagramFrame, "Center snapping rounds the class but keeps the guide on the reference center") {
  const size_t moving    = controller.addClass("Moving").value();
  const size_t reference = controller.addClass("Reference").value();
  REQUIRE(controller.changeClassPos(reference, { 6, 23 }));
  REQUIRE(controller.changeClassDimensions(reference, { 20, 8 }));

  // At half zoom the moving class is automatically sized to 13 units
  diagram.onViewUpdate({}, { 100, 75 });
  ImGuiIO &io = ImGui::GetIO();
  io.AddMousePosEvent(8, 8);
  draw();
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
  draw();
  io.AddMousePosEvent(10 * 8, 6 * 8);
  CHECK(bounds().x == 10 * 8);
  const auto &guide = ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->VtxBuffer;
  REQUIRE_FALSE(guide.empty());
  CHECK(std::ranges::all_of(guide, [](const ImDrawVert &p_vertex) { return std::abs(p_vertex.pos.x - 16 * 8) < 3; }));
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
  draw();
  CHECK(controller.getUML().getClass(moving)->getPos() == glm::ivec2(10, 5));
}

TEST_CASE_METHOD(DiagramFrame, "Only a drag snaps to the closest eligible class edge") {
  const size_t moving = controller.addClass("Moving").value();
  REQUIRE(controller.changeClassPos(moving, { 9, 1 }));
  const size_t first  = controller.addClass("First").value();
  const size_t second = controller.addClass("Second").value();
  REQUIRE(controller.changeClassPos(first, { 8, 14 }));
  REQUIRE(controller.changeClassPos(second, { 11, 24 }));
  REQUIRE(controller.changeClassDimensions(first, { 40, 6 }));
  REQUIRE(controller.changeClassDimensions(second, { 40, 6 }));

  ImGuiIO &io = ImGui::GetIO();
  io.AddMousePosEvent(10 * 16, 2 * 16);
  draw();
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
  draw();
  SECTION("Clicking inside the snap range leaves the class in place") {
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK(controller.getUML().getClass(moving)->getPos() == glm::ivec2(9, 1));
  }
  SECTION("Both edges are within two units of 9.75 and the second is closer") {
    io.AddMousePosEvent(10.75f * 16, 5 * 16);
    CHECK(bounds().x == 11 * 16);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK(controller.getUML().getClass(moving)->getPos() == glm::ivec2(11, 4));
  }
}

/**
 * @brief Place a single class with all eight resize handles visible
 */
static void addResizeBox(controller::Controller &p_controller, view::ClassDiagramView &) {
  const size_t id = p_controller.addClass("Box").value();
  REQUIRE(p_controller.changeClassPos(id, { 4, 4 }));
  REQUIRE(p_controller.changeClassDimensions(id, { 12, 8 }));
}

TEST_CASE_METHOD(DiagramFrame, "A selected class shows four side bars and four corner dots without changing the model") {
  addResizeBox(controller, diagram);
  const size_t other = controller.addClass("Other").value();
  REQUIRE(controller.changeClassPos(other, { 22, 4 }));
  REQUIRE(controller.addAttribute(other, "x"));
  REQUIRE(controller.addMethod(other, "move"));

  // Measure the white handle geometry around each expected center
  const auto handle = [](const ImDrawList &p_draw, float p_x, float p_y) {
    ImVec2 extent;
    for (const auto &vertex : p_draw.VtxBuffer) {
      const float dx = std::abs(vertex.pos.x - p_x);
      const float dy = std::abs(vertex.pos.y - p_y);
      if (vertex.col == IM_COL32_WHITE && dx < 16 && dy < 16) {
        extent.x = std::max(extent.x, dx);
        extent.y = std::max(extent.y, dy);
      }
    }
    return extent;
  };
  CHECK(handle(draw(), 64, 64).x == 0);
  click({ 100, 80 });
  CHECK_FALSE(controller.changedFromLastGet());
  const auto &selected = draw();
  for (float x : { 64, 256 }) {
    const auto side = handle(selected, x, 128);
    CHECK(side.y > side.x);
    for (float y : { 64, 192 }) {
      const auto dot = handle(selected, x, y);
      CHECK(dot.x > 0);
      CHECK(dot.x == Catch::Approx(dot.y).margin(1));
    }
  }
  for (float y : { 64, 192 }) {
    const auto side = handle(selected, 160, y);
    CHECK(side.x > side.y);
  }
  SECTION("Both add buttons preserve the handles without starting a drag") {
    const float y = GENERATE(96.0f, 128.0f);
    auto &io      = ImGui::GetIO();
    io.AddMousePosEvent(240, y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    CHECK(handle(draw(), 64, 64).x > 0);
    io.AddMousePosEvent(300, 240);
    CHECK(handle(draw(), 64, 64).x > 0);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    CHECK(handle(draw(), 64, 64).x > 0);
    CHECK_FALSE(controller.changedFromLastGet());
  }
  SECTION("The corner follows both the resize preview and the committed box") {
    auto &io = ImGui::GetIO();
    io.AddMousePosEvent(256, 192);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    draw();
    io.AddMousePosEvent(288, 224);
    CHECK(handle(draw(), 288, 224).x > 0);
    CHECK_FALSE(controller.changedFromLastGet());
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    CHECK(handle(draw(), 288, 224).x > 0);
    CHECK(controller.changedFromLastGet());
    CHECK(handle(draw(), 288, 224).x > 0);
  }
  SECTION("Clicking empty space clears the selection") {
    click({ 700, 500 });
    CHECK(handle(draw(), 64, 64).x == 0);
  }
  SECTION("Escape clears the selection") {
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape, true);
    CHECK(handle(draw(), 64, 64).x == 0);
  }
  SECTION("Selecting another class moves the handles and opening an editor hides them") {
    const float y = GENERATE(109.0f, 143.0f);
    click({ 400, y });
    const auto &next = draw();
    CHECK(handle(next, 64, 64).x == 0);
    CHECK(handle(next, 352, 64).x > 0);
    click({ 400, y });
    CHECK(handle(draw(), 352, 64).x == 0);
    CHECK(ImGui::GetDrawData()->CmdListsCount > 1);
  }
}

TEST_CASE_METHOD(DiagramFrame, "The GUI draws the diagonal cursor on each corner and throughout resizing") {
  view::GUI gui(addResizeBox);
  ImGuiIO &io = ImGui::GetIO();
  auto frame  = [&](int p_x, int p_y) {
    io.AddMousePosEvent(p_x * 16, p_y * 16);
    ImGui::NewFrame();
    gui.draw();
    ImGui::Render();
    return ImGui::GetMouseCursor();
  };

  // Hover all four corners, then drag the bottom right corner away from its original bounds
  frame(8, 8);
  CHECK(frame(4, 4) == ImGuiMouseCursor_ResizeNWSE);
  CHECK(io.MouseDrawCursor);
  CHECK(frame(16, 4) == ImGuiMouseCursor_ResizeNESW);
  CHECK(io.MouseDrawCursor);
  CHECK(frame(4, 12) == ImGuiMouseCursor_ResizeNESW);
  CHECK(frame(16, 12) == ImGuiMouseCursor_ResizeNWSE);
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
  frame(16, 12);
  CHECK(frame(20, 15) == ImGuiMouseCursor_ResizeNWSE);
  CHECK_FALSE(ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->VtxBuffer.empty());

  // Return control to the platform cursor when leaving the corner
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
  frame(20, 15);
  CHECK(frame(20, 8) == ImGuiMouseCursor_ResizeEW);
  CHECK_FALSE(io.MouseDrawCursor);
  CHECK(frame(8, 8) == ImGuiMouseCursor_Arrow);
  CHECK_FALSE(io.MouseDrawCursor);
}

TEST_CASE_METHOD(DiagramFrame, "Each class side and corner resizes only the grabbed edges") {
  const size_t id = controller.addClass("Box").value();
  ImGuiIO &io     = ImGui::GetIO();
  draw();
  for (int x : { -1, 0, 1 }) {
    for (int y : { -1, 0, 1 }) {
      if (x == 0 && y == 0) {
        continue;
      }
      CAPTURE(x, y);
      REQUIRE(controller.changeClassPos(id, { 6, 6 }));
      REQUIRE(controller.changeClassDimensions(id, { 12, 10 }));

      // Grab three pixels inside the border and move diagonally by two units
      const int mouse_x = 12 * 16 + x * (6 * 16 - 3);
      const int mouse_y = 11 * 16 + y * (5 * 16 - 3);
      io.AddMousePosEvent(mouse_x, mouse_y);
      draw();
      io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
      draw();
      io.AddMousePosEvent(mouse_x + 32, mouse_y + 32);
      const auto preview = bounds();
      CHECK(preview.x == (x < 0 ? 8 : 6) * 16);
      CHECK(preview.y == (y < 0 ? 8 : 6) * 16);
      CHECK(preview.z == (x > 0 ? 20 : 18) * 16);
      CHECK(preview.w == (y > 0 ? 18 : 16) * 16);
      CHECK_FALSE(controller.changedFromLastGet());
      CHECK(controller.getUML().getClass(id)->getDimensions() == glm::ivec2(12, 10));

      io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
      draw();
      const auto value = controller.getUML().getClass(id);
      REQUIRE(value);
      CHECK(value->getPos() == glm::ivec2(x < 0 ? 8 : 6, y < 0 ? 8 : 6));
      CHECK(value->getDimensions() == glm::ivec2(12 + 2 * x, 10 + 2 * y));
    }
  }
}

TEST_CASE_METHOD(DiagramFrame, "Resizing an automatic class snaps only its moving edge and preserves automatic height") {
  const size_t moving    = controller.addClass("Box").value();
  const size_t reference = controller.addClass("Reference").value();
  REQUIRE(controller.changeClassPos(moving, { 2, 2 }));
  REQUIRE(controller.changeClassPos(reference, { 20, 9 }));
  REQUIRE(controller.changeClassDimensions(reference, { 20, 20 }));

  // The right edge is one unit from the reference at half zoom
  diagram.onViewUpdate({}, { 100, 75 });
  ImGuiIO &io = ImGui::GetIO();
  io.AddMousePosEvent(15 * 8, 5 * 8);
  draw();
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
  draw();
  io.AddMousePosEvent(19 * 8, 7 * 8);
  const auto snapped = bounds();
  CHECK(snapped.z == 20 * 8);
  CHECK(snapped.w == 8 * 8);
  const auto &guide = ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->VtxBuffer;
  REQUIRE_FALSE(guide.empty());
  CHECK(std::ranges::all_of(guide, [](const ImDrawVert &p_vertex) { return std::abs(p_vertex.pos.x - 20 * 8) < 3; }));

  SECTION("Release commits the aligned width") {
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK(controller.getUML().getClass(moving)->getDimensions() == glm::ivec2(18, 0));
  }
  SECTION("Shift bypasses the guide and the snap") {
    io.AddKeyEvent(ImGuiMod_Shift, true);
    CHECK(bounds().z == 19 * 8);
    CHECK(ImGui::GetForegroundDrawList(ImGui::GetMainViewport())->VtxBuffer.empty());
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK(controller.getUML().getClass(moving)->getDimensions() == glm::ivec2(17, 0));
  }
  SECTION("Escape restores automatic width") {
    io.AddKeyEvent(ImGuiKey_Escape, true);
    CHECK(bounds().z == 15 * 8);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    draw();
    CHECK(controller.getUML().getClass(moving)->getDimensions() == glm::ivec2(0, 0));
  }
}

TEST_CASE_METHOD(DiagramFrame, "A center alignment adjusts the grabbed side while the opposite edge stays fixed") {
  const size_t moving    = controller.addClass("Box").value();
  const size_t reference = controller.addClass("Reference").value();
  REQUIRE(controller.changeClassPos(moving, { 10, 4 }));
  REQUIRE(controller.changeClassDimensions(moving, { 12, 8 }));
  REQUIRE(controller.changeClassPos(reference, { 4, 21 }));
  REQUIRE(controller.changeClassDimensions(reference, { 20, 8 }));

  ImGuiIO &io = ImGui::GetIO();
  io.AddMousePosEvent(10 * 16, 8 * 16);
  draw();
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
  draw();
  io.AddMousePosEvent(5 * 16, 8 * 16);
  const auto preview = bounds();
  CHECK(preview.x == 6 * 16);
  CHECK(preview.z == 22 * 16);
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
  draw();
  CHECK(controller.getUML().getClass(moving)->getPos() == glm::ivec2(6, 4));
  CHECK(controller.getUML().getClass(moving)->getDimensions() == glm::ivec2(16, 8));
}

TEST_CASE_METHOD(DiagramFrame, "Resizing past the opposite corner leaves room for every declaration") {
  const size_t id = controller.addClass("Point").value();
  REQUIRE(controller.changeClassPos(id, { 2, 2 }));
  REQUIRE(controller.changeClassDimensions(id, { 20, 16 }));
  REQUIRE(controller.addAttribute(id, "x"));
  REQUIRE(controller.addAttribute(id, "y"));
  REQUIRE(controller.addMethod(id, "translatePoint"));
  REQUIRE(controller.changeMethodProtection(id, 0, model::MemberProtection::PUBLIC));
  REQUIRE(controller.addMethod(id, "reset"));

  ImGuiIO &io = ImGui::GetIO();
  io.AddMousePosEvent(2 * 16, 2 * 16);
  draw();
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
  draw();
  io.AddMousePosEvent(24 * 16, 20 * 16);
  io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
  const auto box    = bounds();
  auto *font        = io.FontDefault;
  const float width = font->CalcTextSizeA(24, 1000, 0, "+ translatePoint()").x;
  CHECK(box.z - box.x == std::ceil((width + 16) / 16) * 16);
  CHECK(box.w - box.y == 9 * 16);
  CHECK(box.z == 22 * 16);
  CHECK(box.w == 18 * 16);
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
