// Vulkan 1.1 adapters for Pokopia; unsupported GPU features are never reported as present.
#pragma once
#include <vulkan/vulkan.h>
#ifdef __cplusplus
extern "C" {
#endif
VkResult pokopia_vkQueueSubmit(VkQueue,uint32_t,const VkSubmitInfo*,VkFence);
void pokopia_vkCmdPipelineBarrier2(VkCommandBuffer,const VkDependencyInfo*);
VkResult pokopia_vkQueueSubmit2(VkQueue,uint32_t,const VkSubmitInfo2*,VkFence);
void pokopia_vkCmdWriteTimestamp2(VkCommandBuffer,VkPipelineStageFlags2,VkQueryPool,uint32_t);
VkResult pokopia_vkGetSemaphoreCounterValue(VkDevice,VkSemaphore,uint64_t*);
VkResult pokopia_vkWaitSemaphores(VkDevice,const VkSemaphoreWaitInfo*,uint64_t);
VkResult pokopia_vkSignalSemaphore(VkDevice,const VkSemaphoreSignalInfo*);
#ifdef __cplusplus
}
#endif
#ifndef POKOPIA_LEGACY_IMPL
#define vkCmdPipelineBarrier2 pokopia_vkCmdPipelineBarrier2
#define vkQueueSubmit2 pokopia_vkQueueSubmit2
#define vkQueueSubmit pokopia_vkQueueSubmit
#define vkCmdWriteTimestamp2 pokopia_vkCmdWriteTimestamp2
#define vkGetSemaphoreCounterValue pokopia_vkGetSemaphoreCounterValue
#define vkWaitSemaphores pokopia_vkWaitSemaphores
#define vkSignalSemaphore pokopia_vkSignalSemaphore
#endif
