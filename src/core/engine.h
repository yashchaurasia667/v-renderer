#pragma once

#include <deque>
#include <functional>

#include <SDL3/SDL.h>
#include <vma/vk_mem_alloc.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>

typedef uint32_t u32;
typedef int32_t i32;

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

struct AllocatedImage {
  VkImage image{};
  VkImageView imageView{};
  VkFormat imageFormat{};
  VkExtent2D imageExtent{};
  VmaAllocation allocation{};
};

class Engine {
public:
  bool _isInitialized{false};

  void init(i32 windowWidth, i32 windowHeight);
  static Engine &get();

  ~Engine();

private:
  DeletionQueue _mainDeletionQueue;
  DeletionQueue _swapchainDeletionQueue;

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

  VmaAllocator _allocator{nullptr};
  VkDebugUtilsMessengerEXT _debugMessenger{nullptr};

  bool init_vulkan();
  bool init_swapchain();

  bool create_swapchain(u32 width, u32 height);
};
