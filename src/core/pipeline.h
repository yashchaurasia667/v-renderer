#pragma once

#include <vector>

#include <core/types.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>

class PipelineBuilder {
public:
  PipelineBuilder();

  void clear();
  VkPipeline build(VkDevice device, VkPipelineLayout layout);

  void set_shaders(VkShaderModule module, VkShaderStageFlagBits stage);
  void set_color_attachment_format(VkFormat format);
  void set_depth_attachment_format(VkFormat format);

private:
  std::vector<VkPipelineShaderStageCreateInfo> _shaderStages{};
  VkPipelineInputAssemblyStateCreateInfo _inputAssembly{};
  VkPipelineRasterizationStateCreateInfo _rasterizer{};
  VkPipelineColorBlendAttachmentState _colorBlendAttachment{};
  VkPipelineVertexInputStateCreateInfo _vertexInput{};
  VkPipelineTessellationStateCreateInfo _tessellation{};
  VkPipelineViewportStateCreateInfo _viewport{};
  VkPipelineMultisampleStateCreateInfo _multisample{};
  VkPipelineDepthStencilStateCreateInfo _depthStencil{};
  VkPipelineColorBlendStateCreateInfo _colorBlend{};

  std::vector<VkDynamicState> _dynamicStates = {VK_DYNAMIC_STATE_VIEWPORT,
                                                VK_DYNAMIC_STATE_SCISSOR};
  VkPipelineDynamicStateCreateInfo _dynamic{};

  VkPipelineRenderingCreateInfo _renderInfo{};
  VkFormat _colorAttachmentFormat{};
  VkFormat _depthAttachmentFormat{VK_FORMAT_UNDEFINED};
};
