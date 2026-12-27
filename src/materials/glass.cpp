#include <stdint.h>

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
  if (!extent.width || !extent.height || g.w <= 0 || g.h <= 0 || g.scale <= 0)
    return;
  const bool pair = g.w2 > 0 && g.h2 > 0;
  const bool arrow = g.arrow.depth != 0 && g.arrow.halfWidth > 0;
  if (arrow && (pair || g.thumb != Thumb::None))
    throw std::invalid_argument("The popover arrow needs its own secondary shape slot");
  const int width = int(extent.width), height = int(extent.height);
  const float press = std::clamp(g.press, 0.f, 1.f);
  const float spread =
      g.scale * (g.shadow > 0 ? 48.f : 2.f) + (pair ? std::max(0.f, g.merge) * .25f : 0.f);
  int x0 = int(std::floor((pair ? std::min(g.x, g.x2) : g.x) - spread));
  int y0 = int(std::floor((pair ? std::min(g.y, g.y2) : g.y) - spread));
  int x1 = int(std::ceil((pair ? std::max(g.x + g.w, g.x2 + g.w2) : g.x + g.w) + spread));
  int y1 = int(std::ceil((pair ? std::max(g.y + g.h, g.y2 + g.h2) : g.y + g.h) + spread));
  if (arrow) {
    const float tipY = (g.arrow.depth > 0 ? g.y : g.y + g.h) - g.arrow.depth;
    x0 = std::min(x0, int(std::floor(g.arrow.tip - spread)));
    x1 = std::max(x1, int(std::ceil(g.arrow.tip + spread)));
    y0 = std::min(y0, int(std::floor(tipY - spread)));
    y1 = std::max(y1, int(std::ceil(tipY + spread)));
  }
  if (g.clip.extent.width && g.clip.extent.height) {
    x0 = std::max(x0, g.clip.offset.x);
    y0 = std::max(y0, g.clip.offset.y);
    x1 = std::min(x1, g.clip.offset.x + int(g.clip.extent.width));
    y1 = std::min(y1, g.clip.offset.y + int(g.clip.extent.height));
  }
  x0 = std::max(x0, 0);
  y0 = std::max(y0, 0);
  x1 = std::min(x1, width);
  y1 = std::min(y1, height);
  if (x0 >= x1 || y0 >= y1)
    return;

  auto &f = impl_->snapshots[frameIndex];
  impl_->resize(f, extent);
  const uint32_t count = levels(extent);
  const float radius = std::max(1.f, g.blur * g.scale * (1.f + .25f * press));
  const uint32_t top = std::min(count - 1, uint32_t(std::ceil(std::log2(radius))));
  const int align = 1 << top;
  const int margin = int(std::ceil(std::abs(g.lens) * g.scale * 1.25f + 2 * radius)) + align;
  // Align the sampling lattice to screen coordinates, not the moving shape.
  int left = std::max(0, x0 - margin) / align * align;
  int upper = std::max(0, y0 - margin) / align * align;
  // The original scene is still required for the shadow and AA fringe.
  // Include the reflected footprint in the same fence-protected snapshot.
  const float mirror = std::clamp(g.mirrorX, 0.f, float(width));
  // Sidebar light samples a fixed strip next to the pane. It never needs
  // the whole mirrored detail region. The blur margin covers the strip.
  const int right = g.sidebar ? x1 : std::max(x1, int(std::ceil(2 * mirror - x0)));
  int w = std::min(width, ((right + margin + align - 1) / align) * align) - left;
  int h = std::min(height, ((y1 + margin + align - 1) / align) * align) - upper;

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

  VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
  begin.renderPass = impl_->pass;
  begin.framebuffer = framebuffer;
  begin.renderArea.extent = extent;
  vkCmdBeginRenderPass(cmd, &begin, VK_SUBPASS_CONTENTS_INLINE);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, impl_->pipeline);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, impl_->layout, 0, 1, &f.set, 0,
                          nullptr);
  VkViewport vp{0, 0, float(width), float(height), 0, 1};
  VkRect2D clip{{x0, y0}, {uint32_t(x1 - x0), uint32_t(y1 - y0)}};
  vkCmdSetViewport(cmd, 0, 1, &vp);
  vkCmdSetScissor(cmd, 0, 1, &clip);
  float push[8][4]{
      {g.x, g.y, g.w, g.h},
      {g.thumb == Thumb::None ? g.x2 : g.trackCenter, g.y2, pair ? g.w2 : 0.f, g.h2},
      {g.tint[0], g.tint[1], g.tint[2], std::clamp(g.tint[3], 0.f, 1.f)},
      {g.radius, g.radius2, g.merge, g.scale},
      {g.blur, g.lens, g.rim, g.shadow},
      {g.saturation, press, float(g.dark), float(g.opaque)},
      {float(left), float(upper), float(w), float(h)},
      {float(g.debug), float(top), mirror,
       float(g.inactive) + 2.f * float(g.sidebar) + 4.f * float(g.thumb) +
           16.f * float(g.capsule) + 32.f * float(g.media) +
           128.f * float(g.mediaTone) + 512.f * float(g.scrollEdge)}};
  // Tracking thumbs are single capsules. Reuse the unused second shape, merge
  // parameters and tint strength to stay within Vulkan's 128 byte minimum.
  if (arrow) {
    push[7][3] += 64;
    push[1][0] = g.arrow.base;
    push[1][1] = g.arrow.tip;
    push[1][2] = g.arrow.halfWidth;
    push[1][3] = g.arrow.depth;
  } else if (g.thumb == Thumb::Slider || (g.thumb == Thumb::Switch && g.rail.halfHeight > 0)) {
    push[1][0] = g.rail.start;
    push[1][1] = g.rail.end;
    push[1][2] = g.rail.y;
    push[1][3] = g.rail.halfHeight;
    push[3][1] = g.rail.rgb[0];
    push[3][2] = g.rail.rgb[1];
    push[2][3] = g.rail.rgb[2];
  }
  vkCmdPushConstants(cmd, impl_->layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), push);
  vkCmdDraw(cmd, 3, 1, 0, 0);
  vkCmdEndRenderPass(cmd);
  // The next LOAD pass must observe the composited color attachment.
  barrier(cmd, target, 0, 1, attachment, attachment, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
          VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, output,
          output);
}
} // namespace MacUI
