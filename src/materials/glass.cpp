#include <stdint.h>

#include "material_pass.hpp"
#include "glass_frag.hpp"
#include "glass_vert.hpp"
#include <algorithm>
#include <cmath>
#include <macui/glass.hpp>
#include <stdexcept>
#include <string>

namespace MacUI {
namespace {
void check(VkResult r) {
  if (r != VK_SUCCESS)
    throw std::runtime_error("Glass Vulkan error " + std::to_string(r));
}
struct Snapshot {
  VkImage image{};
  VkImageView view{};
  VkDeviceMemory memory{};
  VkDescriptorSet set{};
  VkExtent2D size{};
  void release(VkDevice device) {
    vkDestroyImageView(device, view, nullptr);
    vkDestroyImage(device, image, nullptr);
    vkFreeMemory(device, memory, nullptr);
    view = {};
    image = {};
    memory = {};
    size = {};
  }
};
constexpr VkImageLayout attachment = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                        src = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        dst = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        sampled = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
constexpr VkPipelineStageFlags transfer = VK_PIPELINE_STAGE_TRANSFER_BIT,
                               output = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                               frag = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
constexpr VkAccessFlags read = VK_ACCESS_TRANSFER_READ_BIT,
                        write = VK_ACCESS_TRANSFER_WRITE_BIT;
void barrier(VkCommandBuffer cmd, VkImage image, uint32_t level, uint32_t count,
             VkImageLayout from, VkImageLayout to, VkAccessFlags before, VkAccessFlags after,
             VkPipelineStageFlags wait, VkPipelineStageFlags next) {
  VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  b.srcAccessMask = before;
  b.dstAccessMask = after;
  b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b.oldLayout = from;
  b.newLayout = to;
  b.image = image;
  b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, level, count, 0, 1};
  vkCmdPipelineBarrier(cmd, wait, next, 0, 0, nullptr, 0, nullptr, 1, &b);
}
uint32_t levels(VkExtent2D e) {
  uint32_t n = 1;
  while (n < 6 && (std::max(e.width, e.height) >> n))
    ++n;
  return n;
}
} // namespace
struct GlassRenderer::Impl {
  VkPhysicalDevice gpu{};
  VkDevice device{};
  VkRenderPass pass{};
  VkFormat format{};
  VkSampler sampler{};
  VkDescriptorPool pool{};
  VkDescriptorSetLayout setLayout{};
  VkPipelineLayout layout{};
  VkPipeline pipeline{};
  VkShaderModule modules[2]{};
  Snapshot snapshots[8]{};
  ~Impl() {
    vkDestroyDescriptorPool(device, pool, nullptr);
    for (auto &snapshot : snapshots)
      if (snapshot.image)
        snapshot.release(device);
    vkDestroyPipeline(device, pipeline, nullptr);
    for (auto module : modules)
      vkDestroyShaderModule(device, module, nullptr);
    vkDestroyPipelineLayout(device, layout, nullptr);
    vkDestroyDescriptorSetLayout(device, setLayout, nullptr);
    vkDestroySampler(device, sampler, nullptr);
  }
  void init() {
    VkFormatProperties caps;
    vkGetPhysicalDeviceFormatProperties(gpu, format, &caps);
    constexpr auto required = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
                              VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT |
                              VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT;
    if ((caps.optimalTilingFeatures & required) != required)
      throw std::runtime_error("Glass requires UNORM sampling and filtered blits");
    VkSamplerCreateInfo s{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    s.minFilter = s.magFilter = VK_FILTER_LINEAR;
    s.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    s.maxLod = 5;
    s.addressModeU = s.addressModeV = s.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    check(vkCreateSampler(device, &s, nullptr, &sampler));

    constexpr auto type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    VkDescriptorSetLayoutBinding binding{0, type, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo sl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    sl.bindingCount = 1;
    sl.pBindings = &binding;
    check(vkCreateDescriptorSetLayout(device, &sl, nullptr, &setLayout));
    VkDescriptorPoolSize size{type, 8};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.poolSizeCount = 1;
    dp.pPoolSizes = &size;
    dp.maxSets = 8;
    check(vkCreateDescriptorPool(device, &dp, nullptr, &pool));
    VkPushConstantRange range{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 128};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.pPushConstantRanges = &range;
    pl.pushConstantRangeCount = 1;
    pl.pSetLayouts = &setLayout;
    pl.setLayoutCount = 1;
    check(vkCreatePipelineLayout(device, &pl, nullptr, &layout));
    VkPipelineShaderStageCreateInfo stages[2]{};
    for (int i = 0; i < 2; ++i) {
      VkShaderModuleCreateInfo mod{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
      mod.pCode = i ? glass_frag : glass_vert;
      mod.codeSize = i ? sizeof(glass_frag) : sizeof(glass_vert);
      check(vkCreateShaderModule(device, &mod, nullptr, &modules[i]));
      stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
      stages[i].module = modules[i];
      stages[i].pName = "main";
      stages[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
    }
    VkPipelineVertexInputStateCreateInfo vi{
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms{
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState target{};
    target.colorWriteMask = 0xf;
    target.blendEnable = VK_TRUE;
    target.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    target.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    target.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    target.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    VkPipelineColorBlendStateCreateInfo blend{
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.pAttachments = &target;
    blend.attachmentCount = 1;
    VkDynamicState states[]{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    ds.dynamicStateCount = 2;
    ds.pDynamicStates = states;
    VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &vi;
    info.pInputAssemblyState = &ia;
    info.pViewportState = &vp;
    info.pRasterizationState = &rs;
    info.pMultisampleState = &ms;
    info.pColorBlendState = &blend;
    info.pDynamicState = &ds;
    info.layout = layout;
    info.renderPass = pass;
    check(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline));
  }
  void resize(Snapshot &f, VkExtent2D e) {
    if (f.size.width == e.width && f.size.height == e.height)
      return;
    f.release(device);
    VkImageCreateInfo im{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    im.imageType = VK_IMAGE_TYPE_2D;
    im.extent = {e.width, e.height, 1};
    im.format = format;
    im.mipLevels = levels(e);
    im.arrayLayers = 1;
    im.samples = VK_SAMPLE_COUNT_1_BIT;
    im.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
               VK_IMAGE_USAGE_SAMPLED_BIT;
    check(vkCreateImage(device, &im, nullptr, &f.image));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device, f.image, &req);
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(gpu, &props);
    VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    alloc.allocationSize = req.size;
    for (; alloc.memoryTypeIndex < props.memoryTypeCount; ++alloc.memoryTypeIndex) {
      auto i = alloc.memoryTypeIndex;
      if ((req.memoryTypeBits & (1u << i)) &&
          (props.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))
        break;
    }
    if (alloc.memoryTypeIndex == props.memoryTypeCount)
      throw std::runtime_error("No glass device memory");
    check(vkAllocateMemory(device, &alloc, nullptr, &f.memory));
    check(vkBindImageMemory(device, f.image, f.memory, 0));
    VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    view.image = f.image;
    view.format = format;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, im.mipLevels, 0, 1};
    check(vkCreateImageView(device, &view, nullptr, &f.view));
    if (!f.set) {
      VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
      ai.descriptorPool = pool;
      ai.descriptorSetCount = 1;
      ai.pSetLayouts = &setLayout;
      check(vkAllocateDescriptorSets(device, &ai, &f.set));
    }
    VkDescriptorImageInfo descriptor{sampler, f.view, sampled};
    VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    wr.dstSet = f.set;
    wr.descriptorCount = 1;
    wr.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    wr.pImageInfo = &descriptor;
    vkUpdateDescriptorSets(device, 1, &wr, 0, nullptr);
    f.size = e;
  }
};
GlassRenderer::GlassRenderer(VkPhysicalDevice gpu, VkDevice device, VkRenderPass pass,
                             VkFormat fmt)
    : impl_(std::make_unique<Impl>()) {
  impl_->gpu = gpu;
  impl_->device = device;
  impl_->pass = pass;
  if (fmt != VK_FORMAT_B8G8R8A8_UNORM && fmt != VK_FORMAT_R8G8B8A8_UNORM)
    throw std::runtime_error("Glass expects BGRA8 or RGBA8 UNORM target");
  impl_->format = fmt;
  impl_->init();
}
GlassRenderer::~GlassRenderer() = default;
void GlassRenderer::draw(VkCommandBuffer cmd, VkImage target, VkExtent2D extent, const Glass &g,
                         uint32_t frameIndex, uint32_t /*passIndex*/,
                         VkFramebuffer framebuffer) {
  if (frameIndex >= 8)
    throw std::out_of_range("Glass frame index");
  const int width = int(extent.width), height = int(extent.height);
  const uint32_t count = levels(extent);
  const auto material = detail::prepareMaterial(g, width, height, count);
  if (!material.width)
    return;
  auto &f = impl_->snapshots[frameIndex];
  impl_->resize(f, extent);
  const auto &push = material.uniform;
  const int left = int(push[6][0]), upper = int(push[6][1]);
  const int w = int(push[6][2]), h = int(push[6][3]);
  const uint32_t top = uint32_t(push[7][1]);

  if (!(g.dialog && g.dialogFade > 0)) {
    // A snapshot is overwritten on each ordered draw. Synchronize both its
    // prior sampling and any levels written without ever being sampled.
    barrier(cmd, target, 0, 1, attachment, src, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, read,
            output, transfer);
    barrier(cmd, f.image, 0, count, VK_IMAGE_LAYOUT_UNDEFINED, dst,
            VK_ACCESS_SHADER_READ_BIT | read | write, write, frag | transfer, transfer);
    VkImageCopy copy{};
    copy.srcOffset = {left, upper, 0};
    copy.srcSubresource = copy.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.extent = {uint32_t(w), uint32_t(h), 1};
    vkCmdCopyImage(cmd, target, src, f.image, dst, 1, &copy);
    for (uint32_t i = 1; i <= top; ++i) {
      barrier(cmd, f.image, i - 1, 1, dst, src, write, read, transfer, transfer);
      VkImageBlit b{};
      b.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i - 1, 0, 1};
      b.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i, 0, 1};
      b.srcOffsets[1] = {std::max(1, w >> (i - 1)), std::max(1, h >> (i - 1)), 1};
      b.dstOffsets[1] = {std::max(1, w >> i), std::max(1, h >> i), 1};
      vkCmdBlitImage(cmd, f.image, src, f.image, dst, 1, &b, VK_FILTER_LINEAR);
    }
    if (top)
      barrier(cmd, f.image, 0, top, src, sampled, read | write, VK_ACCESS_SHADER_READ_BIT,
              transfer, frag);
    barrier(cmd, f.image, top, count - top, dst, sampled, write, VK_ACCESS_SHADER_READ_BIT,
            transfer, frag);
    barrier(cmd, target, 0, 1, src, attachment, read,
            VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, transfer,
            output);
  }
  VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
  begin.renderPass = impl_->pass;
  begin.framebuffer = framebuffer;
  begin.renderArea.extent = extent;
  vkCmdBeginRenderPass(cmd, &begin, VK_SUBPASS_CONTENTS_INLINE);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, impl_->pipeline);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, impl_->layout, 0, 1, &f.set, 0,
                          nullptr);
  VkViewport vp{0, 0, float(width), float(height), 0, 1};
  VkRect2D clip{{material.x, material.y},
                {uint32_t(material.width), uint32_t(material.height)}};
  vkCmdSetViewport(cmd, 0, 1, &vp);
  vkCmdSetScissor(cmd, 0, 1, &clip);
  vkCmdPushConstants(cmd, impl_->layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), push);
  vkCmdDraw(cmd, 3, 1, 0, 0);
  vkCmdEndRenderPass(cmd);
  // The next LOAD pass must observe the composited color attachment.
  barrier(cmd, target, 0, 1, attachment, attachment, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
          VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, output,
          output);
}
} // namespace MacUI
