#pragma once

#include <core/types.h>

#include <deque>
#include <functional>

#include <SDL3/SDL.h>
#include <vma/vk_mem_alloc.h>
#include <vulkan/vulkan.h>

constexpr int FRAMES_IN_FLIGHT = 2;

class DeletionQueue {
public:
  void push_back(std::function<void()> fn) { deletors.push_back(fn); }
  void flush() {
    for (auto fn = deletors.rbegin(); fn != deletors.rend(); fn++)
      (*fn)();
    deletors.clear();
  }

private:
  std::deque<std::function<void()>> deletors;
};

struct FrameData {
  VkCommandPool commandPool;
  VkCommandBuffer commandBuffer;

  VkSemaphore swapchainSemaphore;
  // VkSemaphore _renderSemaphore;
  VkFence renderFence;
};

struct ImmediateSubmit {
  VkCommandPool commandPool;
  VkCommandBuffer commandBuffer;
  VkFence fence;
};

class Engine {
public:
  bool _isInitialized{false};

  static Engine &get();
  void init(i32 windowWidth, i32 windowHeight);

  void run();
  void draw(VkCommandBuffer cmd);
  GpuMeshBuffers upload_model(const std::vector<Vertex> &vertices, const std::vector<u32> &indices);
  void add_to_draw_queue(const ModelData *model);

  ~Engine();

private:
  DeletionQueue _mainDeletionQueue;
  DeletionQueue _swapchainDeletionQueue;

  bool quit{false};
  SDL_Window *_window{nullptr};
  VkExtent2D _windowExtent{};

  VkSurfaceKHR _surface{nullptr};
  VkInstance _instance{nullptr};

  VkPhysicalDevice _chosenGPU{nullptr};
  VkDevice _device{nullptr};
  VkQueue _graphicsQueue{nullptr};
  u32 _graphicsQueueFamily{0};

  VkSwapchainKHR _swapchain{nullptr};
  VkFormat _swapchainImageFormat{};
  VkExtent2D _swapchainExtent{};
  std::vector<VkImage> _swapchainImages;
  std::vector<VkImageView> _swapchainImageViews;

  AllocatedImage _drawImage{};
  FrameData _frames[FRAMES_IN_FLIGHT];
  u32 _frameCounter{0};
  std::vector<VkSemaphore> _renderSemaphores;

  AllocatedImage _depthImage{};

  VmaAllocator _allocator{nullptr};
  VkDebugUtilsMessengerEXT _debugMessenger{nullptr};

  VkPipelineLayout _graphicsPipelineLayout{};
  VkPipeline _graphicsPipeline{};

  ImmediateSubmit _immediate{};

  // temporary fix for drawing multiple models hopefully
  std::vector<const ModelData *> _drawQueue;

  bool init_vulkan();
  bool init_swapchain();
  bool init_commands();
  bool init_graphics_pipeline();

  void immediate_submit(std::function<void(VkCommandBuffer cmd)> &&function);
  bool create_swapchain(u32 width, u32 height);
  FrameData &get_current_frame();
};
