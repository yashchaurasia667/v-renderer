#include "utils.h"
#include <cassert>
#include <fstream>
#include <vector>

#include <core/types.h>
#include <fmt/core.h>
#include <vulkan/vulkan_core.h>

namespace vkutils {

VkImageCreateInfo image_create_info(VkImageType imagetype, VkFormat imageFormat,
                                    VkExtent3D imageExtent, VkImageUsageFlags usageFlags) {
  VkImageCreateInfo img_info = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType = imagetype,
      .format = imageFormat,
      .extent = imageExtent,
      .mipLevels = 1,
      .arrayLayers = 1,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .tiling = VK_IMAGE_TILING_OPTIMAL,
      .usage = usageFlags,
      .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
  };
  return img_info;
}

VkImageSubresourceRange image_subresource_range(VkImageAspectFlags aspectMast) {
  return VkImageSubresourceRange{
      .aspectMask = aspectMast,
      .baseMipLevel = 0,
      .levelCount = 1,
      .baseArrayLayer = 0,
      .layerCount = 1,
  };
}

VkImageViewCreateInfo imageview_create_info(VkImage image, VkFormat imageFormat,
                                            VkImageAspectFlags aspectMask) {
  VkImageViewCreateInfo view_info = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format = imageFormat,
      .subresourceRange = image_subresource_range(aspectMask),
  };
  return view_info;
}

VkCommandPoolCreateInfo commandpool_create_info(VkCommandPoolCreateFlags flags,
                                                u32 queueFamilyIndex) {
  VkCommandPoolCreateInfo pool_info = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags = flags,
      .queueFamilyIndex = queueFamilyIndex,
  };
  return pool_info;
}

VkCommandBufferAllocateInfo commandbuffer_allocate_info(VkCommandBufferLevel level,
                                                        u32 commandBufferCount) {
  VkCommandBufferAllocateInfo alloc_info = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .level = level,
      .commandBufferCount = commandBufferCount,
  };
  return alloc_info;
}

VkFenceCreateInfo fence_create_info(VkFenceCreateFlags flags) {
  VkFenceCreateInfo fence_info = {
      .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
      .flags = flags,
  };
  return fence_info;
}

VkSemaphoreCreateInfo semaphore_create_info(VkSemaphoreCreateFlags flags) {
  VkSemaphoreCreateInfo sem_info = {
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
      .flags = flags,
  };
  return sem_info;
};

VkSemaphoreSubmitInfo semaphore_submit_info(VkSemaphore semaphore,
                                            VkPipelineStageFlags2 stageMask) {
  VkSemaphoreSubmitInfo sem_submit_info = {
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
      .semaphore = semaphore,
      .stageMask = stageMask,
  };
  return sem_submit_info;
}

VkAcquireNextImageInfoKHR acquire_next_image_info(VkSwapchainKHR swapchain, VkSemaphore semaphore,
                                                  VkFence fence, u32 timeout) {
  VkAcquireNextImageInfoKHR acquire_info = {
      .sType = VK_STRUCTURE_TYPE_ACQUIRE_NEXT_IMAGE_INFO_KHR,
      .swapchain = swapchain,
      .timeout = timeout,
      .semaphore = semaphore,
      .fence = fence,
      .deviceMask = 1,
  };
  return acquire_info;
}

void transition_image(VkCommandBuffer cmd, VkImage image, VkImageLayout currentLayout,
                      VkImageLayout newLayout) {
  VkImageMemoryBarrier2 image_barrier = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
      .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
      .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
      .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
      .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
      .oldLayout = currentLayout,
      .newLayout = newLayout,
      .image = image,
      .subresourceRange = image_subresource_range(
          newLayout == VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL ? VK_IMAGE_ASPECT_DEPTH_BIT
                                                                : VK_IMAGE_ASPECT_COLOR_BIT),
  };

  VkDependencyInfo dep_info = {
      .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
      .imageMemoryBarrierCount = 1,
      .pImageMemoryBarriers = &image_barrier,
  };

  vkCmdPipelineBarrier2(cmd, &dep_info);
};

VkShaderModule load_shader_module(const std::string filePath, VkDevice device) {
  std::ifstream file(filePath, std::ios::ate | std::ios::binary);
  if (!file.is_open()) {
    fmt::print("Failed to read shaders\n");
    return VK_NULL_HANDLE;
  }
  size_t code_size = file.tellg();
  assert(code_size % sizeof(u32) == 0);
  std::vector<u32> shader_code(code_size / sizeof(u32));

  file.seekg(0);
  file.read(reinterpret_cast<char *>(shader_code.data()), code_size);

  VkShaderModule shader_module;
  VkShaderModuleCreateInfo shader_info = {
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = code_size,
      .pCode = shader_code.data(),
  };

  VK_CHECK(vkCreateShaderModule(device, &shader_info, nullptr, &shader_module));
  return shader_module;
}

VkBufferCreateInfo buffer_create_info(size_t size, VkBufferUsageFlags usage) {
  VkBufferCreateInfo buffer_info = {
      .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = usage};
  return buffer_info;
}

VmaAllocationCreateInfo allocation_create_info(VmaAllocationCreateFlags flags) {
  VmaAllocationCreateInfo alloc_info = {
      .flags = flags,
      .usage = VMA_MEMORY_USAGE_AUTO,
  };
  return alloc_info;
}

VkSamplerCreateInfo sampler_create_info(VkFilter mag, VkFilter min, VkSamplerMipmapMode mipmapMode,
                                        VkSamplerAddressMode addrModeU,
                                        VkSamplerAddressMode addrModeV,
                                        VkSamplerAddressMode addrModeW, u32 anisotropyEnable,
                                        f32 maxAnisotropy) {
  VkSamplerCreateInfo sampler_info = {
      .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
      .magFilter = mag,
      .minFilter = min,
      .mipmapMode = mipmapMode,
      .addressModeU = addrModeU,
      .addressModeV = addrModeV,
      .addressModeW = addrModeW,
      .anisotropyEnable = anisotropyEnable,
      .maxAnisotropy = maxAnisotropy,
      .compareEnable = VK_FALSE,
      .borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK,
      .unnormalizedCoordinates = VK_FALSE,
  };
  return sampler_info;
}

Texture create_texture(VkFormat format, VkExtent2D extent, VmaAllocator allocator,
                       VkDevice device) {
  Texture tex{};
  tex.imageFormat = format;
  tex.imageExtent = extent;

  auto img_info =
      image_create_info(VK_IMAGE_TYPE_2D, format, VkExtent3D{extent.width, extent.height, 1},
                        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);
  auto alloc_info = allocation_create_info(VMA_MEMORY_USAGE_GPU_ONLY);
  alloc_info.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
  vmaCreateImage(allocator, &img_info, &alloc_info, &tex.image, &tex.allocation, &tex.alloc_info);

  auto view_info = imageview_create_info(tex.image, format, VK_IMAGE_ASPECT_COLOR_BIT);
  vkCreateImageView(device, &view_info, nullptr, &tex.imageView);

  // auto sampler_info = sampler_create_info();
  // vkCreateSampler(device, &sampler_info, nullptr, &tex.sampler);

  return tex;
}
}; // namespace vkutils
