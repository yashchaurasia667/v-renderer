#include "engine.h"
#include <stb_image.h>

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>

#include <cassert>
#include <cstddef>
#include <cstring>

#include <core/engine/pipeline.h>
#include <core/engine/utils.h>
#include <core/types.h>

#include <fmt/base.h>
#include <fmt/core.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <VkBootstrap.h>
#include <vma/vk_mem_alloc.h>
#include <vulkan/vulkan.h>

static VKAPI_ATTR VkBool32 VKAPI_CALL debug_callback(
  VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT messageType,
  const VkDebugUtilsMessengerCallbackDataEXT *pCallbackData, void *pUserData
) {

  const char *severity = "UNKNOWN";
  const char *color = "\033[0m";

  if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
    severity = "ERROR";
    color = "\033[31m"; // red
  } else if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
    severity = "WARN";
    color = "\033[33m"; // yellow
  } else if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT) {
    severity = "INFO";
    color = "\033[36m"; // cyan
  } else if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT) {
    severity = "VERBOSE";
    color = "\033[90m"; // gray
  }

  const char *type = "GENERAL";
  if (messageType & VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT) {
    type = "VALIDATION";
  } else if (messageType & VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT) {
    type = "PERF";
  }

  fmt::print("{}[VK {} | {}]\033[0m {}\n\n", color, severity, type, pCallbackData->pMessage);

  return VK_FALSE;
}

#ifdef NDEBUG
constexpr bool bUseValidationLayers = false;
#else
constexpr bool bUseValidationLayers = true;
#endif

Engine *loadedEngine = nullptr;
Engine &Engine::get() {
  assert(loadedEngine != nullptr);
  return *loadedEngine;
}

void Engine::request_resize() { _resizeRequested = true; }

Engine::~Engine() {
  if (_isInitialized) {
    vkDeviceWaitIdle(_device);
  }

  _swapchainDeletionQueue.flush();
  _mainDeletionQueue.flush();
}

void Engine::draw_frame(Scene &scene, i32 selectedIndex) {
  if (_resizeRequested) {
    resize_swapchain();
    return;
  }

  FrameData &curr_frame = _frames[_frameCounter % FRAMES_IN_FLIGHT];
  VK_CHECK(vkWaitForFences(_device, 1, &curr_frame.renderFence, true, 1000000000));

  u32 img_index;
  VkAcquireNextImageInfoKHR acquire_info =
    vkutils::acquire_next_image_info(_swapchain, curr_frame.swapchainSemaphore, VK_NULL_HANDLE);

  // handle swapchain resize
  VkResult res = vkAcquireNextImage2KHR(_device, &acquire_info, &img_index);
  if (res == VK_ERROR_OUT_OF_DATE_KHR) {
    resize_swapchain();
    return;
  }

  VK_CHECK(vkResetFences(_device, 1, &curr_frame.renderFence));
  VkSemaphore &_renderSemaphore = _renderSemaphores[img_index];

  auto cmd = curr_frame.commandBuffer;
  VkCommandBufferBeginInfo begin_info = {
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
    .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
  };
  VK_CHECK(vkResetCommandBuffer(cmd, 0));
  VK_CHECK(vkBeginCommandBuffer(cmd, &begin_info));

  VkClearColorValue clear_color = {{0.25f, 0.25f, 0.25f, 1.f}};
  vkutils::transition_image(cmd, _drawImage.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
  VkRenderingAttachmentInfo color_attachment = {
    .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
    .imageView = _drawImage.imageView,
    .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
    .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    .clearValue = {.color = clear_color},
  };

  vkutils::transition_image(
    cmd, _depthImage.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL
  );
  VkRenderingAttachmentInfo depth_attachment = {
    .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
    .imageView = _depthImage.imageView,
    .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
    .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
    .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    .clearValue = {.depthStencil = {1.f, 0}},
  };

  VkRenderingInfo rendering_info = {
    .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
    .renderArea =
      VkRect2D{
        .offset = {0, 0},
        .extent = _swapchainExtent,
      },
    .layerCount = 1,
    .colorAttachmentCount = 1,
    .pColorAttachments = &color_attachment,
    .pDepthAttachment = &depth_attachment,
  };

  vkCmdBeginRendering(cmd, &rendering_info);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, _graphicsPipeline);
  VkViewport viewport = {
    .x = 0,
    .y = 0,
    .width = static_cast<float>(_swapchainExtent.width),
    .height = static_cast<float>(_swapchainExtent.height),
    .minDepth = 0.f,
    .maxDepth = 1.f,
  };
  VkRect2D scissor = {
    .offset = {0, 0},
    .extent = _swapchainExtent,
  };
  vkCmdSetViewport(cmd, 0, 1, &viewport);
  vkCmdSetScissor(cmd, 0, 1, &scissor);

  float aspect = static_cast<float>(_swapchainExtent.width) / static_cast<float>(_swapchainExtent.height);
  std::vector<GPULight> gpuLights;
  gpuLights.reserve(scene.lights.size());
  for (const Light &l : scene.lights) {
    gpuLights.push_back(
      GPULight{
        .positionType = glm::vec4(l.position, l.type),
        .colorIntensity = glm::vec4(l.color, l.brightness),
        .direction = glm::vec4(l.direction, 0.f),
      }
    );
  }
  reserve_lights(gpuLights.size(), curr_frame);
  if (!gpuLights.empty()) {
    VK_CHECK(vmaCopyMemoryToAllocation(
      _allocator, gpuLights.data(), curr_frame.lightBuffer.allocation, 0, gpuLights.size() * sizeof(GPULight)
    ));
  }

  SceneData sc = {
    .view = scene.camera.get_view(),
    .proj = scene.camera.get_proj(aspect),
    .viewProj = scene.camera.get_proj(aspect) * scene.camera.get_view(),
    .cameraPos = scene.camera.pos,
    .lightCount = static_cast<u32>(gpuLights.size()),
    .directionalLight = glm::vec4(scene.directionalLight, scene.directionalLightIntensity),
    .lights = curr_frame.lightAddress,
    .reflectionIntensity = scene.reflection_intensity,
    .environmentReflection = scene.environment_reflections ? 1u : 0u,
  };
  memcpy(curr_frame.uniformBuffer.alloc_info.pMappedData, &sc, sizeof(SceneData));
  vkCmdBindDescriptorSets(
    cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, _graphicsPipelineLayout, 0, 1, &curr_frame.descriptorSet, 0, nullptr
  );

  for (size_t i = 0; i < scene.models.size(); i++) {
    auto &model = (scene.models)[i];
    VkDeviceSize offset = 0;

    vkCmdBindVertexBuffers(cmd, 0, 1, &model.meshBuffers.vertexBuffer.buffer, &offset);
    vkCmdBindIndexBuffer(cmd, model.meshBuffers.indexBuffer.buffer, offset, VK_INDEX_TYPE_UINT32);

    f32 selected = (i32)i == selectedIndex ? 1.f : 0.f;
    for (auto rootIdx : model.rootNodes) {
      draw_node(cmd, model, model.nodes[rootIdx], model.model, selected);
    }
  }

  if (!scene.lights.empty()) {
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, _lightPipeline);
    vkCmdBindDescriptorSets(
      cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, _graphicsPipelineLayout, 0, 1, &curr_frame.descriptorSet, 0, nullptr
    );
    vkCmdDraw(cmd, 6, static_cast<u32>(scene.lights.size()), 0, 0);
  }

  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, _gridPipeline);
  vkCmdSetViewport(cmd, 0, 1, &viewport);
  vkCmdSetScissor(cmd, 0, 1, &scissor);
  vkCmdBindDescriptorSets(
    cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, _gridPipelineLayout, 0, 1, &curr_frame.descriptorSet, 0, nullptr
  );
  vkCmdDraw(cmd, 6, 1, 0, 0);

  vkCmdEndRendering(cmd);

  vkutils::transition_image(
    cmd, _drawImage.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
  );
  vkutils::transition_image(
    cmd, _swapchainImages[img_index], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
  );
  VkImageBlit2 blit_region = {
    .sType = VK_STRUCTURE_TYPE_IMAGE_BLIT_2,
    .srcSubresource =
      {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .mipLevel = 0,
        .baseArrayLayer = 0,
        .layerCount = 1,
      },
    .srcOffsets =
      {
        {0, 0, 0},
        {(i32)_swapchainExtent.width, (i32)_swapchainExtent.height, 1},
      },
    .dstSubresource =
      {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .mipLevel = 0,
        .baseArrayLayer = 0,
        .layerCount = 1,
      },
    .dstOffsets = {
      {0, 0, 0},
      {(i32)_swapchainExtent.width, (i32)_swapchainExtent.height, 1},
    },
  };
  VkBlitImageInfo2 blit_info = {
    .sType = VK_STRUCTURE_TYPE_BLIT_IMAGE_INFO_2,
    .srcImage = _drawImage.image,
    .srcImageLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
    .dstImage = _swapchainImages[img_index],
    .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
    .regionCount = 1,
    .pRegions = &blit_region,
    .filter = VK_FILTER_LINEAR,
  };
  vkCmdBlitImage2(cmd, &blit_info);

  vkutils::transition_image(
    cmd, _swapchainImages[img_index], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
  );
  VkRenderingAttachmentInfo imgui_color_attachment = {
    .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
    .imageView = _swapchainImageViews[img_index],
    .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
    .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
  };
  VkRenderingInfo render_info = {
    .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
    .renderArea = {.offset = {0, 0}, .extent = _swapchainExtent},
    .layerCount = 1,
    .colorAttachmentCount = 1,
    .pColorAttachments = &imgui_color_attachment,
  };
  vkCmdBeginRendering(cmd, &render_info);
  ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);
  vkCmdEndRendering(cmd);

  vkutils::transition_image(
    cmd, _swapchainImages[img_index], VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
  );
  vkEndCommandBuffer(cmd);

  VkCommandBufferSubmitInfo cmd_submit_info = {
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
    .commandBuffer = cmd,
  };
  VkSemaphoreSubmitInfo swapchain_sem_submit_info =
    vkutils::semaphore_submit_info(curr_frame.swapchainSemaphore, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);
  VkSemaphoreSubmitInfo render_sem_submit_info =
    vkutils::semaphore_submit_info(_renderSemaphore, VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT);
  VkSubmitInfo2 queue_submit_info = {
    .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
    .flags = 0,
    .waitSemaphoreInfoCount = 1,
    .pWaitSemaphoreInfos = &swapchain_sem_submit_info,
    .commandBufferInfoCount = 1,
    .pCommandBufferInfos = &cmd_submit_info,
    .signalSemaphoreInfoCount = 1,
    .pSignalSemaphoreInfos = &render_sem_submit_info,
  };
  vkQueueSubmit2(_graphicsQueue, 1, &queue_submit_info, curr_frame.renderFence);
  VkPresentInfoKHR present_info = {
    .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
    .waitSemaphoreCount = 1,
    .pWaitSemaphores = &_renderSemaphore,
    .swapchainCount = 1,
    .pSwapchains = &_swapchain,
    .pImageIndices = &img_index,
  };
  auto present_res = vkQueuePresentKHR(_graphicsQueue, &present_info);
  if (present_res == VK_ERROR_OUT_OF_DATE_KHR || present_res == VK_SUBOPTIMAL_KHR) {
    _resizeRequested = true;
  }

  _frameCounter++;
}

void Engine::immediate_submit(std::function<void(VkCommandBuffer cmd)> &&function) {
  VkCommandBuffer cmd = _immediate.commandBuffer;
  vkResetFences(_device, 1, &_immediate.fence);
  vkResetCommandBuffer(cmd, VK_COMMAND_BUFFER_RESET_RELEASE_RESOURCES_BIT);

  VkCommandBufferBeginInfo begin_info = {
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
    .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
  };
  VK_CHECK(vkBeginCommandBuffer(cmd, &begin_info));
  // copy stuff
  function(cmd);
  VK_CHECK(vkEndCommandBuffer(cmd));

  VkCommandBufferSubmitInfo cmd_submit_info = {
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
    .commandBuffer = cmd,
  };
  VkSubmitInfo2 submit_info = {
    .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
    .commandBufferInfoCount = 1,
    .pCommandBufferInfos = &cmd_submit_info,
  };
  VK_CHECK(vkQueueSubmit2(_graphicsQueue, 1, &submit_info, _immediate.fence));
  vkWaitForFences(_device, 1, &_immediate.fence, VK_TRUE, 1000000000);
}

// ----------------------
// --- init functions ---
// ----------------------

void Engine::init(i32 windowWidth, i32 windowHeight) {
  assert(loadedEngine == nullptr);
  loadedEngine = this;

  SDL_Init(SDL_INIT_VIDEO);
  _windowExtent = VkExtent2D{
    .width = (u32)windowWidth,
    .height = (u32)windowHeight,
  };
  _window = SDL_CreateWindow("V Render", windowWidth, windowHeight, SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN);
  assert(_window != nullptr);

  _mainDeletionQueue.push_back([]() { SDL_Quit(); });
  _mainDeletionQueue.push_back([window = _window]() { SDL_DestroyWindow(window); });

  if (!init_vulkan()) {
    show_error("failed to initialize vulkan");
    return;
  }
  if (!init_swapchain()) {
    show_error("failed to initialize swapchain");
    return;
  }
  if (!init_commands()) {
    show_error("failed to initialize commands");
    return;
  }
  if (!init_environment_map()) {
    show_error("failed to initialize environment map");
    return;
  }
  if (!init_descriptors()) {
    show_error("failed to initialize descriptors");
    return;
  }
  if (!init_graphics_pipeline()) {
    show_error("failed to initialize pipeline");
    return;
  }
  if (!init_imgui()) {
    show_error("failed to initialize imgui");
    return;
  }

  _isInitialized = true;
}

bool Engine::init_vulkan() {
  // --- instance ---
  vkb::InstanceBuilder builder;
  if (bUseValidationLayers) {
    builder.request_validation_layers();
  }

  auto instance_ret = builder.set_engine_name("V Render")
                        .set_app_name("V Render")
                        .require_api_version(1, 3, 0)
                        .set_debug_callback(&debug_callback)
                        // .use_default_debug_messenger()
                        .build();
  if (!instance_ret) {
    fmt::print("Failed to build vkb intance: {}\n", instance_ret.error().message());
    return false;
  }

  vkb::Instance vkb_instance = instance_ret.value();
  _instance = vkb_instance.instance;
  _debugMessenger = vkb_instance.debug_messenger;
  if (!SDL_Vulkan_CreateSurface(_window, _instance, nullptr, &_surface)) {
    fmt::print("Failed to create vulkan surface: {}\n", SDL_GetError());
    return false;
  }

  _mainDeletionQueue.push_back([instance = _instance]() { vkDestroyInstance(instance, nullptr); });
  _mainDeletionQueue.push_back([instance = _instance, debug_messenger = _debugMessenger]() {
    vkb::destroy_debug_utils_messenger(instance, debug_messenger);
  });
  _mainDeletionQueue.push_back([instance = _instance, surface = _surface]() {
    vkDestroySurfaceKHR(instance, surface, nullptr);
  });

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
      fmt::print("vkb physical device selection failed for some reason: {}\n", selector_ret.error().message());
    }
    return false;
  }
  const vkb::PhysicalDevice &physical_dev = selector_ret.value();

  // --- logical device ---
  vkb::DeviceBuilder device_builder{physical_dev};
  auto dev_ret = device_builder.build();
  if (!dev_ret) {
    fmt::print("Failed to build vkb logical device: {}\n", dev_ret.error().message());
    return false;
  }
  const auto &vkb_device = dev_ret.value();
  _chosenGPU = vkb_device.physical_device;
  _device = vkb_device.device;
  _mainDeletionQueue.push_back([device = _device]() { vkDestroyDevice(device, nullptr); });

  // --- queue ---
  _graphicsQueue = vkb_device.get_queue(vkb::QueueType::graphics).value();
  _graphicsQueueFamily = vkb_device.get_queue_index(vkb::QueueType::graphics).value();

  // --- vma ---
  VmaAllocatorCreateInfo alloc_create_info = {
    .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
    .physicalDevice = _chosenGPU,
    .device = _device,
    .instance = _instance,
    .vulkanApiVersion = VK_API_VERSION_1_3,
  };
  vmaCreateAllocator(&alloc_create_info, &_allocator);
  _mainDeletionQueue.push_back([allocator = _allocator]() { vmaDestroyAllocator(allocator); });

  return true;
}

bool Engine::init_swapchain() {
  create_swapchain(_windowExtent.width, _windowExtent.height);

  // draw image stuff
  auto resolution = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
  _drawImage.imageExtent = {_windowExtent.width, _windowExtent.height};
  if (resolution != nullptr) {
    _drawImage.imageExtent = VkExtent2D{
      .width = static_cast<u32>(resolution->w),
      .height = static_cast<u32>(resolution->h),
    };
  }
  _drawImage.imageFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
  VkExtent3D _drawImageExtent = {
    _drawImage.imageExtent.width,
    _drawImage.imageExtent.height,
    1,
  };
  VkImageUsageFlags _drawImageUsageFlags = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                                           VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_STORAGE_BIT;

  VkImageCreateInfo img_info =
    vkutils::image_create_info(VK_IMAGE_TYPE_2D, _drawImage.imageFormat, _drawImageExtent, _drawImageUsageFlags);
  VmaAllocationCreateInfo alloc_info = vkutils::allocation_create_info(VMA_MEMORY_USAGE_GPU_ONLY);
  alloc_info.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

  VK_CHECK(vmaCreateImage(_allocator, &img_info, &alloc_info, &_drawImage.image, &_drawImage.allocation, nullptr));
  _mainDeletionQueue.push_back([allocator = _allocator, img = _drawImage.image, allocation = _drawImage.allocation]() {
    vmaDestroyImage(allocator, img, allocation);
  });

  // draw image view
  VkImageViewCreateInfo view_info =
    vkutils::imageview_create_info(_drawImage.image, _drawImage.imageFormat, VK_IMAGE_ASPECT_COLOR_BIT);
  VK_CHECK(vkCreateImageView(_device, &view_info, nullptr, &_drawImage.imageView));
  _mainDeletionQueue.push_back([device = _device, view = _drawImage.imageView]() {
    vkDestroyImageView(device, view, nullptr);
  });

  // depth image
  _depthImage.imageFormat = VK_FORMAT_D32_SFLOAT;
  _depthImage.imageExtent = _drawImage.imageExtent;

  VkExtent3D depthImageExtent = {_depthImage.imageExtent.width, _depthImage.imageExtent.height, 1};
  VkImageUsageFlags depthImageUsageFlags = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;

  VkImageCreateInfo depth_image_info =
    vkutils::image_create_info(VK_IMAGE_TYPE_2D, _depthImage.imageFormat, depthImageExtent, depthImageUsageFlags);
  VmaAllocationCreateInfo depth_alloc_info = {
    .usage = VMA_MEMORY_USAGE_GPU_ONLY,
    .requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
  };
  VK_CHECK(vmaCreateImage(
    _allocator, &depth_image_info, &depth_alloc_info, &_depthImage.image, &_depthImage.allocation, nullptr
  ));
  _mainDeletionQueue.push_back([allocator = _allocator, image = _depthImage.image,
                                allocation = _depthImage.allocation]() {
    vmaDestroyImage(allocator, image, allocation);
  });

  VkImageViewCreateInfo depth_view_info =
    vkutils::imageview_create_info(_depthImage.image, _depthImage.imageFormat, VK_IMAGE_ASPECT_DEPTH_BIT);
  vkCreateImageView(_device, &depth_view_info, nullptr, &_depthImage.imageView);
  _mainDeletionQueue.push_back([device = _device, view = _depthImage.imageView]() {
    vkDestroyImageView(device, view, nullptr);
  });

  return true;
}

bool Engine::init_commands() {
  VkCommandPoolCreateInfo pool_info =
    vkutils::commandpool_create_info(VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, _graphicsQueueFamily);
  VkCommandBufferAllocateInfo alloc_info = vkutils::commandbuffer_allocate_info(VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1);
  VkFenceCreateInfo fence_info = vkutils::fence_create_info(VK_FENCE_CREATE_SIGNALED_BIT);
  VkSemaphoreCreateInfo semaphore_info = vkutils::semaphore_create_info();

  for (auto &frame : _frames) {
    VK_CHECK(vkCreateCommandPool(_device, &pool_info, nullptr, &frame.commandPool));

    alloc_info.commandPool = frame.commandPool, vkAllocateCommandBuffers(_device, &alloc_info, &frame.commandBuffer);
    VK_CHECK(vkCreateFence(_device, &fence_info, nullptr, &frame.renderFence));

    VK_CHECK(vkCreateSemaphore(_device, &semaphore_info, nullptr, &frame.swapchainSemaphore));

    _mainDeletionQueue.push_back([device = _device, pool = frame.commandPool, fence = frame.renderFence,
                                  sem1 = frame.swapchainSemaphore]() {
      vkDestroyCommandPool(device, pool, nullptr);
      vkDestroyFence(device, fence, nullptr);
      vkDestroySemaphore(device, sem1, nullptr);
    });

    reserve_lights(16, frame);
    _mainDeletionQueue.push_back([this, f = &frame]() {
      vmaDestroyBuffer(_allocator, f->lightBuffer.buffer, f->lightBuffer.allocation);
    });
  }

  // initialize immediate stuff
  VK_CHECK(vkCreateCommandPool(_device, &pool_info, nullptr, &_immediate.commandPool));
  alloc_info.commandPool = _immediate.commandPool;
  vkAllocateCommandBuffers(_device, &alloc_info, &_immediate.commandBuffer);
  fence_info.flags = 0;
  VK_CHECK(vkCreateFence(_device, &fence_info, nullptr, &_immediate.fence));

  _mainDeletionQueue.push_back([device = _device, commandPool = _immediate.commandPool, fence = _immediate.fence]() {
    vkDestroyCommandPool(device, commandPool, nullptr);
    vkDestroyFence(device, fence, nullptr);
  });

  return true;
}

bool Engine::init_graphics_pipeline() {
  // main graphics pipeline
  VkShaderModule vertex_module = vkutils::load_shader_module("build/shaders/default.vert.spv", _device);
  VkShaderModule fragment_module = vkutils::load_shader_module("build/shaders/default.frag.spv", _device);
  assert(vertex_module != VK_NULL_HANDLE);
  assert(fragment_module != VK_NULL_HANDLE);

  PipelineBuilder builder;
  builder.set_shaders(vertex_module, VK_SHADER_STAGE_VERTEX_BIT);
  builder.set_shaders(fragment_module, VK_SHADER_STAGE_FRAGMENT_BIT);
  builder.set_color_attachment_format(_drawImage.imageFormat);
  builder.set_depth_attachment_format(_depthImage.imageFormat);
  builder.enable_depthtest(true, VK_COMPARE_OP_LESS);

  std::vector<VkVertexInputAttributeDescription> attributes = {
    {
      .location = 0,
      .binding = 0,
      .format = VK_FORMAT_R32G32B32_SFLOAT,
      .offset = offsetof(Vertex, pos),
    },
    {
      .location = 1,
      .binding = 0,
      .format = VK_FORMAT_R32G32B32_SFLOAT,
      .offset = offsetof(Vertex, normal),
    },
    {
      .location = 2,
      .binding = 0,
      .format = VK_FORMAT_R32G32_SFLOAT,
      .offset = offsetof(Vertex, uv),
    },
    {
      .location = 3,
      .binding = 0,
      .format = VK_FORMAT_R32G32B32A32_SFLOAT,
      .offset = offsetof(Vertex, tangent),
    }
  };
  builder.set_vertex_input_description(sizeof(Vertex), attributes);

  VkPushConstantRange push_constant_range = {
    .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
    .offset = 0,
    .size = sizeof(PushConstants),
  };

  std::vector<VkDescriptorSetLayout> layouts = {_globalSetLayout, _materialSetLayout};
  VkPipelineLayoutCreateInfo layout_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
    .setLayoutCount = static_cast<u32>(layouts.size()),
    .pSetLayouts = layouts.data(),
    .pushConstantRangeCount = 1,
    .pPushConstantRanges = &push_constant_range,
  };
  VK_CHECK(vkCreatePipelineLayout(_device, &layout_info, nullptr, &_graphicsPipelineLayout));
  _graphicsPipeline = builder.build(_device, _graphicsPipelineLayout);

  vkDestroyShaderModule(_device, vertex_module, nullptr);
  vkDestroyShaderModule(_device, fragment_module, nullptr);
  _mainDeletionQueue.push_back([device = _device, graphicsPipeline = _graphicsPipeline,
                                pipelineLayout = _graphicsPipelineLayout]() {
    vkDestroyPipeline(device, graphicsPipeline, nullptr);
    vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
  });

  // grid pipeline
  VkShaderModule grid_vert = vkutils::load_shader_module("build/shaders/grid.vert.spv", _device);
  VkShaderModule grid_frag = vkutils::load_shader_module("build/shaders/grid.frag.spv", _device);
  if (grid_vert == VK_NULL_HANDLE || grid_frag == VK_NULL_HANDLE) {
    show_error(
      "Failed to load grid shader at: {}\nThe reference grid will not be loaded\n",
      "./shaders/grid.frag, ./shaders/grid.vert"
    );
    vkDestroyShaderModule(_device, grid_vert, nullptr);
    vkDestroyShaderModule(_device, grid_frag, nullptr);
    return true;
  }

  builder.clear();
  builder.set_shaders(grid_vert, VK_SHADER_STAGE_VERTEX_BIT);
  builder.set_shaders(grid_frag, VK_SHADER_STAGE_FRAGMENT_BIT);
  builder.set_color_attachment_format(_drawImage.imageFormat);
  builder.set_depth_attachment_format(_depthImage.imageFormat);
  builder.enable_depthtest(false, VK_COMPARE_OP_LESS);
  builder.enable_blending();

  VkPipelineLayoutCreateInfo grid_layout_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
    .setLayoutCount = 1,
    .pSetLayouts = &_globalSetLayout,
  };
  VK_CHECK(vkCreatePipelineLayout(_device, &grid_layout_info, nullptr, &_gridPipelineLayout));
  _gridPipeline = builder.build(_device, _gridPipelineLayout);

  vkDestroyShaderModule(_device, grid_vert, nullptr);
  vkDestroyShaderModule(_device, grid_frag, nullptr);
  _mainDeletionQueue.push_back([device = _device, graphicsPipeline = _gridPipeline,
                                pipelineLayout = _gridPipelineLayout]() {
    vkDestroyPipeline(device, graphicsPipeline, nullptr);
    vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
  });

  // lights pipeline
  VkShaderModule light_vert = vkutils::load_shader_module("build/shaders/light.vert.spv", _device);
  VkShaderModule light_frag = vkutils::load_shader_module("build/shaders/light.frag.spv", _device);
  assert(light_vert != VK_NULL_HANDLE && light_frag != VK_NULL_HANDLE);

  builder.clear();
  builder.set_shaders(light_vert, VK_SHADER_STAGE_VERTEX_BIT);
  builder.set_shaders(light_frag, VK_SHADER_STAGE_FRAGMENT_BIT);
  builder.set_color_attachment_format(_drawImage.imageFormat);
  builder.set_depth_attachment_format(_depthImage.imageFormat);
  builder.enable_depthtest(true, VK_COMPARE_OP_LESS);
  _lightPipeline = builder.build(_device, _graphicsPipelineLayout);

  vkDestroyShaderModule(_device, light_vert, nullptr);
  vkDestroyShaderModule(_device, light_frag, nullptr);
  _mainDeletionQueue.push_back([device = _device, pipeline = _lightPipeline]() {
    vkDestroyPipeline(device, pipeline, nullptr);
  });

  return true;
}

bool Engine::init_environment_map() {
  // load the hdri
  i32 img_width, img_height, channels;
  f32 *pixels = stbi_loadf("./assets/minedump_flats_2k.hdr", &img_width, &img_height, &channels, STBI_rgb_alpha);
  if (!pixels) {
    show_error("Failed to load HDRI file at ./assets/minedump_flats_2k.hdr");
    return false;
  }

  _environmentMap.imageExtent = VkExtent2D{
    .width = static_cast<u32>(img_width),
    .height = static_cast<u32>(img_height),
  };
  _environmentMap.imageFormat = VK_FORMAT_R32G32B32A32_SFLOAT;

  VkImageCreateInfo img_info = vkutils::image_create_info(
    VK_IMAGE_TYPE_2D, _environmentMap.imageFormat,
    VkExtent3D{_environmentMap.imageExtent.width, _environmentMap.imageExtent.height, 1},
    VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
  );
  VmaAllocationCreateInfo alloc_info = vkutils::allocation_create_info(VMA_MEMORY_USAGE_GPU_ONLY);
  vmaCreateImage(_allocator, &img_info, &alloc_info, &_environmentMap.image, &_environmentMap.allocation, nullptr);
  _mainDeletionQueue.push_back([allocator = _allocator, image = _environmentMap.image,
                                allocation = _environmentMap.allocation]() {
    vmaDestroyImage(allocator, image, allocation);
  });

  VkImageViewCreateInfo view_info =
    vkutils::imageview_create_info(_environmentMap.image, _environmentMap.imageFormat, VK_IMAGE_ASPECT_COLOR_BIT);
  VK_CHECK(vkCreateImageView(_device, &view_info, nullptr, &_environmentMap.imageView));
  _mainDeletionQueue.push_back([device = _device, imageView = _environmentMap.imageView]() {
    vkDestroyImageView(device, imageView, nullptr);
  });

  AllocatedBuffer stagingBuffer;
  size_t bufferSize = static_cast<size_t>(img_width) * img_height * 4 * sizeof(float);
  auto buffer_info = vkutils::buffer_create_info(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
  alloc_info = vkutils::allocation_create_info(
    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT
  );
  vmaCreateBuffer(
    _allocator, &buffer_info, &alloc_info, &stagingBuffer.buffer, &stagingBuffer.allocation, &stagingBuffer.alloc_info
  );
  memcpy(stagingBuffer.alloc_info.pMappedData, pixels, bufferSize);
  stbi_image_free(pixels);

  immediate_submit([&](VkCommandBuffer cmd) {
    VkBufferImageCopy region = {
      .bufferOffset = 0,
      .bufferRowLength = 0,
      .bufferImageHeight = 0,
      .imageSubresource =
        VkImageSubresourceLayers{
          .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
          .mipLevel = 0,
          .baseArrayLayer = 0,
          .layerCount = 1,
        },
      .imageOffset = {0},
      .imageExtent = VkExtent3D{_environmentMap.imageExtent.width, _environmentMap.imageExtent.height, 1},
    };
    vkutils::transition_image(
      cmd, _environmentMap.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
    );
    vkCmdCopyBufferToImage(
      cmd, stagingBuffer.buffer, _environmentMap.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region
    );
    vkutils::transition_image(
      cmd, _environmentMap.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
    );
  });
  vmaDestroyBuffer(_allocator, stagingBuffer.buffer, stagingBuffer.allocation);

  return true;
}

bool Engine::init_descriptors() {
  // global descriptor
  VkDescriptorSetLayoutBinding binding_0 = {
    .binding = 0,
    .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
  };
  VkDescriptorSetLayoutBinding binding_1 = {
    .binding = 1,
    .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
  };
  std::vector<VkDescriptorSetLayoutBinding> globalBindinds = {binding_0, binding_1};
  VkDescriptorSetLayoutCreateInfo layout_info = {
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
    .bindingCount = static_cast<u32>(globalBindinds.size()),
    .pBindings = globalBindinds.data(),
  };
  VK_CHECK(vkCreateDescriptorSetLayout(_device, &layout_info, nullptr, &_globalSetLayout));

  // material descriptor
  binding_0.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
  binding_0.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
  binding_1 = {
    .binding = 1,
    .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
  };
  VkDescriptorSetLayoutBinding binding_2 = {
    .binding = 2,
    .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
  };
  VkDescriptorSetLayoutBinding binding_3 = {
    .binding = 3,
    .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
  };
  VkDescriptorSetLayoutBinding binding_4 = {
    .binding = 4,
    .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
  };
  VkDescriptorSetLayoutBinding binding_5 = {
    .binding = 5,
    .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
    .descriptorCount = 1,
    .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
  };
  std::vector<VkDescriptorSetLayoutBinding> bindings = {
    binding_0, binding_1, binding_2, binding_3, binding_4, binding_5,
  };

  layout_info.bindingCount = static_cast<u32>(bindings.size());
  layout_info.pBindings = bindings.data();
  VK_CHECK(vkCreateDescriptorSetLayout(_device, &layout_info, nullptr, &_materialSetLayout));

  _mainDeletionQueue.push_back([device = _device, globalLayout = _globalSetLayout,
                                materialLayout = _materialSetLayout]() {
    vkDestroyDescriptorSetLayout(device, globalLayout, nullptr);
    vkDestroyDescriptorSetLayout(device, materialLayout, nullptr);
  });

  // global discriptor pool
  std::vector<VkDescriptorPoolSize> poolSizes = {
    {.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = static_cast<u32>(FRAMES_IN_FLIGHT)},
    {.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = static_cast<u32>(FRAMES_IN_FLIGHT)},
  };
  _uniformPool = create_descriptor_pool(std::move(poolSizes), FRAMES_IN_FLIGHT);
  _mainDeletionQueue.push_back([device = _device, descriptorPool = _uniformPool]() {
    vkDestroyDescriptorPool(device, descriptorPool, nullptr);
  });

  VmaAllocationCreateInfo alloc_create_info = vkutils::allocation_create_info(
    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT
  );
  VkBufferCreateInfo buffer_info = vkutils::buffer_create_info(sizeof(SceneData), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
  VkDescriptorSetAllocateInfo set_info = {
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
    .descriptorPool = _uniformPool,
    .descriptorSetCount = 1,
    .pSetLayouts = &_globalSetLayout,
  };

  Sampler cubeSamplerKey{
    .magFilter = VK_FILTER_LINEAR,
    .minFilter = VK_FILTER_LINEAR,
    .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
    .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
    .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
    .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
  };
  VkSampler cubeSampler = get_or_create_sampler(cubeSamplerKey);

  for (auto &frame : _frames) {
    VK_CHECK(vkAllocateDescriptorSets(_device, &set_info, &frame.descriptorSet));
    VK_CHECK(vmaCreateBuffer(
      _allocator, &buffer_info, &alloc_create_info, &frame.uniformBuffer.buffer, &frame.uniformBuffer.allocation,
      &frame.uniformBuffer.alloc_info
    ));

    VkDescriptorBufferInfo sceneInfo = {
      .buffer = frame.uniformBuffer.buffer,
      .offset = 0,
      .range = sizeof(SceneData),
    };
    VkWriteDescriptorSet writeScene = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .dstSet = frame.descriptorSet,
      .dstBinding = 0,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
      .pBufferInfo = &sceneInfo,
    };

    VkDescriptorImageInfo envInfo = {
      .sampler = cubeSampler,
      .imageView = _environmentMap.imageView,
      .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };
    VkWriteDescriptorSet writeEnv = {
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .dstSet = frame.descriptorSet,
      .dstBinding = 1,
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .pImageInfo = &envInfo,
    };

    std::vector<VkWriteDescriptorSet> write_sets = {writeScene, writeEnv};

    vkUpdateDescriptorSets(_device, static_cast<u32>(write_sets.size()), write_sets.data(), 0, nullptr);
    _mainDeletionQueue.push_back([allocator = _allocator, buffer = frame.uniformBuffer.buffer,
                                  allocation = frame.uniformBuffer.allocation]() {
      vmaDestroyBuffer(allocator, buffer, allocation);
    });
  }

  // clang-format off
  std::vector<u8> pixels = {
    255, 0, 255, 255,
    0, 0, 0, 255,
    0, 0, 0, 255,
    255, 0, 255, 255,
  };
  // clang-format on

  _errorImage = upload_texture(
    CpuImageData{
      .pixels = pixels,
      .width = 2,
      .height = 2,
      .isSrgb = true,
    }
  );

  Sampler sampler{
    .magFilter = VK_FILTER_NEAREST,
    .minFilter = VK_FILTER_NEAREST,
  };
  _defaultSampler = get_or_create_sampler(sampler);
  AllocatedBuffer fallbackUbo = create_material_buffer();
  MaterialFactors defaultFactors{};
  memcpy(fallbackUbo.alloc_info.pMappedData, &defaultFactors, sizeof(MaterialFactors));

  std::array<VkImageView, 5> nullViews = {
    VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE
  };
  std::array<VkSampler, 5> nullSamplers = {
    VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE
  };

  _fallbackMaterialSet = create_material_set(nullViews, nullSamplers, fallbackUbo.buffer);
  // _fallbackMaterialSet = create_material_set(_errorImage.imageView, _defaultSampler);

  return true;
}

bool Engine::init_imgui() {
  ImGui::CreateContext();
  ImGui_ImplSDL3_InitForVulkan(_window);

  VkPipelineRenderingCreateInfo render_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
    .colorAttachmentCount = 1,
    .pColorAttachmentFormats = &_swapchainImageFormat,
  };
  ImGui_ImplVulkan_InitInfo imgui_info = {
    .ApiVersion = VK_API_VERSION_1_3,
    .Instance = _instance,
    .PhysicalDevice = _chosenGPU,
    .Device = _device,
    .QueueFamily = _graphicsQueueFamily,
    .Queue = _graphicsQueue,
    .DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE,
    .MinImageCount = static_cast<u32>(_swapchainImages.size()),
    .ImageCount = static_cast<u32>(_swapchainImages.size()),
    .PipelineInfoMain =
      {
        .MSAASamples = VK_SAMPLE_COUNT_1_BIT,
        .PipelineRenderingCreateInfo = render_info,
      },
    .UseDynamicRendering = true,
  };
  ImGui_ImplVulkan_Init(&imgui_info);

  _mainDeletionQueue.push_back([]() {
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
  });
  return true;
}

// ------------------------
// --- API functions ---
// ------------------------

GpuMeshBuffers Engine::upload_model(const std::vector<Vertex> &vertices, const std::vector<u32> &indices) {
  size_t vertexSize = vertices.size() * sizeof(Vertex);
  size_t indexSize = indices.size() * sizeof(u32);

  VkBufferCreateInfo buffer_info =
    vkutils::buffer_create_info(vertexSize + indexSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
  VmaAllocationCreateInfo alloc_info = vkutils::allocation_create_info(
    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT
  );

  AllocatedBuffer stagingBuffer;
  vmaCreateBuffer(
    _allocator, &buffer_info, &alloc_info, &stagingBuffer.buffer, &stagingBuffer.allocation, &stagingBuffer.alloc_info
  );

  // copy data into the staging buffer
  memcpy(stagingBuffer.alloc_info.pMappedData, vertices.data(), vertexSize);
  memcpy(static_cast<char *>(stagingBuffer.alloc_info.pMappedData) + vertexSize, indices.data(), indexSize);

  // create vertex buffer
  AllocatedBuffer vertexBuffer;
  alloc_info.flags = 0;
  buffer_info.size = vertexSize;
  buffer_info.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
  vmaCreateBuffer(
    _allocator, &buffer_info, &alloc_info, &vertexBuffer.buffer, &vertexBuffer.allocation, &vertexBuffer.alloc_info
  );

  // index buffer stuff

  AllocatedBuffer indexBuffer;
  alloc_info.flags = 0;
  buffer_info.size = indexSize;
  buffer_info.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
  vmaCreateBuffer(
    _allocator, &buffer_info, &alloc_info, &indexBuffer.buffer, &indexBuffer.allocation, &indexBuffer.alloc_info
  );

  // copy stuff from staging buffer to the actual ones
  VkBufferCopy copy_region = {
    .srcOffset = 0,
    .dstOffset = 0,
    .size = vertexSize,
  };
  immediate_submit([&](VkCommandBuffer cmd) {
    vkCmdCopyBuffer(cmd, stagingBuffer.buffer, vertexBuffer.buffer, 1, &copy_region);
    copy_region.srcOffset = vertexSize;
    copy_region.size = indexSize;
    vkCmdCopyBuffer(cmd, stagingBuffer.buffer, indexBuffer.buffer, 1, &copy_region);
  });
  vmaDestroyBuffer(_allocator, stagingBuffer.buffer, stagingBuffer.allocation);

  _mainDeletionQueue.push_back([allocator = _allocator, vertexBuffer = vertexBuffer, indexBuffer = indexBuffer]() {
    vmaDestroyBuffer(allocator, vertexBuffer.buffer, vertexBuffer.allocation);
    vmaDestroyBuffer(allocator, indexBuffer.buffer, indexBuffer.allocation);
  });

  GpuMeshBuffers meshBuffer;
  meshBuffer.indexBuffer = indexBuffer;
  meshBuffer.vertexBuffer = vertexBuffer;
  return meshBuffer;
}

Texture Engine::upload_texture(const CpuImageData &imageData) {
  Texture tex;
  VkExtent3D extent = {
    imageData.width,
    imageData.height,
    1,
  };
  tex.imageFormat = imageData.isSrgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
  tex.imageExtent = VkExtent2D{imageData.width, imageData.height};
  auto img_info = vkutils::image_create_info(
    VK_IMAGE_TYPE_2D, tex.imageFormat, extent, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
  );
  auto alloc_info = vkutils::allocation_create_info(VMA_MEMORY_USAGE_GPU_ONLY);
  vmaCreateImage(_allocator, &img_info, &alloc_info, &tex.image, &tex.allocation, &tex.alloc_info);

  auto view_info = vkutils::imageview_create_info(tex.image, tex.imageFormat, VK_IMAGE_ASPECT_COLOR_BIT);
  vkCreateImageView(_device, &view_info, nullptr, &tex.imageView);

  _mainDeletionQueue.push_back([allocator = _allocator, image = tex.image, allocation = tex.allocation,
                                device = _device, imageView = tex.imageView]() {
    vkDestroyImageView(device, imageView, nullptr);
    vmaDestroyImage(allocator, image, allocation);
  });

  // staging buffer
  AllocatedBuffer stagingBuffer;
  auto buffer_info =
    vkutils::buffer_create_info(imageData.pixels.size() * sizeof(u8), VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
  alloc_info = vkutils::allocation_create_info(
    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT
  );
  vmaCreateBuffer(
    _allocator, &buffer_info, &alloc_info, &stagingBuffer.buffer, &stagingBuffer.allocation, &stagingBuffer.alloc_info
  );
  memcpy(stagingBuffer.alloc_info.pMappedData, imageData.pixels.data(), imageData.pixels.size() * sizeof(u8));

  immediate_submit([&](VkCommandBuffer cmd) {
    VkBufferImageCopy region = {
      .bufferOffset = 0,
      .bufferRowLength = 0,
      .bufferImageHeight = 0,
      .imageSubresource =
        VkImageSubresourceLayers{
          .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
          .mipLevel = 0,
          .baseArrayLayer = 0,
          .layerCount = 1,
        },
      .imageOffset = {0},
      .imageExtent = extent,
    };
    vkutils::transition_image(cmd, tex.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdCopyBufferToImage(cmd, stagingBuffer.buffer, tex.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    vkutils::transition_image(
      cmd, tex.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
    );
  });
  vmaDestroyBuffer(_allocator, stagingBuffer.buffer, stagingBuffer.allocation);

  return tex;
}

VkDescriptorSet Engine::create_descriptor_set() {
  VkDescriptorPool pool = get_pool();

  VkDescriptorSet descriptorSet;
  VkDescriptorSetAllocateInfo set_info = {
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
    .descriptorPool = pool,
    .descriptorSetCount = 1,
    .pSetLayouts = &_materialSetLayout,
  };
  bool allocated = false;
  while (!allocated) {
    VkResult res = vkAllocateDescriptorSets(_device, &set_info, &descriptorSet);
    if (res == VK_ERROR_OUT_OF_POOL_MEMORY || res == VK_ERROR_FRAGMENTED_POOL) {
      _materialPool.filled.push_back(pool);
      pool = get_pool();
      set_info.descriptorPool = pool;
    } else if (res == VK_SUCCESS) {
      _materialPool.ready.push_back(pool);
      allocated = true;
    } else {
      VK_CHECK(res);
    }
  }
  return descriptorSet;
}

VkDescriptorSet Engine::create_material_set(
  const std::array<VkImageView, 5> &imageViews, const std::array<VkSampler, 5> &samplers, VkBuffer materialFactorsBuffer
) {
  VkDescriptorSet set = create_descriptor_set();

  std::array<VkDescriptorImageInfo, 5> imageInfos{};
  std::array<VkWriteDescriptorSet, 6> writeSets{};

  // bindings 0-4
  for (size_t i = 0; i < 5; i++) {
    imageInfos[i] = VkDescriptorImageInfo{
      .sampler = samplers[i] != VK_NULL_HANDLE ? samplers[i] : _defaultSampler,
      .imageView = imageViews[i] != VK_NULL_HANDLE ? imageViews[i] : _errorImage.imageView,
      .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };

    writeSets[i] = VkWriteDescriptorSet{
      .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
      .dstSet = set,
      .dstBinding = static_cast<u32>(i),
      .dstArrayElement = 0,
      .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
      .pImageInfo = &imageInfos[i],
    };
  }

  // binding 5
  VkDescriptorBufferInfo bufferInfo = {
    .buffer = materialFactorsBuffer,
    .offset = 0,
    .range = sizeof(MaterialFactors),
  };

  writeSets[5] = VkWriteDescriptorSet{
    .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
    .dstSet = set,
    .dstBinding = 5,
    .dstArrayElement = 0,
    .descriptorCount = 1,
    .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
    .pBufferInfo = &bufferInfo,
  };

  vkUpdateDescriptorSets(_device, static_cast<u32>(writeSets.size()), writeSets.data(), 0, nullptr);
  return set;
}

VkSampler Engine::get_or_create_sampler(Sampler key) {
  auto it = _samplerCache.find(key);
  if (it == _samplerCache.end()) {
    VkSampler sampler;
    auto sampler_info = vkutils::sampler_create_info(
      key.magFilter, key.minFilter, key.mipmapMode, key.addressModeU, key.addressModeV, key.addressModeW,
      key.anisotropyEnable, key.maxAnisotropy
    );
    VK_CHECK(vkCreateSampler(_device, &sampler_info, nullptr, &sampler));
    _samplerCache[key] = sampler;

    _mainDeletionQueue.push_back([device = _device, sampler = sampler]() {
      vkDestroySampler(device, sampler, nullptr);
    });
    return sampler;
  } else {
    return it->second;
  }
}

AllocatedBuffer Engine::create_material_buffer() {
  AllocatedBuffer buf{};
  VkBufferCreateInfo buf_info =
    vkutils::buffer_create_info(sizeof(MaterialFactors), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
  VmaAllocationCreateInfo alloc_info = vkutils::allocation_create_info(
    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT
  );
  vmaCreateBuffer(_allocator, &buf_info, &alloc_info, &buf.buffer, &buf.allocation, &buf.alloc_info);
  _mainDeletionQueue.push_back([allocator = _allocator, buffer = buf.buffer, allocation = buf.allocation]() {
    vmaDestroyBuffer(allocator, buffer, allocation);
  });

  return buf;
}

SDL_Window *Engine::get_window() { return _window; }

// ------------------------
// --- helper functions ---
// ------------------------

void Engine::resize_swapchain() {
  fmt::print("resize detected swapchain rejected\n");
  VK_CHECK(vkDeviceWaitIdle(_device));

  int w = 0, h = 0;
  SDL_GetWindowSizeInPixels(_window, &w, &h);
  if (w > 0 && h > 0) {
    create_swapchain(static_cast<u32>(w), static_cast<u32>(h));
    _resizeRequested = false;
  }
}

bool Engine::create_swapchain(u32 width, u32 height) {
  _swapchainDeletionQueue.flush();
  vkb::SwapchainBuilder builder{_chosenGPU, _device, _surface};
  _swapchainImageFormat = VK_FORMAT_R8G8B8A8_UNORM;

  auto builder_ret = builder
                       .set_desired_format(
                         VkSurfaceFormatKHR{
                           .format = _swapchainImageFormat,
                           .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,
                         }
                       )
                       .set_desired_present_mode(VK_PRESENT_MODE_IMMEDIATE_KHR)
                       .add_fallback_present_mode(VK_PRESENT_MODE_MAILBOX_KHR)
                       // .set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
                       .set_desired_extent(width, height)
                       .add_image_usage_flags(VK_IMAGE_USAGE_TRANSFER_DST_BIT)
                       .build();
  if (!builder_ret) {
    fmt::print("Failed to create vkb swapchain: {}\n", builder_ret.error().message());
    return false;
  }

  vkb::Swapchain vkb_swapchain = builder_ret.value();
  _swapchainExtent = vkb_swapchain.extent;
  _swapchain = vkb_swapchain.swapchain;
  _swapchainImages = vkb_swapchain.get_images().value();
  _swapchainImageViews = vkb_swapchain.get_image_views().value();
  _renderSemaphores.resize(_swapchainImages.size());

  VkSemaphoreCreateInfo semaphore_info = vkutils::semaphore_create_info();
  for (auto &sem : _renderSemaphores) {
    vkCreateSemaphore(_device, &semaphore_info, nullptr, &sem);
    _swapchainDeletionQueue.push_back([device = _device, sem = sem] { vkDestroySemaphore(device, sem, nullptr); });
  }

  _swapchainDeletionQueue.push_back([device = _device, views = _swapchainImageViews]() {
    for (auto &view : views) {
      vkDestroyImageView(device, view, nullptr);
    }
  });
  _swapchainDeletionQueue.push_back([device = _device, swapchain = _swapchain]() {
    vkDestroySwapchainKHR(device, swapchain, nullptr);
  });

  return true;
}

VkDescriptorPool Engine::create_descriptor_pool(std::vector<VkDescriptorPoolSize> poolSizes, u32 setsPerPool) {
  VkDescriptorPool pool;
  VkDescriptorPoolCreateInfo pool_info = {
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
    .maxSets = setsPerPool,
    .poolSizeCount = static_cast<u32>(poolSizes.size()),
    .pPoolSizes = poolSizes.data(),
  };
  VK_CHECK(vkCreateDescriptorPool(_device, &pool_info, nullptr, &pool));
  return pool;
}

VkDescriptorPool Engine::get_pool() {
  VkDescriptorPool pool;
  if (_materialPool.ready.empty()) {
    std::vector<VkDescriptorPoolSize> pool_sizes = {
      {.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 5 * _materialPool.setsPerPool},
      {.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = 1 * _materialPool.setsPerPool},
    };
    pool = create_descriptor_pool(std::move(pool_sizes), _materialPool.setsPerPool);

    _materialPool.setsPerPool *= _materialPool.multiplicativeFactor;
    _materialPool.setsPerPool = _materialPool.setsPerPool > 4096 ? 4096 : _materialPool.setsPerPool;

    _mainDeletionQueue.push_back([device = _device, descriptorPool = pool]() {
      vkDestroyDescriptorPool(device, descriptorPool, nullptr);
    });
  } else {
    pool = _materialPool.ready.back();
    _materialPool.ready.pop_back();
  }
  return pool;
}

void Engine::draw_node(VkCommandBuffer cmd, const DrawData &model, const Node &n, glm::mat4 parentModel, f32 selected) {
  glm::mat4 model_mat =
    glm::translate(glm::mat4(1.f), n.translation) * glm::mat4_cast(n.rotation) * glm::scale(glm::mat4(1.f), n.scale);
  model_mat = parentModel * model_mat;

  if (n.mesh != -1) {
    VkDeviceSize offset = 0;
    PushConstants pc{
      .model = model_mat,
      .selected = selected,
    };
    auto &mesh = model.meshes[n.mesh];

    for (auto &primitve : mesh) {
      vkCmdPushConstants(cmd, _graphicsPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, offset, sizeof(PushConstants), &pc);
      if (primitve.materialIndex >= 0 && model.materialSets[primitve.materialIndex] != VK_NULL_HANDLE) {
        vkCmdBindDescriptorSets(
          cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, _graphicsPipelineLayout, 1, 1,
          &model.materialSets[primitve.materialIndex], 0, nullptr
        );
      } else {
        vkCmdBindDescriptorSets(
          cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, _graphicsPipelineLayout, 1, 1, &_fallbackMaterialSet, 0, nullptr
        );
      }

      vkCmdDrawIndexed(cmd, primitve.indexCount, 1, primitve.startIndex, 0, 0);
    }
  }

  for (auto &child : n.children) {
    draw_node(cmd, model, model.nodes[child], model_mat, selected);
  }
}

void Engine::reserve_lights(u32 count, FrameData &frame) {
  if (count <= frame.lightCapacity) {
    return;
  }

  size_t capacity = std::max<size_t>(frame.lightCapacity, 16);
  while (capacity < count) {
    capacity *= 2;
  }

  vmaDestroyBuffer(_allocator, frame.lightBuffer.buffer, frame.lightBuffer.allocation);

  VkBufferCreateInfo buffer_info = vkutils::buffer_create_info(
    capacity * sizeof(GPULight), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT
  );
  VmaAllocationCreateInfo alloc_info = vkutils::allocation_create_info(
    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT
  );
  VK_CHECK(vmaCreateBuffer(
    _allocator, &buffer_info, &alloc_info, &frame.lightBuffer.buffer, &frame.lightBuffer.allocation,
    &frame.lightBuffer.alloc_info
  ));

  VkBufferDeviceAddressInfo address_info = {
    .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
    .buffer = frame.lightBuffer.buffer,
  };
  frame.lightAddress = vkGetBufferDeviceAddress(_device, &address_info);
  frame.lightCapacity = capacity;
}

FrameData &Engine::get_current_frame() { return _frames[_frameCounter % FRAMES_IN_FLIGHT]; }
