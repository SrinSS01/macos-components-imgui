// Single-window Vulkan integration. All frame resource indices follow acquired images.
#include "app.hpp"
#include <png.h>
#include <vector>
#include <stdexcept>
#include <fstream>
#include <algorithm>
#include "scene.hpp"
#include "video_texture.hpp"
static App app;
static VkRenderPass resumePass;
static std::unique_ptr<MacUI::GlassRenderer> optics;
static uint32_t glassIndex;
static VkQueryPool queries;
static double period;
static uint64_t mask;
static bool written[8];
static std::vector<double> samples;
static VkBuffer captureBuffer;
static VkDeviceMemory readMemory;
static bool capturing;

static void initPasses(ImGui_ImplVulkanH_Window *w) {
  VkPhysicalDeviceProperties p;
  vkGetPhysicalDeviceProperties(g_PhysicalDevice, &p);
  app.device = p.deviceName;
  uint32_t count;
  vkGetPhysicalDeviceQueueFamilyProperties(g_PhysicalDevice, &count, nullptr);
  std::vector<VkQueueFamilyProperties> q(count);
  vkGetPhysicalDeviceQueueFamilyProperties(g_PhysicalDevice, &count, q.data());
  auto bits = q[g_QueueFamily].timestampValidBits;
  if (bits) {
    mask = UINT64_MAX >> (64 - bits);
    period = p.limits.timestampPeriod * 1e-6;
    VkQueryPoolCreateInfo create{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
    create.queryType = VK_QUERY_TYPE_TIMESTAMP;
    create.queryCount = 16;
    check_vk_result(vkCreateQueryPool(g_Device, &create, nullptr, &queries));
  }
  auto a = w->AttachmentDesc;
  a.format = w->SurfaceFormat.format;
  a.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
  a.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  VkAttachmentReference ref{0, a.initialLayout};
  VkSubpassDescription sub{};
  sub.colorAttachmentCount = 1;
  sub.pColorAttachments = &ref;
  VkSubpassDependency dep{VK_SUBPASS_EXTERNAL,
                          0,
                          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                          0,
                          VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                          0};
  VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
  rp.attachmentCount = 1;
  rp.pAttachments = &a;
  rp.subpassCount = 1;
  rp.pSubpasses = &sub;
  rp.dependencyCount = 1;
  rp.pDependencies = &dep;
  check_vk_result(vkCreateRenderPass(g_Device, &rp, nullptr, &resumePass));
  optics =
      std::make_unique<MacUI::GlassRenderer>(g_PhysicalDevice, g_Device, resumePass, a.format);
}
void submitGlass(const ImDrawList *, const ImDrawCmd *cmd) {
  auto &w = g_MainWindowData;
  auto &f = w.Frames[w.FrameIndex];
  auto cb = f.CommandBuffer;
  vkCmdEndRenderPass(cb);
  MacUI::Glass g;
  memcpy(&g, cmd->UserCallbackData, sizeof g);
  VkExtent2D extent{uint32_t(w.Width), uint32_t(w.Height)};
  optics->draw(cb, scene[w.FrameIndex].image, extent, g, w.FrameIndex, glassIndex++,
               scene[w.FrameIndex].fb);
  VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
  barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
  barrier.dstAccessMask =
      VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
  vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                       VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 1, &barrier, 0,
                       nullptr, 0, nullptr);
  VkRenderPassBeginInfo b{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
  b.renderPass = resumePass;
  b.framebuffer = scene[w.FrameIndex].fb;
  b.renderArea.extent = extent;
  vkCmdBeginRenderPass(cb, &b, VK_SUBPASS_CONTENTS_INLINE);
}
static void startFrame(VkCommandBuffer cb, uint32_t i) {
  glassIndex = 0;
  if (!queries)
    return;
  if (written[i]) {
    uint64_t t[2];
    if (vkGetQueryPoolResults(g_Device, queries, 2 * i, 2, sizeof t, t, 8,
                              VK_QUERY_RESULT_64_BIT) == VK_SUCCESS) {
      app.gpu = ((t[1] - t[0]) & mask) * period;
      if (app.limit && app.frame > 20)
        samples.push_back(app.gpu);
    }
  }
  vkCmdResetQueryPool(cb, queries, i * 2, 2);
  vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queries, i * 2);
  written[i] = true;
}
static void createReadback(size_t bytes) {
  VkBufferCreateInfo b{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
  b.size = bytes;
  b.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  check_vk_result(vkCreateBuffer(g_Device, &b, nullptr, &captureBuffer));
  VkMemoryRequirements req;
  vkGetBufferMemoryRequirements(g_Device, captureBuffer, &req);
  VkPhysicalDeviceMemoryProperties props;
  vkGetPhysicalDeviceMemoryProperties(g_PhysicalDevice, &props);
  VkMemoryAllocateInfo m{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
  m.allocationSize = req.size;
  auto flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
  for (; m.memoryTypeIndex < props.memoryTypeCount; m.memoryTypeIndex++) {
    auto i = m.memoryTypeIndex;
    if ((req.memoryTypeBits & (1u << i)) &&
        (props.memoryTypes[i].propertyFlags & flags) == flags)
      break;
  }
  if (m.memoryTypeIndex == props.memoryTypeCount)
    throw std::runtime_error("No coherent staging memory");
  check_vk_result(vkAllocateMemory(g_Device, &m, nullptr, &readMemory));
  check_vk_result(vkBindBufferMemory(g_Device, captureBuffer, readMemory, 0));
}
static void finishFrame(ImGui_ImplVulkanH_Window *w, ImGui_ImplVulkanH_Frame *f) {
  auto cb = f->CommandBuffer;
  auto &src = scene[w->FrameIndex];
  VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  b.image = src.image;
  b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
  b.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
  b.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
  vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                       VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
  b.image = f->Backbuffer;
  b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
  b.srcAccessMask = 0;
  b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
  vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0,
                       nullptr, 0, nullptr, 1, &b);
  VkImageCopy c{};
  c.srcSubresource = c.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
  c.extent = {src.extent.width, src.extent.height, 1};
  vkCmdCopyImage(cb, src.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, b.image, b.newLayout, 1,
                 &c);
  b.oldLayout = b.newLayout;
  b.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
  b.srcAccessMask = b.dstAccessMask;
  b.dstAccessMask = 0;
  vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                       0, 0, nullptr, 0, nullptr, 1, &b);
  if (queries)
    vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queries,
                        w->FrameIndex * 2 + 1);
  capturing = !app.output.empty() && app.frame == app.limit;
  if (capturing) {
    createReadback(size_t(w->Width) * w->Height * 4);
    VkBufferImageCopy r{};
    r.imageSubresource = c.srcSubresource;
    r.imageExtent = c.extent;
    vkCmdCopyImageToBuffer(cb, src.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, captureBuffer,
                           1, &r);
  }
}
static void saveResults(ImGui_ImplVulkanH_Window *w) {
  if (capturing) {
    png_image png{};
    png.version = PNG_IMAGE_VERSION;
    png.width = w->Width;
    png.height = w->Height;
    png.format = PNG_FORMAT_RGBA;
    void *mapped;
    check_vk_result(vkMapMemory(g_Device, readMemory, 0, VK_WHOLE_SIZE, 0, &mapped));
    auto data = (unsigned char *)mapped;
    if (w->SurfaceFormat.format == VK_FORMAT_B8G8R8A8_UNORM)
      for (size_t i = 0; i < PNG_IMAGE_SIZE(png); i += 4)
        std::swap(data[i], data[i + 2]);
    if (!png_image_write_to_file(&png, app.output.c_str(), 0, data, 0, nullptr))
      throw std::runtime_error(png.message);
    vkUnmapMemory(g_Device, readMemory);
    vkDestroyBuffer(g_Device, captureBuffer, nullptr);
    vkFreeMemory(g_Device, readMemory, nullptr);
  }
  if (app.limit) {
    printf("%s %dx%d %d frames, %.2f ImGui FPS, GPU samples %zu", app.device.c_str(), w->Width,
           w->Height, app.frame, ImGui::GetIO().Framerate, samples.size());
    if (samples.size()) {
      std::sort(samples.begin(), samples.end());
      printf(" median %.4f ms p95 %.4f ms", samples[samples.size() / 2],
             samples[samples.size() * 95 / 100]);
    }
    puts("");
  }
}
static void shutdownPasses() {
  for (auto &target : scene)
    target.release();
  optics.reset();
  vkDestroyRenderPass(g_Device, resumePass, nullptr);
  vkDestroyQueryPool(g_Device, queries, nullptr);
}
