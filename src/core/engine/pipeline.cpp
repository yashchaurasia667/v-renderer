#include "pipeline.h"

PipelineBuilder::PipelineBuilder() { clear(); }

void PipelineBuilder::set_color_attachment_format(VkFormat format) { _colorAttachmentFormat = format; }
void PipelineBuilder::set_depth_attachment_format(VkFormat format) {
  _depthAttachmentFormat = format;
  _renderInfo.depthAttachmentFormat = _depthAttachmentFormat;
}

void PipelineBuilder::set_shaders(VkShaderModule module, VkShaderStageFlagBits stage) {
  _shaderStages.push_back(
    VkPipelineShaderStageCreateInfo{
      .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
      .stage = stage,
      .module = module,
      .pName = "main",
    }
  );
}

void PipelineBuilder::set_vertex_input_description(
  u32 stride, std::vector<VkVertexInputAttributeDescription> attributes
) {
  _vertexInputAttributes = std::move(attributes);
  _vertexInputBinding = {
    .binding = 0,
    .stride = stride,
    .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
  };

  _vertexInput.vertexBindingDescriptionCount = 1;
  _vertexInput.pVertexBindingDescriptions = &_vertexInputBinding;
  _vertexInput.vertexAttributeDescriptionCount = static_cast<u32>(_vertexInputAttributes.size());
  _vertexInput.pVertexAttributeDescriptions = _vertexInputAttributes.data();
}

void PipelineBuilder::enable_depthtest(bool depthWriteEnable, VkCompareOp op) {
  _depthStencil.depthTestEnable = VK_TRUE;
  _depthStencil.depthWriteEnable = depthWriteEnable;
  _depthStencil.depthCompareOp = op;
  _depthStencil.minDepthBounds = 0.0f;
  _depthStencil.maxDepthBounds = 1.0f;
}

void PipelineBuilder::enable_blending() {
  _colorBlendAttachment = {
    .blendEnable = VK_TRUE,
    .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
    .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
    .colorBlendOp = VK_BLEND_OP_ADD,
    .srcAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
    .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
    .alphaBlendOp = VK_BLEND_OP_ADD,
    .colorWriteMask =
      VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
  };
}

void PipelineBuilder::clear() {
  _shaderStages.clear();
  _inputAssembly = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
    .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    .primitiveRestartEnable = false,
  };
  _rasterizer = VkPipelineRasterizationStateCreateInfo{
    .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
    .depthClampEnable = VK_FALSE,
    .rasterizerDiscardEnable = VK_FALSE,
    .polygonMode = VK_POLYGON_MODE_FILL,
    // .cullMode = VK_CULL_MODE_NONE,
    .cullMode = VK_CULL_MODE_BACK_BIT,
    .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
    .depthBiasEnable = VK_FALSE,
    .lineWidth = 1.f,
  };
  _colorBlendAttachment = {
    .blendEnable = VK_FALSE,
    .colorWriteMask =
      VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
  };
  _vertexInput = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
  };
  _tessellation = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_TESSELLATION_STATE_CREATE_INFO,
  };
  _viewport = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
    .viewportCount = 1,
    .scissorCount = 1,
  };
  _multisample = VkPipelineMultisampleStateCreateInfo{
    .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
    .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
  };
  _depthStencil = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
  };
  _colorBlend = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
    .attachmentCount = 1,
    .pAttachments = &_colorBlendAttachment,
  };
  _dynamic = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
    .dynamicStateCount = static_cast<u32>(_dynamicStates.size()),
    .pDynamicStates = _dynamicStates.data(),
  };
  _renderInfo = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
    .colorAttachmentCount = 1,
    .pColorAttachmentFormats = &_colorAttachmentFormat,
    .depthAttachmentFormat = _depthAttachmentFormat,
  };
  _vertexInputBinding = {};
  _vertexInputAttributes.clear();
}

VkPipeline PipelineBuilder::build(VkDevice device, VkPipelineLayout layout) {
  VkGraphicsPipelineCreateInfo pipeline_info = {
    .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
    .pNext = &_renderInfo,
    .flags = 0,
    .stageCount = static_cast<uint32_t>(_shaderStages.size()),
    .pStages = _shaderStages.data(),
    .pVertexInputState = &_vertexInput,
    .pInputAssemblyState = &_inputAssembly,
    .pTessellationState = &_tessellation,
    .pViewportState = &_viewport,
    .pRasterizationState = &_rasterizer,
    .pMultisampleState = &_multisample,
    .pDepthStencilState = &_depthStencil,
    .pColorBlendState = &_colorBlend,
    .pDynamicState = &_dynamic,
    .layout = layout,
    // .renderPass = ,
    // .subpass = ,
    // .basePipelineHandle = ,
    // .basePipelineIndex = ,
  };

  VkPipeline pipeline;
  VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &pipeline));

  return pipeline;
}
