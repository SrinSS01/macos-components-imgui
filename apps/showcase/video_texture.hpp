#pragma once
#include <cstring>
#include <utility>

// Single graphics queue. ImGui needs the descriptor while building the frame,
// before swapchain acquisition identifies the next reusable staging slot.
namespace {
VkDeviceMemory videoMemory(VkMemoryRequirements req, VkMemoryPropertyFlags flags) {
  VkPhysicalDeviceMemoryProperties props;
  vkGetPhysicalDeviceMemoryProperties(g_PhysicalDevice, &props);
  for (uint32_t i = 0; i < props.memoryTypeCount; i++) {
    if ((req.memoryTypeBits & (1u << i)) &&
        (props.memoryTypes[i].propertyFlags & flags) == flags) {
      VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
      alloc.allocationSize = req.size;
      alloc.memoryTypeIndex = i;
      VkDeviceMemory memory{};
      check_vk_result(vkAllocateMemory(g_Device, &alloc, nullptr, &memory));
      return memory;
    }
  }
  throw std::runtime_error("No compatible video memory type");
}

struct VideoStaging {
  VkBuffer buffer{};
  VkDeviceMemory memory{};
  void *mapped{};

  void prepare(VkDeviceSize bytes) {
    if (buffer)
      return;
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = bytes;
    info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    check_vk_result(vkCreateBuffer(g_Device, &info, nullptr, &buffer));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(g_Device, buffer, &req);
    memory = videoMemory(req, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                  VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    check_vk_result(vkBindBufferMemory(g_Device, buffer, memory, 0));
    check_vk_result(vkMapMemory(g_Device, memory, 0, bytes, 0, &mapped));
  }

  void release() {
    if (mapped)
      vkUnmapMemory(g_Device, memory);
    vkDestroyBuffer(g_Device, buffer, nullptr);
    vkFreeMemory(g_Device, memory, nullptr);
  }
};

struct VideoTexture {
  VkImage image{};
  VkDeviceMemory memory{};
  VkImageView view{};
  VkDescriptorSet descriptor{};
  VkExtent3D extent{};
  VideoStaging pending, submitted[IM_ARRAYSIZE(scene)];
  bool dirty{};

  void create(uint32_t w, uint32_t h) {
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(g_PhysicalDevice, &props);
    if (std::max(w, h) > props.limits.maxImageDimension2D)
      throw std::runtime_error("Video exceeds the maximum Vulkan texture size");
    extent = {w, h, 1};
    VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = VK_FORMAT_R8G8B8A8_UNORM; // Already encoded like the scene attachment.
    info.extent = extent;
    info.mipLevels = info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    check_vk_result(vkCreateImage(g_Device, &info, nullptr, &image));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(g_Device, image, &req);
    memory = videoMemory(req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    check_vk_result(vkBindImageMemory(g_Device, image, memory, 0));
    VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    v.image = image;
    v.viewType = VK_IMAGE_VIEW_TYPE_2D;
    v.format = info.format;
    v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    check_vk_result(vkCreateImageView(g_Device, &v, nullptr, &view));
    descriptor = ImGui_ImplVulkan_AddTexture(view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  }
} video;
} // namespace

// Call after draining submissions and before shutting down the ImGui renderer.
static void releaseVideoTexture() {
  if (video.descriptor)
    ImGui_ImplVulkan_RemoveTexture(video.descriptor);
  video.pending.release();
  for (auto &slot : video.submitted)
    slot.release();
  vkDestroyImageView(g_Device, video.view, nullptr);
  vkDestroyImage(g_Device, video.image, nullptr);
  vkFreeMemory(g_Device, video.memory, nullptr);
  video = {};
}

// One source per frame. A null pointer retains the last frame, including
// a pending upload if acquisition was skipped during a swapchain rebuild.
ImTextureID videoTexture(const unsigned char *rgba, int width, int height) {
  if (rgba && width > 0 && height > 0) {
    if (video.extent.width != uint32_t(width) || video.extent.height != uint32_t(height)) {
      if (video.image) {
        check_vk_result(vkQueueWaitIdle(g_Queue));
        releaseVideoTexture();
      }
      video.create(width, height);
    }
    const size_t bytes = size_t(width) * height * 4;
    video.pending.prepare(bytes);
    std::memcpy(video.pending.mapped, rgba, bytes);
    video.dirty = true;
  }
  return video.descriptor ? (ImTextureID)video.descriptor : ImTextureID_Invalid;
}

static void uploadVideo(VkCommandBuffer cb, uint32_t acquiredIndex) {
  if (!video.dirty)
    return;
  // The host just waited the fence for acquiredIndex. Its old buffer is now
  // safe to write, while the new one stays owned by this submission.
  auto &slot = video.submitted[acquiredIndex];
  std::swap(slot, video.pending);
  VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  b.image = video.image;
  b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  // Discard the old raster, but wait for prior sampling or a clipped upload.
  b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
  b.srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
  b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
  vkCmdPipelineBarrier(cb,
                       VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
                       VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
  VkBufferImageCopy copy{};
  copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
  copy.imageExtent = video.extent;
  vkCmdCopyBufferToImage(cb, slot.buffer, video.image, b.newLayout, 1, &copy);
  b.oldLayout = b.newLayout;
  b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
  b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
  vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT,
                       VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
  video.dirty = false;
}
