#pragma once

#include <array>
#include <core/scene/scene.h>
#include <core/types.h>

#include <deque>
#include <functional>
#include <map>

#include <SDL3/SDL.h>
#include <vma/vk_mem_alloc.h>
#include <vulkan/vulkan.h>

constexpr int FRAMES_IN_FLIGHT = 2;

class DeletionQueue {
 public:
  void push_back(const std::function<void()> &fn) { deletors.push_back(fn); }
  void flush() {
    for (auto fn = deletors.rbegin(); fn != deletors.rend(); fn++) {
      (*fn)();
    }
    deletors.clear();
  }

 private:
  std::deque<std::function<void()>> deletors;
};

struct GPULight {
  glm::vec4 positionType;
  glm::vec4 colorIntensity;
  glm::vec4 direction;
};

struct FrameData {
  VkCommandPool commandPool;
  VkCommandBuffer commandBuffer;

  VkSemaphore swapchainSemaphore;
  VkFence renderFence;

  AllocatedBuffer uniformBuffer;
  VkDescriptorSet descriptorSet;

  AllocatedBuffer lightBuffer;
  VkDeviceAddress lightAddress{};
  size_t lightCapacity{0};
};

struct ImmediateSubmit {
  VkCommandPool commandPool;
  VkCommandBuffer commandBuffer;
  VkFence fence;
};

struct PushConstants {
  glm::mat4 model;
  f32 selected;
};

struct GrowableDescriptorPool {
  std::vector<VkDescriptorPool> filled, ready;
  u32 setsPerPool;
  f32 multiplicativeFactor;
};

struct SceneData {
  glm::mat4 view, proj, viewProj;
  glm::vec3 cameraPos;
  u32 lightCount;
  glm::vec4 directionalLight;
  VkDeviceAddress lights{};
  f32 reflectionIntensity;
  u32 environmentReflection;
};

class Engine {
 public:
  bool _isInitialized{false};

  ~Engine();
  static Engine &get();
  void request_resize();
  void init(i32 windowWidth, i32 windowHeight);

  void draw_frame(Scene &scene, i32 selectedIndex);

  GpuMeshBuffers upload_model(const std::vector<Vertex> &vertices, const std::vector<u32> &indices);
  Texture upload_texture(const CpuImageData &imageData);

  SDL_Window *get_window();
  VkDescriptorSet create_descriptor_set();
  VkDescriptorSet create_material_set(
    const std::array<VkImageView, 5> &imageViews, const std::array<VkSampler, 5> &samplers,
    VkBuffer materialFactorsBuffer
  );
  AllocatedBuffer create_material_buffer();
  VkSampler get_or_create_sampler(Sampler key);

 private:
  DeletionQueue _mainDeletionQueue;
  DeletionQueue _swapchainDeletionQueue;

  bool quit{false};
  bool _resizeRequested{false};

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
  AllocatedImage _environmentMap{};

  VmaAllocator _allocator{nullptr};
  VkDebugUtilsMessengerEXT _debugMessenger{nullptr};

  VkPipelineLayout _graphicsPipelineLayout{}, _gridPipelineLayout;
  VkPipeline _graphicsPipeline{}, _gridPipeline{}, _lightPipeline{};

  // descriptor related stuff
  VkDescriptorPool _uniformPool;
  GrowableDescriptorPool _materialPool{
    .setsPerPool = 16,
    .multiplicativeFactor = 2,
  };
  VkDescriptorSetLayout _globalSetLayout{}, _materialSetLayout{};

  ImmediateSubmit _immediate{};
  std::map<Sampler, VkSampler> _samplerCache{};

  // default texture stuff
  Texture _errorImage{};
  VkSampler _defaultSampler;
  VkDescriptorSet _fallbackMaterialSet;

  bool init_vulkan();
  bool init_swapchain();
  bool init_commands();
  bool init_graphics_pipeline();
  bool init_environment_map();
  bool init_descriptors();
  bool init_imgui();

  FrameData &get_current_frame();
  VkDescriptorPool get_pool();
  void immediate_submit(std::function<void(VkCommandBuffer cmd)> &&function);

  bool create_swapchain(u32 width, u32 height);
  VkDescriptorPool create_descriptor_pool(std::vector<VkDescriptorPoolSize> poolSizes, u32 setsPerPool);
  void resize_swapchain();
  void draw_node(VkCommandBuffer cmd, const DrawData &model, const Node &n, glm::mat4 parentModel, f32 selected);
  void reserve_lights(u32 count, FrameData &frame);
};
