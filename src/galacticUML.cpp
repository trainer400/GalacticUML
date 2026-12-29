#include "galacticUML.h"

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

void GalacticUML::init() {
  if (m_window) {
    throw std::logic_error("GalacticUML can only be initialized once");
  }

  // GLFW supplies the instance extensions required by the window surface
  m_window                  = std::make_shared<framework::Window>(1280, 720, "GalacticUML", true);
  m_vulkan                  = std::make_shared<framework::Vulkan>("GalacticUML", "No Engine", std::vector<const char *>{});
  auto surface              = std::make_unique<framework::WindowSurface>(m_vulkan->getInstance(), m_window->getWindow());
  const VkSurfaceKHR handle = surface->getSurface();

  // Select the first physical device and create the graphics and presentation queues
  auto physical_device = std::make_unique<framework::PhysicalDevice>(m_vulkan->getInstance(), handle, 0);
  m_logical_device     = std::make_shared<framework::LogicalDevice>(std::move(physical_device), handle);
  m_command_pool       = std::make_shared<framework::CommandPool>(m_logical_device, handle);
  m_command_buffer     = std::make_unique<framework::CommandBuffer>(m_logical_device, m_command_pool->getCommandPool());

  // Keep the surface alive for the entire lifetime of the swap chain
  m_renderer = std::make_unique<framework::DefaultRenderer>();
  m_renderer->selectInstance(m_vulkan);
  m_renderer->selectSurface(std::move(surface));
  m_renderer->selectLogicalDevice(m_logical_device);

  // The 2D interface only needs a color attachment
  m_swap_chain              = std::make_unique<framework::SwapChain>(m_logical_device, m_window, handle, framework::SwapChainConfiguration{});
  m_render_pass             = std::make_unique<framework::RenderPass>(m_logical_device, m_swap_chain->getExtent(), m_swap_chain->getFormat());
  m_frame_buffer_collection = std::make_unique<framework::FrameBufferCollection>(
      m_logical_device, m_swap_chain->getImageViews(), m_swap_chain->getExtent(), m_render_pass->getDepthTestType(),
      m_render_pass->getDepthImageView(), m_render_pass->getRenderPass(), m_render_pass->getColorImageView());

  // The renderer manages these resources across frames and resizes
  m_renderer->selectSwapChain(std::move(m_swap_chain));
  m_renderer->selectRenderPass(std::move(m_render_pass));
  m_renderer->selectFrameBufferCollection(std::move(m_frame_buffer_collection));
  m_renderer->selectCommandBuffer(std::move(m_command_buffer));
  m_renderer->setupImGui(m_window->getWindow(), [this]() { onGUIUpdate(); });
  ImGui::GetIO().IniFilename = nullptr;
  view::GUI::applyDefaultStyle();
}

void GalacticUML::run() {
  if (!m_renderer) {
    throw std::logic_error("GalacticUML requires an initialized renderer");
  }

  // Window::run invokes the close callback only on a normal exit
  try {
    m_window->run([this]() { onUpdate(); }, [this]() { onUpdateSize(); }, [this]() { onClose(); });
  } catch (...) {
    onClose();
    throw;
  }
}

void GalacticUML::onUpdate() {
  // Suspend drawing while the window has no drawable area
  if (m_window->getWidth() == 0 || m_window->getHeight() == 0) {
    glfwWaitEvents();
    return;
  }

  const VkResult result = m_renderer->draw({ 0.012f, 0.016f, 0.024f, 1.0f });
  if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
    onUpdateSize();
  } else if (result != VK_SUCCESS) {
    throw std::runtime_error("Vulkan draw failed with result " + std::to_string(result));
  }
}

void GalacticUML::onUpdateSize() {
  if (m_window->getWidth() > 0 && m_window->getHeight() > 0) {
    m_renderer->manageResize(m_window);
  }
}

void GalacticUML::onGUIUpdate() { m_gui.draw(); }

void GalacticUML::onClose() {
  m_logical_device->waitIdle();
  m_renderer.reset();
}
