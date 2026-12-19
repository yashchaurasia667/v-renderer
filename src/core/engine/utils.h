#pragma once

#include <core/types.h>
#include <vulkan/vulkan.h>

namespace vkutils {
VkImageCreateInfo image_create_info(VkImageType imagetype, VkFormat imageFormat,
                                    VkExtent3D imageExtent, VkImageUsageFlags usageFlags);
VkImageViewCreateInfo imageview_create_info(VkImage image, VkFormat imageFormat,
                                            VkImageAspectFlags aspectMask);
VkImageSubresourceRange image_subresource_range(VkImageAspectFlags aspectMask);

VkCommandPoolCreateInfo commandpool_create_info(VkCommandPoolCreateFlags flags,
                                                u32 queueFamilyIndex);
VkCommandBufferAllocateInfo commandbuffer_allocate_info(VkCommandBufferLevel level,
                                                        u32 commandBufferCount);

VkFenceCreateInfo fence_create_info(VkFenceCreateFlags flags = 0);
VkSemaphoreCreateInfo semaphore_create_info(VkSemaphoreCreateFlags flags = 0);
VkSemaphoreSubmitInfo semaphore_submit_info(VkSemaphore semaphore, VkPipelineStageFlags2 stageMask);
VkAcquireNextImageInfoKHR acquire_next_image_info(VkSwapchainKHR swapchain, VkSemaphore semaphore,
                                                  VkFence fence, u32 timeout = 1000000000);

void transition_image(VkCommandBuffer cmd, VkImage image, VkImageLayout currentLayout,
                      VkImageLayout newLayout);
VkShaderModule load_shader_module(const std::string filePath, VkDevice device);
VkBufferCreateInfo buffer_create_info(size_t size, VkBufferUsageFlags usage);
VmaAllocationCreateInfo allocation_create_info(VmaAllocationCreateFlags flags);

VkSamplerCreateInfo
sampler_create_info(VkFilter mag = VK_FILTER_LINEAR, VkFilter min = VK_FILTER_LINEAR,
                    VkSamplerMipmapMode mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
                    VkSamplerAddressMode addrModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
                    VkSamplerAddressMode addrModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
                    VkSamplerAddressMode addrModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
                    u32 anisotropyEnable = VK_TRUE, f32 maxAnisotropy = 8.0f);
Texture create_texture();
}; // namespace vkutils
