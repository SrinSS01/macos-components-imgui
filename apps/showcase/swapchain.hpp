#pragma once
// Isolate non-header backend calls at Dear ImGui e0a2f6d. The compound
// CreateOrResizeWindow helper transitions every image before acquisition.
// Our presentation pass instead transitions only the acquired image.
void ImGui_ImplVulkanH_CreateWindowSwapChain(VkPhysicalDevice, VkDevice,
                                             ImGui_ImplVulkanH_Window *,
                                             const VkAllocationCallbacks *, int, int, uint32_t,
                                             VkImageUsageFlags);
void ImGui_ImplVulkanH_CreateWindowCommandBuffers(VkPhysicalDevice, VkDevice,
                                                  ImGui_ImplVulkanH_Window *, uint32_t,
                                                  const VkAllocationCallbacks *);
static void resizeSwapchain(ImGui_ImplVulkanH_Window *w, int width, int height) {
  ImGui_ImplVulkanH_CreateWindowSwapChain(g_PhysicalDevice, g_Device, w, g_Allocator, width,
                                          height, g_MinImageCount,
                                          VK_IMAGE_USAGE_TRANSFER_DST_BIT);
  ImGui_ImplVulkanH_CreateWindowCommandBuffers(g_PhysicalDevice, g_Device, w, g_QueueFamily,
                                               g_Allocator);
  w->SemaphoreIndex = 0;
}
