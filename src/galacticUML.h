#pragma once

#include "view/gui.h"

#include <utils/defaultRenderer.h>

#include <memory>

/**
 * @brief Own the GalacticUML window and its Vulkan rendering environment
 */
class GalacticUML {
public:
  GalacticUML() = default;

  /**
   * @brief Start the viewer with a prepared diagram
   */
  explicit GalacticUML(void (&p_initialize)(controller::Controller &, view::ClassDiagramView &))
      : m_gui(p_initialize) {}

  // The renderer keeps a callback bound to this instance
  GalacticUML(const GalacticUML &)            = delete;
  GalacticUML &operator=(const GalacticUML &) = delete;

  /**
   * @brief Create the window, rendering resources and ImGui context once
   */
  void init();

  /**
   * @brief Process events and render frames until the initialized window closes
   */
  void run();

private:
  /**
   * @brief Draw the next frame when the window is visible
   */
  void onUpdate();

  /**
   * @brief Rebuild the swap chain and its frame buffers after a resize
   */
  void onUpdateSize();

  /**
   * @brief Describe the application interface for the current ImGui frame
   */
  void onGUIUpdate();

  /**
   * @brief Finish pending GPU work and release ImGui before GLFW shuts down
   */
  void onClose();

  std::shared_ptr<framework::Vulkan> m_vulkan;
  std::shared_ptr<framework::Window> m_window;
  std::shared_ptr<framework::LogicalDevice> m_logical_device;
  std::shared_ptr<framework::CommandPool> m_command_pool;
  std::unique_ptr<framework::DefaultRenderer> m_renderer;

  // Ownership passes to the renderer during initialization
  std::unique_ptr<framework::CommandBuffer> m_command_buffer;
  std::unique_ptr<framework::SwapChain> m_swap_chain;
  std::unique_ptr<framework::RenderPass> m_render_pass;
  std::unique_ptr<framework::FrameBufferCollection> m_frame_buffer_collection;
  view::GUI m_gui;
};
