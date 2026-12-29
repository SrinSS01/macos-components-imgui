#include <macui/typography.hpp>
// SDL3 and Vulkan bootstrap adapted from Dear ImGui example_sdl3_vulkan (LICENSE.imgui).
#include "imgui.h"
#include "misc/freetype/imgui_freetype.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_vulkan.h"
#include <stdexcept>
#include <charconv>
#include <sstream>
#include <stdio.h>  // printf, fprintf
#include <stdlib.h> // abort
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

// This example doesn't compile with Emscripten yet! Awaiting SDL3 support.
#ifdef __EMSCRIPTEN__
#include "../libs/emscripten/emscripten_mainloop_stub.h"
#endif

// Volk headers
#ifdef IMGUI_IMPL_VULKAN_USE_VOLK
#define VOLK_IMPLEMENTATION
#include <volk.h>
#endif

// #define APP_USE_UNLIMITED_FRAME_RATE
#ifdef MACUI_VALIDATION
#define APP_USE_VULKAN_DEBUG_REPORT
static VkDebugReportCallbackEXT g_DebugReport = VK_NULL_HANDLE;
#endif

// Data
static VkAllocationCallbacks *g_Allocator = nullptr;
static VkInstance g_Instance = VK_NULL_HANDLE;
static VkPhysicalDevice g_PhysicalDevice = VK_NULL_HANDLE;
static VkDevice g_Device = VK_NULL_HANDLE;
static uint32_t g_QueueFamily = (uint32_t)-1;
static VkQueue g_Queue = VK_NULL_HANDLE;
static VkPipelineCache g_PipelineCache = VK_NULL_HANDLE;
static VkDescriptorPool g_DescriptorPool = VK_NULL_HANDLE;

static ImGui_ImplVulkanH_Window g_MainWindowData;
static uint32_t g_MinImageCount = 2;
static bool g_SwapChainRebuild = false;

static void check_vk_result(VkResult err) {
  if (err == VK_SUCCESS)
    return;
  fprintf(stderr, "[vulkan] Error: VkResult = %d\n", err);
  if (err < 0)
    abort();
}

#ifdef APP_USE_VULKAN_DEBUG_REPORT
static VKAPI_ATTR VkBool32 VKAPI_CALL debug_report(VkDebugReportFlagsEXT flags,
                                                   VkDebugReportObjectTypeEXT objectType,
                                                   uint64_t object, size_t location,
                                                   int32_t messageCode,
                                                   const char *pLayerPrefix,
                                                   const char *pMessage, void *pUserData) {
  (void)flags;
  (void)object;
  (void)location;
  (void)messageCode;
  (void)pUserData;
  (void)pLayerPrefix; // Unused arguments
  fprintf(stderr, "[vulkan] Debug report from ObjectType: %i\nMessage: %s\n\n", objectType,
          pMessage);
  return VK_FALSE;
}
#endif // APP_USE_VULKAN_DEBUG_REPORT

static bool IsExtensionAvailable(const ImVector<VkExtensionProperties> &properties,
                                 const char *extension) {
  for (const VkExtensionProperties &p : properties)
    if (strcmp(p.extensionName, extension) == 0)
      return true;
  return false;
}

static void SetupVulkan(ImVector<const char *> instance_extensions) {
  VkResult err;
#ifdef IMGUI_IMPL_VULKAN_USE_VOLK
  volkInitialize();
#endif

  // Create Vulkan Instance
  {
    VkApplicationInfo application{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    application.apiVersion = VK_API_VERSION_1_1;
    application.pApplicationName = "MacUI";
    VkInstanceCreateInfo create_info = {};
    create_info.pApplicationInfo = &application;
    create_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;

    // Enumerate available extensions
    uint32_t properties_count;
    ImVector<VkExtensionProperties> properties;
    vkEnumerateInstanceExtensionProperties(nullptr, &properties_count, nullptr);
    properties.resize(properties_count);
    err = vkEnumerateInstanceExtensionProperties(nullptr, &properties_count, properties.Data);
    check_vk_result(err);

    // Enable required extensions
    if (IsExtensionAvailable(properties,
                             VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME))
      instance_extensions.push_back(VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME);
#ifdef VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME
    if (IsExtensionAvailable(properties, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME)) {
      instance_extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
      create_info.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
    }
#endif

    // Enabling validation layers
#ifdef APP_USE_VULKAN_DEBUG_REPORT
    const char *layers[] = {"VK_LAYER_KHRONOS_validation"};
    create_info.enabledLayerCount = 1;
    create_info.ppEnabledLayerNames = layers;
    instance_extensions.push_back("VK_EXT_debug_report");
#endif

    // Create Vulkan Instance
    create_info.enabledExtensionCount = (uint32_t)instance_extensions.Size;
    create_info.ppEnabledExtensionNames = instance_extensions.Data;
    err = vkCreateInstance(&create_info, g_Allocator, &g_Instance);
    check_vk_result(err);
#ifdef IMGUI_IMPL_VULKAN_USE_VOLK
    volkLoadInstance(g_Instance);
#endif

    // Setup the debug report callback
#ifdef APP_USE_VULKAN_DEBUG_REPORT
    auto f_vkCreateDebugReportCallbackEXT =
        (PFN_vkCreateDebugReportCallbackEXT)vkGetInstanceProcAddr(
            g_Instance, "vkCreateDebugReportCallbackEXT");
    IM_ASSERT(f_vkCreateDebugReportCallbackEXT != nullptr);
    VkDebugReportCallbackCreateInfoEXT debug_report_ci = {};
    debug_report_ci.sType = VK_STRUCTURE_TYPE_DEBUG_REPORT_CALLBACK_CREATE_INFO_EXT;
    debug_report_ci.flags = VK_DEBUG_REPORT_ERROR_BIT_EXT | VK_DEBUG_REPORT_WARNING_BIT_EXT |
                            VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT;
    debug_report_ci.pfnCallback = debug_report;
    debug_report_ci.pUserData = nullptr;
    err = f_vkCreateDebugReportCallbackEXT(g_Instance, &debug_report_ci, g_Allocator,
                                           &g_DebugReport);
    check_vk_result(err);
#endif
  }

  // Select Physical Device (GPU)
  g_PhysicalDevice = ImGui_ImplVulkanH_SelectPhysicalDevice(g_Instance);
  IM_ASSERT(g_PhysicalDevice != VK_NULL_HANDLE);

  // Select graphics queue family
  g_QueueFamily = ImGui_ImplVulkanH_SelectQueueFamilyIndex(g_PhysicalDevice);
  IM_ASSERT(g_QueueFamily != (uint32_t)-1);

  // Create Logical Device (with 1 queue)
  {
    ImVector<const char *> device_extensions;
    device_extensions.push_back("VK_KHR_swapchain");

    // Enumerate physical device extension
    uint32_t properties_count;
    ImVector<VkExtensionProperties> properties;
    vkEnumerateDeviceExtensionProperties(g_PhysicalDevice, nullptr, &properties_count, nullptr);
    properties.resize(properties_count);
    vkEnumerateDeviceExtensionProperties(g_PhysicalDevice, nullptr, &properties_count,
                                         properties.Data);
    if (IsExtensionAvailable(properties, "VK_KHR_portability_subset"))
      device_extensions.push_back("VK_KHR_portability_subset");

    const float queue_priority[] = {1.0f};
    VkDeviceQueueCreateInfo queue_info[1] = {};
    queue_info[0].sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queue_info[0].queueFamilyIndex = g_QueueFamily;
    queue_info[0].queueCount = 1;
    queue_info[0].pQueuePriorities = queue_priority;
    VkDeviceCreateInfo create_info = {};
    create_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    create_info.queueCreateInfoCount = sizeof(queue_info) / sizeof(queue_info[0]);
    create_info.pQueueCreateInfos = queue_info;
    create_info.enabledExtensionCount = (uint32_t)device_extensions.Size;
    create_info.ppEnabledExtensionNames = device_extensions.Data;
    err = vkCreateDevice(g_PhysicalDevice, &create_info, g_Allocator, &g_Device);
    check_vk_result(err);
    vkGetDeviceQueue(g_Device, g_QueueFamily, 0, &g_Queue);
  }

  VkPipelineCacheCreateInfo pc{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
  check_vk_result(vkCreatePipelineCache(g_Device, &pc, nullptr, &g_PipelineCache));
  // Create Descriptor Pool
  // If you wish to load e.g. additional textures you may need to alter pools sizes and maxSets.
  {
    VkDescriptorPoolSize pool_sizes[] = {
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE + 1},
        {VK_DESCRIPTOR_TYPE_SAMPLER, IMGUI_IMPL_VULKAN_MINIMUM_SAMPLER_POOL_SIZE},
    };
    VkDescriptorPoolCreateInfo pool_info = {};
    pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool_info.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    pool_info.maxSets = 0;
    for (VkDescriptorPoolSize &pool_size : pool_sizes)
      pool_info.maxSets += pool_size.descriptorCount;
    pool_info.poolSizeCount = (uint32_t)IM_COUNTOF(pool_sizes);
    pool_info.pPoolSizes = pool_sizes;
    err = vkCreateDescriptorPool(g_Device, &pool_info, g_Allocator, &g_DescriptorPool);
    check_vk_result(err);
  }
}

// All the ImGui_ImplVulkanH_XXX structures/functions are optional helpers used by the demo.
// Your real engine/app may not use them.
#include "swapchain.hpp"
static void SetupVulkanWindow(ImGui_ImplVulkanH_Window *wd, VkSurfaceKHR surface, int width,
                              int height) {
  // Check for WSI support
  VkBool32 res;
  vkGetPhysicalDeviceSurfaceSupportKHR(g_PhysicalDevice, g_QueueFamily, surface, &res);
  if (res != VK_TRUE) {
    fprintf(stderr, "Error no WSI support on physical device 0\n");
    exit(-1);
  }

  // Select Surface Format
  const VkFormat requestSurfaceImageFormat[] = {VK_FORMAT_B8G8R8A8_UNORM,
                                                VK_FORMAT_R8G8B8A8_UNORM};
  const VkColorSpaceKHR requestSurfaceColorSpace = VK_COLORSPACE_SRGB_NONLINEAR_KHR;
  wd->Surface = surface;
  wd->SurfaceFormat = ImGui_ImplVulkanH_SelectSurfaceFormat(
      g_PhysicalDevice, wd->Surface, requestSurfaceImageFormat,
      (size_t)IM_COUNTOF(requestSurfaceImageFormat), requestSurfaceColorSpace);

  if (wd->SurfaceFormat.colorSpace != requestSurfaceColorSpace ||
      (wd->SurfaceFormat.format != VK_FORMAT_B8G8R8A8_UNORM &&
       wd->SurfaceFormat.format != VK_FORMAT_R8G8B8A8_UNORM))
    throw std::runtime_error("An sRGB nonlinear BGRA8 or RGBA8 UNORM surface is required");
  // Select Present Mode
#ifdef APP_USE_UNLIMITED_FRAME_RATE
  VkPresentModeKHR present_modes[] = {VK_PRESENT_MODE_MAILBOX_KHR,
                                      VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_FIFO_KHR};
#else
  VkPresentModeKHR present_modes[] = {VK_PRESENT_MODE_FIFO_KHR};
#endif
  wd->PresentMode = ImGui_ImplVulkanH_SelectPresentMode(
      g_PhysicalDevice, wd->Surface, &present_modes[0], IM_COUNTOF(present_modes));
  // printf("[vulkan] Selected PresentMode = %d\n", wd->PresentMode);

  // Create SwapChain, RenderPass, Framebuffer, etc.
  IM_ASSERT(g_MinImageCount >= 2);
  resizeSwapchain(wd, width, height);
}

static void CleanupVulkan() {
  vkDestroyDescriptorPool(g_Device, g_DescriptorPool, g_Allocator);

#ifdef APP_USE_VULKAN_DEBUG_REPORT
  // Remove the debug report callback
  auto f_vkDestroyDebugReportCallbackEXT =
      (PFN_vkDestroyDebugReportCallbackEXT)vkGetInstanceProcAddr(
          g_Instance, "vkDestroyDebugReportCallbackEXT");
  f_vkDestroyDebugReportCallbackEXT(g_Instance, g_DebugReport, g_Allocator);
#endif // APP_USE_VULKAN_DEBUG_REPORT

  vkDestroyPipelineCache(g_Device, g_PipelineCache, nullptr);
  vkDestroyDevice(g_Device, g_Allocator);
  vkDestroyInstance(g_Instance, g_Allocator);
}

static void CleanupVulkanWindow(ImGui_ImplVulkanH_Window *wd) {
  ImGui_ImplVulkanH_DestroyWindow(g_Instance, g_Device, wd, g_Allocator);
  vkDestroySurfaceKHR(g_Instance, wd->Surface, g_Allocator);
}

#include "passes.hpp"
static void FrameRender(ImGui_ImplVulkanH_Window *wd, ImDrawData *draw_data) {
  VkSemaphore image_acquired_semaphore =
      wd->FrameSemaphores[wd->SemaphoreIndex].ImageAcquiredSemaphore;

  VkResult err =
      vkAcquireNextImageKHR(g_Device, wd->Swapchain, UINT64_MAX, image_acquired_semaphore,
                            VK_NULL_HANDLE, &wd->FrameIndex);
  if (err == VK_ERROR_OUT_OF_DATE_KHR || err == VK_SUBOPTIMAL_KHR)
    g_SwapChainRebuild = true;
  if (err == VK_ERROR_OUT_OF_DATE_KHR)
    return;
  if (err != VK_SUBOPTIMAL_KHR)
    check_vk_result(err);

  VkSemaphore render_complete_semaphore =
      wd->FrameSemaphores[wd->FrameIndex].RenderCompleteSemaphore;
  ImGui_ImplVulkanH_Frame *fd = &wd->Frames[wd->FrameIndex];
  {
    err = vkWaitForFences(g_Device, 1, &fd->Fence, VK_TRUE,
                          UINT64_MAX); // wait indefinitely instead of periodically checking
    check_vk_result(err);

    err = vkResetFences(g_Device, 1, &fd->Fence);
    check_vk_result(err);
  }
  {
    err = vkResetCommandPool(g_Device, fd->CommandPool, 0);
    check_vk_result(err);
    VkCommandBufferBeginInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    info.flags |= VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    err = vkBeginCommandBuffer(fd->CommandBuffer, &info);
    check_vk_result(err);
  }
  {
    startFrame(fd->CommandBuffer, wd->FrameIndex);
    uploadVideo(fd->CommandBuffer, wd->FrameIndex);
    VkRenderPassBeginInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    info.renderPass = wd->RenderPass;
    scene[wd->FrameIndex].prepare(*wd);
    info.framebuffer = scene[wd->FrameIndex].fb;
    info.renderArea.extent.width = wd->Width;
    info.renderArea.extent.height = wd->Height;
    info.clearValueCount = 1;
    info.pClearValues = &wd->ClearValue;
    vkCmdBeginRenderPass(fd->CommandBuffer, &info, VK_SUBPASS_CONTENTS_INLINE);
  }

  // Record dear imgui primitives into command buffer
  ImGui_ImplVulkan_RenderDrawData(draw_data, fd->CommandBuffer);
#ifdef SDL_PLATFORM_LINUX
  waylandMask.apply(fd->CommandBuffer, scene[wd->FrameIndex].extent);
#endif

  // Submit command buffer
  vkCmdEndRenderPass(fd->CommandBuffer);
  finishFrame(wd, fd);
  {
    VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    info.waitSemaphoreCount = 1;
    info.pWaitSemaphores = &image_acquired_semaphore;
    info.pWaitDstStageMask = &wait_stage;
    info.commandBufferCount = 1;
    info.pCommandBuffers = &fd->CommandBuffer;
    info.signalSemaphoreCount = 1;
    info.pSignalSemaphores = &render_complete_semaphore;

    err = vkEndCommandBuffer(fd->CommandBuffer);
    check_vk_result(err);
    err = vkQueueSubmit(g_Queue, 1, &info, fd->Fence);
    check_vk_result(err);
  }
}

static void FramePresent(ImGui_ImplVulkanH_Window *wd) {
  if (g_SwapChainRebuild)
    return;
  VkSemaphore render_complete_semaphore =
      wd->FrameSemaphores[wd->FrameIndex].RenderCompleteSemaphore;
  VkPresentInfoKHR info = {};
  info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
  info.waitSemaphoreCount = 1;
  info.pWaitSemaphores = &render_complete_semaphore;
  info.swapchainCount = 1;
  info.pSwapchains = &wd->Swapchain;
  info.pImageIndices = &wd->FrameIndex;
  VkResult err = vkQueuePresentKHR(g_Queue, &info);
  if (err == VK_ERROR_OUT_OF_DATE_KHR || err == VK_SUBOPTIMAL_KHR)
    g_SwapChainRebuild = true;
  if (err == VK_ERROR_OUT_OF_DATE_KHR)
    return;
  if (err != VK_SUBOPTIMAL_KHR)
    check_vk_result(err);
  wd->SemaphoreIndex = (wd->SemaphoreIndex + 1) %
                       wd->SemaphoreCount; // Now we can use the next set of semaphores
}

#ifdef SDL_PLATFORM_MACOS
void styleMacWindow(SDL_Window *, bool rounded, bool dark);
#elif defined(SDL_PLATFORM_WINDOWS)
void styleWindowsWindow(SDL_Window *, bool fullscreen);
#elif defined(SDL_PLATFORM_LINUX)
float updateLinuxWindow(SDL_Window *, int framebufferWidth);
void releaseLinuxWindow();
#endif

// SDL reports hit-test positions in the same logical units as the dashboard.
static SDL_HitTestResult SDLCALL hitTest(SDL_Window *window, const SDL_Point *point, void *) {
  const auto flags = SDL_GetWindowFlags(window);
  if (app.expanded || (flags & SDL_WINDOW_FULLSCREEN))
    return SDL_HITTEST_NORMAL;
  const int x = point->x, y = point->y;
  if (!(flags & SDL_WINDOW_MAXIMIZED)) {
    int w, h;
    if (!SDL_GetWindowSize(window, &w, &h))
      return SDL_HITTEST_NORMAL;
    int border = 6;
#ifdef SDL_PLATFORM_LINUX
    // X11 can express a high-DPI window in physical pixels. Keep the
    // diagonal resize grips reachable inside the rounded bounding region.
    const float density = SDL_GetWindowPixelDensity(window);
    if (density > 0)
      border = std::max(border, int(std::lround(border * SDL_GetWindowDisplayScale(window) / density)));
#endif
    const bool left = x < border, right = x >= w - border;
    if (y < border)
      return left ? SDL_HITTEST_RESIZE_TOPLEFT : right ? SDL_HITTEST_RESIZE_TOPRIGHT
                                                       : SDL_HITTEST_RESIZE_TOP;
    if (y >= h - border)
      return left ? SDL_HITTEST_RESIZE_BOTTOMLEFT : right ? SDL_HITTEST_RESIZE_BOTTOMRIGHT
                                                          : SDL_HITTEST_RESIZE_BOTTOM;
    if (left || right)
      return left ? SDL_HITTEST_RESIZE_LEFT : SDL_HITTEST_RESIZE_RIGHT;
  }
  if (y >= App::dragHeight)
    return SDL_HITTEST_NORMAL;
  for (const auto &r : app.dragExclusions)
    if (x >= r.x && x < r.max().x && y >= r.y && y < r.max().y)
      return SDL_HITTEST_NORMAL;
  return SDL_HITTEST_DRAGGABLE;
}

static void configureFonts(ImFontAtlas *atlas) {
  const char *font = getenv("MACUI_FONT");
  if (!font || !*font) {
    MacUI::addDefaultFonts(atlas);
    return;
  }
  if (!std::ifstream(font))
    throw std::runtime_error("MACUI_FONT is unreadable. Unset it to use the default fonts.");
  MacUI::useOpticalSizes(atlas);
  ImFontConfig config;
  config.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_NoHinting | ImGuiFreeTypeLoaderFlags_Bitmap;
  for (int weight = 0; weight < 2; ++weight) {
    if (weight)
      config.FontLoaderFlags |= ImGuiFreeTypeLoaderFlags_Bold;
    if (!atlas->AddFontFromFileTTF(font, 13, &config))
      throw std::runtime_error("Invalid MACUI_FONT. Unset it to use the default fonts.");
  }
}

// Main code
int main(int argc, char **argv) {
  std::vector<App> jobs;
  bool hoverOnly = false;
  if (argc == 3 && std::string_view(argv[1]) == "--batch") {
    std::ifstream file(argv[2]);
    std::string row;
    while (std::getline(file, row)) {
      if (!row.empty() && row.back() == '\r')
        row.pop_back();
      std::istringstream line(row);
      App job;
      std::string count;
      if (!std::getline(line, job.sample, '\t') || !std::getline(line, count, '\t') ||
          !std::getline(line, job.output) || job.sample.empty() || job.output.empty() ||
          job.output.find('\t') != std::string::npos)
        return 2;
      auto result = std::from_chars(count.data(), count.data() + count.size(), job.limit);
      if (result.ec != std::errc() || result.ptr != count.data() + count.size() ||
          job.limit < 1)
        return 2;
      jobs.push_back(job);
    }
    if (jobs.empty() || !file.eof())
      return 2;
    app = jobs.front();
  } else
    for (int i = 1; i < argc; i++) {
      std::string opt = argv[i];
      if (i + 1 == argc)
        return 2;
      if (opt == "--sample")
        app.sample = argv[++i];
      else if (opt == "--output")
        app.output = argv[++i];
      else if (opt == "--video") {
        app.page = "14";
        app.videoPath = argv[++i];
      } else if (opt == "--player-reference") {
        app.playerReference = argv[++i];
        if (app.playerReference != "poster" && app.playerReference != "paused" &&
            app.playerReference != "playing" && app.playerReference != "tv" &&
            app.playerReference != "tv-wide")
          return 2;
        app.page = "14";
      } else if (opt == "--page")
        app.page = argv[++i];
      else if (opt == "--click")
        app.clicks.emplace_back(argv[++i]);
      else if (opt == "--hold" || opt == "--hover") {
        if (!app.hold.empty())
          return 2;
        app.hold = argv[++i];
        hoverOnly = opt == "--hover";
      } else if (opt == "--scroll-edge-offset") {
        std::string_view offset = argv[++i];
        auto [end, ec] = std::from_chars(offset.data(), offset.data() + offset.size(), app.edgeOffset);
        if (ec != std::errc{} || end != offset.data() + offset.size() || app.edgeOffset < 0 ||
            app.edgeOffset > 128)
          return 2;
      } else if (opt == "--sidebar-scroll") {
        std::string_view offset = argv[++i];
        auto [end, ec] = std::from_chars(offset.data(), offset.data() + offset.size(), app.sidebarScroll);
        if (ec != std::errc{} || end != offset.data() + offset.size() || app.sidebarScroll < 0)
          return 2;
      } else if (opt == "--sidebar-gap") {
        std::string_view gap = argv[++i];
        app.sidebarProbe = true;
        app.sidebarNeutral = gap == "neutral";
        if (!app.sidebarNeutral) {
          auto [end, ec] = std::from_chars(gap.data(), gap.data() + gap.size(), app.sidebarGap);
          if (ec != std::errc{} || end != gap.data() + gap.size())
            return 2;
        }
      } else if (opt == "--sidebar") {
        app.sidebarMode = argv[++i];
        if (app.sidebarMode != "open" && app.sidebarMode != "closed" &&
            app.sidebarMode != "collapse" && app.sidebarMode != "expand")
          return 2;
      } else if (opt == "--appearance") {
        app.appearance = argv[++i];
        if (app.appearance != "light" && app.appearance != "dark")
          return 2;
      } else if (opt == "--frames")
        app.limit = std::stoi(argv[++i]);
      else
        return 2;
    }
  if (!app.sample.empty() && (!app.sidebarMode.empty() || !app.appearance.empty()))
    return 2;
  if (!app.output.empty() && !app.limit)
    app.limit = 6;
  if (!app.hold.empty() && (!app.sample.empty() || app.limit < 3))
    return 2;
  // The release is rendered on frame four. Allow captures on that very frame.
  if (!app.clicks.empty() && (!app.sample.empty() ||
                              app.limit < int(app.clicks.size()) * App::clickFrames +
                                              (app.hold.empty() ? -1 : 3)))
    return 2;
  if (jobs.empty())
    jobs.push_back(app);
  bool fixture = !app.sample.empty();
  const bool reference = !app.playerReference.empty();
  if (app.sidebarScroll && (fixture || reference || app.sidebarProbe || app.edgeOffset >= 0))
    return 2;
  if (app.edgeOffset >= 0 && app.sidebarProbe)
    return 2;
  if ((app.sidebarProbe || app.edgeOffset >= 0) &&
      (fixture || reference || !app.limit || !app.sidebarMode.empty()))
    return 2;
  if (reference && (fixture || !app.limit || !app.videoPath.empty() || app.page != "14"))
    return 2;

  // Setup SDL
  // [If using SDL_MAIN_USE_CALLBACKS: all code below until the main loop starts would likely be
  // your SDL_AppInit() function]
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    printf("Error: SDL_Init(): %s\n", SDL_GetError());
    return 1;
  }

  // Create window with Vulkan graphics context
  SDL_WindowFlags flags = SDL_WINDOW_VULKAN | SDL_WINDOW_HIDDEN | SDL_WINDOW_BORDERLESS;
  if (!fixture && !reference)
    flags |= SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#ifdef SDL_PLATFORM_LINUX
  const auto *driver = SDL_GetCurrentVideoDriver();
  const bool wayland = !app.limit && driver && SDL_strcmp(driver, "wayland") == 0;
  if (wayland)
    flags |= SDL_WINDOW_TRANSPARENT;
#endif
  const bool wide = app.playerReference == "tv-wide";
  SDL_Window *window = SDL_CreateWindow("MacUI   /   Component Studio",
                                        fixture ? 320 : wide ? 1851 : reference ? 856 : 1140,
                                        fixture ? 160 : wide ? 1041 : reference ? 480 : 764, flags);
  if (window == nullptr) {
    printf("Error: SDL_CreateWindow(): %s\n", SDL_GetError());
    return 1;
  }

  ImVector<const char *> extensions;
  {
    uint32_t sdl_extensions_count = 0;
    const char *const *sdl_extensions = SDL_Vulkan_GetInstanceExtensions(&sdl_extensions_count);
    for (uint32_t n = 0; n < sdl_extensions_count; n++)
      extensions.push_back(sdl_extensions[n]);
  }
  SetupVulkan(extensions);

  // Create Window Surface
  VkSurfaceKHR surface;
  VkResult err;
  if (SDL_Vulkan_CreateSurface(window, g_Instance, g_Allocator, &surface) == 0) {
    printf("Failed to create Vulkan surface.\n");
    return 1;
  }

  // Create Framebuffers
  int w, h;
  SDL_GetWindowSizeInPixels(window, &w, &h);
  ImGui_ImplVulkanH_Window *wd = &g_MainWindowData;
  VkSurfaceCapabilitiesKHR cap;
  check_vk_result(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g_PhysicalDevice, surface, &cap));
  if (!(cap.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT))
    throw std::runtime_error("Swapchain must support transfer destination");
#ifdef SDL_PLATFORM_LINUX
  if (wayland) {
    if (cap.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR)
      waylandAlpha = VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
    else if (cap.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR)
      waylandAlpha = VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR;
    else
      SDL_Log("Wayland surface lacks compositor alpha. Keeping square corners.");
  }
#endif
  wd->AttachmentDesc.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  SetupVulkanWindow(wd, surface, w, h);
  if (!fixture && !reference)
    SDL_SetWindowMinimumSize(window, 960, 660);
  initPasses(wd);
  SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
#ifdef SDL_PLATFORM_MACOS
  bool rounded = true, dark = app.appearance == "dark";
  if (!app.limit)
    styleMacWindow(window, rounded, dark);
#elif defined(SDL_PLATFORM_WINDOWS)
  bool fullscreen = false;
  if (!app.limit)
    styleWindowsWindow(window, fullscreen);
#elif defined(SDL_PLATFORM_LINUX)
  if (waylandAlpha)
    waylandMask.init(wd->RenderPass, waylandAlpha == VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR);
#endif
  if (!app.limit) {
    if (!SDL_SetWindowHitTest(window, hitTest, nullptr))
      SDL_Log("Window drag and resize unavailable: %s", SDL_GetError());
    SDL_ShowWindow(window);
  }

  // Retain device, swapchain and scene allocations across captures, while
  // isolating keyboard focus, widget IDs, input and atlas state between jobs.
  for (auto &job : jobs) {
    job.device = app.device;
    app = job;
    app.nativeWindow = true;
    std::fill_n(written, 8, false);
    samples.clear();
    capturing = false;
    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // Enable Keyboard Controls

    io.IniFilename = nullptr;
    configureFonts(io.Fonts);
    // Setup Platform/Renderer backends
    ImGui_ImplSDL3_InitForVulkan(window);
    ImGui_ImplVulkan_InitInfo init_info = {};
    init_info.ApiVersion = VK_API_VERSION_1_1;
    init_info.Instance = g_Instance;
    init_info.PhysicalDevice = g_PhysicalDevice;
    init_info.Device = g_Device;
    init_info.QueueFamily = g_QueueFamily;
    init_info.Queue = g_Queue;
    init_info.PipelineCache = g_PipelineCache;
    init_info.DescriptorPool = g_DescriptorPool;
    init_info.MinImageCount = g_MinImageCount;
    init_info.ImageCount = wd->ImageCount;
    init_info.Allocator = g_Allocator;
    init_info.PipelineInfoMain.RenderPass = wd->RenderPass;
    init_info.PipelineInfoMain.Subpass = 0;
    init_info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    init_info.CheckVkResultFn = check_vk_result;
    ImGui_ImplVulkan_Init(&init_info);

    // Main loop
    bool done = false;
    while (!done) {
      // Poll and handle events (inputs, window resize, etc.)
      // You can read the io.WantCaptureMouse, io.WantCaptureKeyboard flags to tell if dear
      // imgui wants to use your inputs.
      // - When io.WantCaptureMouse is true, do not dispatch mouse input data to your main
      // application, or clear/overwrite your copy of the mouse data.
      // - When io.WantCaptureKeyboard is true, do not dispatch keyboard input data to your main
      // application, or clear/overwrite your copy of the keyboard data. Generally you may
      // always pass all inputs to dear imgui, and hide them from your application based on
      // those two flags. [If using SDL_MAIN_USE_CALLBACKS: call ImGui_ImplSDL3_ProcessEvent()
      // from your SDL_AppEvent() function]
      SDL_Event event;
      while (SDL_PollEvent(&event)) {
        if (!fixture)
          ImGui_ImplSDL3_ProcessEvent(&event);
        if (!app.limit && event.type == SDL_EVENT_DROP_FILE && event.drop.data)
          app.videoPath = event.drop.data;
        if (event.type == SDL_EVENT_QUIT)
          done = true;
        if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
            event.window.windowID == SDL_GetWindowID(window))
          done = true;
      }

      // [If using SDL_MAIN_USE_CALLBACKS: all code below would likely be your SDL_AppIterate()
      // function]
      if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) {
        app.suspendPlayer();
        SDL_Delay(10);
        continue;
      }

      // Resize swap chain?
      int fb_width, fb_height;
      SDL_GetWindowSizeInPixels(window, &fb_width, &fb_height);
      if (fb_width > 0 && fb_height > 0 &&
          (g_SwapChainRebuild || g_MainWindowData.Width != fb_width ||
           g_MainWindowData.Height != fb_height)) {
        ImGui_ImplVulkan_SetMinImageCount(g_MinImageCount);
        resizeSwapchain(wd, fb_width, fb_height);
        g_MainWindowData.FrameIndex = 0;
        g_SwapChainRebuild = false;
      }

      // Start the Dear ImGui frame
      ImGui_ImplVulkan_NewFrame();
      ImGui_ImplSDL3_NewFrame();
      // Exercise the regular desktop switch at a 4x framebuffer scale.
      if (app.switchProbe()) {
        io.DisplaySize = {80, 40};
        io.DisplayFramebufferScale = {4, 4};
      }
      bool sampleHover =
          app.sample.starts_with("hovered/") || app.sample.starts_with("pressed/");
      ImVec2 pointer{-FLT_MAX, -FLT_MAX};
      if (!app.clicks.empty() && app.frame >= 1 &&
          app.frame <= int(app.clicks.size()) * App::clickFrames) {
        io.AddMousePosEvent(app.holdPoint.x, app.holdPoint.y);
        const int step = app.frame % App::clickFrames;
        if (step == 2 || step == 3)
          io.AddMouseButtonEvent(0, step == 2);
      }
      const int holdStart = int(app.clicks.size()) * App::clickFrames + 1;
      if (!app.hold.empty() && app.frame >= holdStart) {
        io.AddMousePosEvent(app.holdPoint.x, app.holdPoint.y);
        if (!hoverOnly && app.frame == holdStart + 1)
          io.AddMouseButtonEvent(0, true);
      }
      if (app.tracking())
        pointer = app.trackingInput(io);
      if (sampleHover) {
        io.AddMousePosEvent(160, 80);
        if (app.frame == 2 && app.sample.starts_with("pressed/"))
          io.AddMouseButtonEvent(0, true);
      }
      ImGui::NewFrame();

      if (wd->ImageCount > 8)
        throw std::runtime_error("Glass supports eight images");
      if (fixture) {
        io.MousePos = pointer;
        if (sampleHover)
          io.MousePos = {160, 80};
      }
      ++app.frame;
      const bool wasExpanded=app.expanded;
      const auto windowFlags = SDL_GetWindowFlags(window);
      app.maximized = (windowFlags & SDL_WINDOW_MAXIMIZED) != 0;
      app.draw();
#ifdef SDL_PLATFORM_MACOS
      // Zoom preserves the window mask. Only true fullscreen fills the display.
      const bool windowed = !(windowFlags & SDL_WINDOW_FULLSCREEN);
      if (!app.limit && (windowed != rounded || app.windowDark != dark)) {
        rounded = windowed;
        dark = app.windowDark;
        styleMacWindow(window, rounded, dark);
      }
#elif defined(SDL_PLATFORM_WINDOWS)
      // SDL resets DWM preferences when leaving fullscreen.
      if (!app.limit && fullscreen != bool(windowFlags & SDL_WINDOW_FULLSCREEN)) {
        fullscreen = (windowFlags & SDL_WINDOW_FULLSCREEN) != 0;
        styleWindowsWindow(window, fullscreen);
      }
#elif defined(SDL_PLATFORM_LINUX)
      if (!app.limit && (!wayland || waylandAlpha))
        waylandMask.radius = updateLinuxWindow(window, wd->Width);
#endif
      if (!app.limit && app.expanded != wasExpanded &&
          !SDL_SetWindowFullscreen(window, app.expanded))
        SDL_Log("Could not change full-screen mode: %s",SDL_GetError());
      if (app.limit && app.frame >= app.limit)
        done = true;
      ImGui::Render();
      ImDrawData *draw_data = ImGui::GetDrawData();
      const bool is_minimized =
          (draw_data->DisplaySize.x <= 0.0f || draw_data->DisplaySize.y <= 0.0f);
      if (!is_minimized) {
        wd->ClearValue.color.float32[3] = 1;
        FrameRender(wd, draw_data);
        FramePresent(wd);
      }
      if (!app.limit) {
        using MacUI::WindowAction;
        switch (app.windowAction) {
        case WindowAction::Close: done = true; break;
        case WindowAction::Minimize: SDL_MinimizeWindow(window); break;
        case WindowAction::Zoom: SDL_MaximizeWindow(window); break;
        case WindowAction::Restore: SDL_RestoreWindow(window); break;
        default: break;
        }
      }
    }

    // Cleanup
    // [If using SDL_MAIN_USE_CALLBACKS: all code below would likely be your SDL_AppQuit()
    // function]
    err = vkDeviceWaitIdle(g_Device);
    check_vk_result(err);
    saveResults(wd);
    releasePlayer();
    releaseVideoTexture();
    ImGui_ImplVulkan_Shutdown();
    releasePhoto();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    // Each backend instance allocates immutable sampler sets from this pool.
    // All submissions have completed and the glass renderer owns a separate pool.
    check_vk_result(vkResetDescriptorPool(g_Device, g_DescriptorPool, 0));
    if (app.limit && app.frame != app.limit)
      break;
  }
#ifdef SDL_PLATFORM_LINUX
  waylandMask.release();
  releaseLinuxWindow();
#endif
  shutdownPasses();

  CleanupVulkanWindow(&g_MainWindowData);
  CleanupVulkan();

  SDL_DestroyWindow(window);
  SDL_Quit();

  return 0;
}
