// Some Android loaders expose promoted render-pass entry points only under
// their KHR names. Keep this compatibility path local to the Android build.
#include <vulkan/vulkan.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C" VkResult __real_vkCreateDevice(VkPhysicalDevice,
    const VkDeviceCreateInfo*, const VkAllocationCallbacks*, VkDevice*);
extern "C" PFN_vkVoidFunction __real_vkGetDeviceProcAddr(VkDevice, const char*);

extern "C" VkResult __wrap_vkCreateDevice(VkPhysicalDevice physical,
    const VkDeviceCreateInfo* info, const VkAllocationCallbacks* allocator,
    VkDevice* device) {
    if (!info) return __real_vkCreateDevice(physical, info, allocator, device);
    uint32_t count = 0;
    std::vector<VkExtensionProperties> available;
    if (vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, nullptr) == VK_SUCCESS) {
        available.resize(count);
        if (vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, available.data()) != VK_SUCCESS)
            available.clear();
        else available.resize(count);
    }
    std::vector<const char*> extensions;
    if (info->enabledExtensionCount)
        extensions.assign(info->ppEnabledExtensionNames,
                          info->ppEnabledExtensionNames + info->enabledExtensionCount);
    constexpr const char* renderPass2 = VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME;
    const auto equals = [](const char* name) { return std::strcmp(name, renderPass2) == 0; };
    if (std::none_of(extensions.begin(), extensions.end(), equals) &&
        std::any_of(available.begin(), available.end(), [&](const auto& item) {
            return equals(item.extensionName);
        })) extensions.push_back(renderPass2);
    auto patched = *info;
    patched.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    patched.ppEnabledExtensionNames = extensions.data();
    return __real_vkCreateDevice(physical, &patched, allocator, device);
}

extern "C" PFN_vkVoidFunction __wrap_vkGetDeviceProcAddr(VkDevice device, const char* name) {
    auto function = __real_vkGetDeviceProcAddr(device, name);
    if (!function && name && std::strcmp(name, "vkCreateRenderPass2") == 0) {
        function = __real_vkGetDeviceProcAddr(device, "vkCreateRenderPass2KHR");
        std::fprintf(stderr, "MOON_ANDROID_RENDERPASS2_KHR available=%u\n", unsigned(function != nullptr));
    }
    return function;
}
