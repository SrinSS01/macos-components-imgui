// One scene per fence-protected slot. Swapchain images are presentation destinations only.
struct Scene {
  VkImage image{};
  VkDeviceMemory memory{};
  VkImageView view{};
  VkFramebuffer fb{};
  VkExtent2D extent{};
  void release() {
    vkDestroyFramebuffer(g_Device, fb, nullptr);
    vkDestroyImageView(g_Device, view, nullptr);
    vkDestroyImage(g_Device, image, nullptr);
    vkFreeMemory(g_Device, memory, nullptr);
    *this = {};
  }
  void prepare(const ImGui_ImplVulkanH_Window &w) {
    if (extent.width == w.Width && extent.height == w.Height)
      return;
    release();
    extent = {uint32_t(w.Width), uint32_t(w.Height)};
    VkImageCreateInfo i{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    i.imageType = VK_IMAGE_TYPE_2D;
    i.format = w.SurfaceFormat.format;
    i.flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
    i.extent = {extent.width, extent.height, 1};
    i.mipLevels = i.arrayLayers = 1;
    i.samples = VK_SAMPLE_COUNT_1_BIT;
    i.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    check_vk_result(vkCreateImage(g_Device, &i, nullptr, &image));
    VkMemoryRequirements requirements;
    vkGetImageMemoryRequirements(g_Device, image, &requirements);
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(g_PhysicalDevice, &props);
    VkMemoryAllocateInfo m{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    m.allocationSize = requirements.size;
    for (; m.memoryTypeIndex < props.memoryTypeCount; m.memoryTypeIndex++) {
      auto n = m.memoryTypeIndex;
      if ((requirements.memoryTypeBits & (1u << n)) &&
          (props.memoryTypes[n].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))
        break;
    }
    if (m.memoryTypeIndex >= props.memoryTypeCount)
      throw std::runtime_error("No device memory");
    check_vk_result(vkAllocateMemory(g_Device, &m, nullptr, &memory));
    check_vk_result(vkBindImageMemory(g_Device, image, memory, 0));
    VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    v.image = image;
    v.format = i.format;
    v.viewType = VK_IMAGE_VIEW_TYPE_2D;
    v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    check_vk_result(vkCreateImageView(g_Device, &v, nullptr, &view));
    VkFramebufferCreateInfo f{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    f.renderPass = w.RenderPass;
    f.attachmentCount = 1;
    f.pAttachments = &view;
    f.width = extent.width;
    f.height = extent.height;
    f.layers = 1;
    check_vk_result(vkCreateFramebuffer(g_Device, &f, nullptr, &fb));
  }
};
static Scene scene[8];
