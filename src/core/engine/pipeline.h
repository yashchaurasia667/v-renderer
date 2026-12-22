#pragma once

#include <vector>

#include <core/types.h>
#include <vulkan/vulkan.h>

class PipelineBuilder {
public:
  PipelineBuilder();

  void clear();
  VkPipeline build(VkDevice device, VkPipelineLayout layout);

  void set_shaders(VkShaderModule module, VkShaderStageFlagBits stage);
  void set_color_attachment_format(VkFormat format);
  void set_depth_attachment_format(VkFormat format);
  void set_vertex_input_description(u32 stride, std::vector<VkVertexInputAttributeDescription> attributes);
  void enable_depthtest(bool depthWriteEnable, VkCompareOp op);
  void enable_blending();

private:
  std::vector<VkPipelineShaderStageCreateInfo> _shaderStages{};
  VkPipelineInputAssemblyStateCreateInfo _inputAssembly{};
  VkPipelineRasterizationStateCreateInfo _rasterizer{};
  VkPipelineColorBlendAttachmentState _colorBlendAttachment{};
  VkPipelineTessellationStateCreateInfo _tessellation{};
  VkPipelineViewportStateCreateInfo _viewport{};
  VkPipelineMultisampleStateCreateInfo _multisample{};
  VkPipelineDepthStencilStateCreateInfo _depthStencil{};
  VkPipelineColorBlendStateCreateInfo _colorBlend{};

  VkPipelineVertexInputStateCreateInfo _vertexInput{};
  VkVertexInputBindingDescription _vertexInputBinding{};
  std::vector<VkVertexInputAttributeDescription> _vertexInputAttributes{};

  VkPipelineDynamicStateCreateInfo _dynamic{};
  std::vector<VkDynamicState> _dynamicStates = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};

  VkPipelineRenderingCreateInfo _renderInfo{};
  VkFormat _colorAttachmentFormat{};
  VkFormat _depthAttachmentFormat{VK_FORMAT_UNDEFINED};
};
