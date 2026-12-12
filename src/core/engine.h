#pragma once

#include <deque>
#include <functional>

#include <SDL3/SDL.h>
#include <vma/vk_mem_alloc.h>
#include <vulkan/vulkan.h>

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

class Engine {
public:
  bool _isInitialized{false};

  void init(u32 windowWidth, u32 windowHeight);
  static Engine &get();

  ~Engine();

private:
  SDL_Window *_window{nullptr};
  VkSurfaceKHR _surface{nullptr};
  VkInstance _instance{nullptr};

  VkPhysicalDevice _chosenGPU{nullptr};
  VkDevice _device{nullptr};
  VkQueue _graphicsQueue{nullptr};
  u32 _graphicsQueueFamily{0};

  VmaAllocator _allocator{nullptr};
  VkDebugUtilsMessengerEXT _debugMessenger{nullptr};

  bool init_vulkan();
};
