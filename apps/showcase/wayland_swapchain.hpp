#pragma once
#include <algorithm>
#include <vector>

// The pinned ImGui swapchain helper selects OPAQUE before INHERIT and cannot
// request compositor alpha. Only Wayland needs a transparent presentation target.
// Scene owns the actual framebuffer, so these images need only TRANSFER_DST.
static VkCompositeAlphaFlagBitsKHR waylandAlpha{};
static void createWaylandSwapchain(ImGui_ImplVulkanH_Window *w, int width, int height) {
  VkSurfaceCapabilitiesKHR caps{};
  check_vk_result(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g_PhysicalDevice, w->Surface, &caps));
  VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
  info.surface = w->Surface;
  info.minImageCount = std::max(g_MinImageCount, caps.minImageCount);
  if (caps.maxImageCount)
    info.minImageCount = std::min(info.minImageCount, caps.maxImageCount);
  info.imageFormat = w->SurfaceFormat.format;
  info.imageColorSpace = w->SurfaceFormat.colorSpace;
  info.imageExtent = caps.currentExtent;
  if (info.imageExtent.width == UINT32_MAX) {
    info.imageExtent.width = std::clamp(uint32_t(width), caps.minImageExtent.width,
                                        caps.maxImageExtent.width);
    info.imageExtent.height = std::clamp(uint32_t(height), caps.minImageExtent.height,
                                         caps.maxImageExtent.height);
  }
  info.imageArrayLayers = 1;
  info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  info.preTransform = caps.currentTransform;
  info.compositeAlpha = waylandAlpha;
  info.presentMode = w->PresentMode;
  info.clipped = VK_TRUE;
  info.oldSwapchain = w->Swapchain;
  VkSwapchainKHR next{};
  check_vk_result(vkCreateSwapchainKHR(g_Device, &info, g_Allocator, &next));
  // This backend revision leaves the caller's VkSurfaceKHR intact.
  if (w->Swapchain)
    ImGui_ImplVulkanH_DestroyWindow(g_Instance, g_Device, w, g_Allocator);
  w->Swapchain = next;
  w->Width = int(info.imageExtent.width);
  w->Height = int(info.imageExtent.height);
  check_vk_result(vkGetSwapchainImagesKHR(g_Device, next, &w->ImageCount, nullptr));
  std::vector<VkImage> images(w->ImageCount);
  check_vk_result(vkGetSwapchainImagesKHR(g_Device, next, &w->ImageCount, images.data()));
  w->SemaphoreCount = w->ImageCount + 1;
  w->FrameSemaphores.resize(int(w->SemaphoreCount), ImGui_ImplVulkanH_FrameSemaphores{});
  w->Frames.resize(int(w->ImageCount), ImGui_ImplVulkanH_Frame{});
  for (uint32_t i = 0; i < w->ImageCount; ++i)
    w->Frames[i].Backbuffer = images[i];
  auto attachment = w->AttachmentDesc;
  attachment.format = info.imageFormat;
  w->RenderPass = createScenePass(attachment);
}
