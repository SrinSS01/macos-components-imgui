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
static VkRenderPass createScenePass(VkAttachmentDescription a) {
  VkRenderPass pass;
  VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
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
  check_vk_result(vkCreateRenderPass(g_Device, &rp, nullptr, &pass));
  return pass;
}

#ifdef SDL_PLATFORM_LINUX
#include "wayland_swapchain.hpp"
#include "wayland_mask.hpp"
#endif
static void resizeSwapchain(ImGui_ImplVulkanH_Window *w, int width, int height) {
#ifdef SDL_PLATFORM_LINUX
  if (waylandAlpha)
    createWaylandSwapchain(w, width, height);
  else
#endif
    ImGui_ImplVulkanH_CreateWindowSwapChain(g_PhysicalDevice, g_Device, w, g_Allocator, width,
                                            height, g_MinImageCount,
                                            VK_IMAGE_USAGE_TRANSFER_DST_BIT);
  ImGui_ImplVulkanH_CreateWindowCommandBuffers(g_PhysicalDevice, g_Device, w, g_QueueFamily,
                                               g_Allocator);
  w->SemaphoreIndex = 0;
}
