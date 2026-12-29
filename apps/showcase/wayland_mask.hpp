#pragma once
#include "corners_vert.hpp"
#include "corners_frag.hpp"

// Apply coverage after all ImGui callbacks. Only premultiplied surfaces
// need RGB modulation in addition to the alpha mask.
// The interior stays opaque and there is no additional scene copy or readback.
struct WaylandMask {
  VkPipelineLayout layout{};
  VkPipeline pipeline{};
  float radius{};
  struct Push { float width, height, radius; };
  static constexpr VkShaderStageFlags stages =
      VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

  void init(VkRenderPass pass, bool premultiply) {
    VkPushConstantRange range{stages, 0, sizeof(Push)};
    VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &range;
    check_vk_result(vkCreatePipelineLayout(g_Device, &layoutInfo, nullptr, &layout));
    VkPipelineShaderStageCreateInfo shaders[2]{};
    for (int i = 0; i < 2; ++i) {
      VkShaderModuleCreateInfo module{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
      module.codeSize = i ? sizeof(corners_frag) : sizeof(corners_vert);
      module.pCode = i ? corners_frag : corners_vert;
      shaders[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
      shaders[i].pName = "main";
      shaders[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
      check_vk_result(vkCreateShaderModule(g_Device, &module, nullptr, &shaders[i].module));
    }
    VkPipelineVertexInputStateCreateInfo vertices{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    VkPipelineViewportStateCreateInfo view{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    view.viewportCount = view.scissorCount = 1;
    VkDynamicState states[]{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = states;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState target{};
    target.blendEnable = VK_TRUE;
    target.colorWriteMask = 0xf;
    target.dstColorBlendFactor = premultiply ? VK_BLEND_FACTOR_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
    target.dstAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &target;
    VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.stageCount = 2;
    info.pStages = shaders;
    info.pVertexInputState = &vertices;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &view;
    info.pDynamicState = &dynamic;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &samples;
    info.pColorBlendState = &blend;
    info.layout = layout;
    info.renderPass = pass;
    check_vk_result(vkCreateGraphicsPipelines(g_Device, g_PipelineCache, 1, &info, nullptr, &pipeline));
    for (auto &stage : shaders)
      vkDestroyShaderModule(g_Device, stage.module, nullptr);
  }
  void apply(VkCommandBuffer cmd, VkExtent2D extent) const {
    if (!pipeline || radius <= 0)
      return;
    VkViewport view{0, 0, float(extent.width), float(extent.height), 0, 1};
    VkRect2D clip{{0, 0}, extent};
    Push push{view.width, view.height, radius};
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdSetViewport(cmd, 0, 1, &view);
    vkCmdSetScissor(cmd, 0, 1, &clip);
    vkCmdPushConstants(cmd, layout, stages, 0, sizeof(push), &push);
    vkCmdDraw(cmd, 4, 4, 0, 0);
  }
  void release() {
    vkDestroyPipeline(g_Device, pipeline, nullptr);
    vkDestroyPipelineLayout(g_Device, layout, nullptr);
  }
};
static WaylandMask waylandMask;
