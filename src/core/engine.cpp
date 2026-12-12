#include "engine.h"

#include <cassert>

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <fmt/base.h>
#include <fmt/core.h>

#include <VkBootstrap.h>
#include <vma/vk_mem_alloc.h>
#include <vulkan/vulkan.h>

constexpr bool bUseValidationLayers = true;

Engine *loadedEngine = nullptr;
Engine &Engine::get() { return *loadedEngine; }

void Engine::init(u32 windowWidth, u32 windowHeight) {
  assert(loadedEngine == nullptr);
  loadedEngine = this;

  SDL_Init(SDL_INIT_VIDEO);
  _window = SDL_CreateWindow("V Render", windowWidth, windowHeight, SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN);
  assert(_window != nullptr);

  init_vulkan();

  _isInitialized = true;
}

bool Engine::init_vulkan() {
  // --- instance ---
  vkb::InstanceBuilder builder;
  if (bUseValidationLayers)
    builder.request_validation_layers();
  auto instance_ret = builder.set_engine_name("V Render")
                          .set_app_name("V Render")
                          .require_api_version(1, 3, 0)
                          .use_default_debug_messenger()
                          .build();
  if (!instance_ret) {
    fmt::print("Failed to build vkb intance: {}\n",
               instance_ret.error().message());
    return false;
  }
  vkb::Instance vkb_instance = instance_ret.value();
  _instance = vkb_instance.instance;
  _debugMessenger = vkb_instance.debug_messenger;
  SDL_Vulkan_CreateSurface(_window, _instance, nullptr, &_surface);

  // --- Physical device selection ---
  VkPhysicalDeviceVulkan13Features features13 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
      .synchronization2 = true,
      .dynamicRendering = true,
  };
  VkPhysicalDeviceVulkan12Features features12 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
      .descriptorIndexing = true,
      .bufferDeviceAddress = true,
  };

  vkb::PhysicalDeviceSelector selector(vkb_instance);
  auto selector_ret = selector.set_required_features_13(features13)
                          .set_required_features_12(features12)
                          .set_minimum_version(1, 3)
                          .prefer_gpu_device_type()
                          .require_present()
                          .set_surface(_surface)
                          .select();
  if (!selector_ret) {
    // no suitable devices
    if (selector_ret.error() == vkb::PhysicalDeviceError::no_suitable_device) {
      fmt::print("failed to find a suitable device\n");
    } else {
      fmt::print("vkb physical device selection failed for some reason: {}\n",
                 selector_ret.error().message());
    }
    return false;
  }
  vkb::PhysicalDevice physical_dev = selector_ret.value();

  // --- logical device ---
  vkb::DeviceBuilder device_builder{physical_dev};
  auto dev_ret = device_builder.build();
  if (!dev_ret) {
    fmt::print("Failed to build vkb logical device: {}\n",
               dev_ret.error().message());
    return false;
  }
  auto vkb_device = dev_ret.value();
  _chosenGPU = vkb_device.physical_device;
  _device = vkb_device.device;

  // --- queue ---
  _graphicsQueue = vkb_device.get_queue(vkb::QueueType::graphics).value();
  _graphicsQueueFamily =
      vkb_device.get_queue_index(vkb::QueueType::graphics).value();

  // --- vma ---
  VmaAllocatorCreateInfo alloc_create_info = {
      .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
      .physicalDevice = _chosenGPU,
      .device = _device,
      .instance = _instance,
      .vulkanApiVersion = VK_API_VERSION_1_3,
  };
  vmaCreateAllocator(&alloc_create_info, &_allocator);

  return true;
}
