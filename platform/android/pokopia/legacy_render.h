#pragma once
#include <vulkan/vulkan.h>
VkRenderPass vk_rp_compat(uint32_t,const VkFormat*,VkFormat,VkFormat,VkSampleCountFlagBits);
void vk_begin_rendering(VkCommandBuffer,const VkRenderingInfo*,const VkFormat*,VkFormat,VkSampleCountFlagBits);
void vk_end_rendering(VkCommandBuffer);
void vk_rp_forget_view(VkImageView);
void vk_rp_collect(uint64_t);
void pokopia_rp_shutdown(void);
