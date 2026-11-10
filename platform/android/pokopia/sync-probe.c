// Exercise the real Mali GPU with the synchronization1 adapter, not game rendering.
#define POKOPIA_LEGACY_IMPL
#include "legacy_vk.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define OK(call) do {VkResult r=(call);if(r!=VK_SUCCESS){fprintf(stderr,"%s failed: %d\n",#call,r);return 1;}}while(0)
int main(void) {
 VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.apiVersion=VK_API_VERSION_1_1};
 VkInstanceCreateInfo ici={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};VkInstance in;OK(vkCreateInstance(&ici,0,&in));
 uint32_t np=1;VkPhysicalDevice p;OK(vkEnumeratePhysicalDevices(in,&np,&p));
 uint32_t nq=8;VkQueueFamilyProperties qp[8];vkGetPhysicalDeviceQueueFamilyProperties(p,&nq,qp);uint32_t family=0;
 while(family<nq&&!(qp[family].queueFlags&VK_QUEUE_GRAPHICS_BIT))family++;assert(family<nq);
 float priority=1;VkDeviceQueueCreateInfo qi={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
 VkPhysicalDeviceTimelineSemaphoreFeatures tf={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TIMELINE_SEMAPHORE_FEATURES,.timelineSemaphore=1};
 const char *ext="VK_KHR_timeline_semaphore";VkDeviceCreateInfo di={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.pNext=&tf,.queueCreateInfoCount=1,.pQueueCreateInfos=&qi,.enabledExtensionCount=1,.ppEnabledExtensionNames=&ext};
 VkDevice d;OK(vkCreateDevice(p,&di,0,&d));VkQueue q;vkGetDeviceQueue(d,family,0,&q);
 VkBufferCreateInfo bi={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=4096,.usage=VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT};VkBuffer b;OK(vkCreateBuffer(d,&bi,0,&b));
 VkMemoryRequirements req;vkGetBufferMemoryRequirements(d,b,&req);VkPhysicalDeviceMemoryProperties mp;vkGetPhysicalDeviceMemoryProperties(p,&mp);uint32_t mt=0;
 while(mt<mp.memoryTypeCount&&(!(req.memoryTypeBits&(1u<<mt))||(mp.memoryTypes[mt].propertyFlags&(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))!=(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)))mt++;assert(mt<mp.memoryTypeCount);
 VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=mt};VkDeviceMemory mem;OK(vkAllocateMemory(d,&ai,0,&mem));OK(vkBindBufferMemory(d,b,mem,0));uint32_t *map;OK(vkMapMemory(d,mem,0,req.size,0,(void**)&map));
 for(unsigned i=0;i<64;i++)map[i]=i*0x1234567u;memset(map+64,0,256);
 VkCommandPoolCreateInfo pci={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.queueFamilyIndex=family};VkCommandPool pool;OK(vkCreateCommandPool(d,&pci,0,&pool));VkCommandBufferAllocateInfo ca={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};VkCommandBuffer cb;OK(vkAllocateCommandBuffers(d,&ca,&cb));VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};OK(vkBeginCommandBuffer(cb,&begin));
 VkMemoryBarrier2 barrier={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,.srcStageMask=VK_PIPELINE_STAGE_2_HOST_BIT,.srcAccessMask=VK_ACCESS_2_HOST_WRITE_BIT,.dstStageMask=VK_PIPELINE_STAGE_2_COPY_BIT,.dstAccessMask=VK_ACCESS_2_TRANSFER_READ_BIT};VkDependencyInfo dep={.sType=VK_STRUCTURE_TYPE_DEPENDENCY_INFO,.memoryBarrierCount=1,.pMemoryBarriers=&barrier};pokopia_vkCmdPipelineBarrier2(cb,&dep);
 VkBufferCopy copy={.srcOffset=0,.dstOffset=256,.size=256};vkCmdCopyBuffer(cb,b,b,1,&copy);
 barrier.srcStageMask=VK_PIPELINE_STAGE_2_COPY_BIT;barrier.srcAccessMask=VK_ACCESS_2_TRANSFER_WRITE_BIT;barrier.dstStageMask=VK_PIPELINE_STAGE_2_HOST_BIT;barrier.dstAccessMask=VK_ACCESS_2_HOST_READ_BIT;pokopia_vkCmdPipelineBarrier2(cb,&dep);OK(vkEndCommandBuffer(cb));
 VkSemaphoreTypeCreateInfo st={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,.semaphoreType=VK_SEMAPHORE_TYPE_TIMELINE};VkSemaphoreCreateInfo sci={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,.pNext=&st};VkSemaphore sem;OK(vkCreateSemaphore(d,&sci,0,&sem));
 VkCommandBufferSubmitInfo cbi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,.commandBuffer=cb,.deviceMask=1};VkSemaphoreSubmitInfo signal={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,.semaphore=sem,.value=1,.stageMask=VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};VkSubmitInfo2 submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO_2,.commandBufferInfoCount=1,.pCommandBufferInfos=&cbi,.signalSemaphoreInfoCount=1,.pSignalSemaphoreInfos=&signal};OK(pokopia_vkQueueSubmit2(q,1,&submit,0));
 uint64_t value=1;VkSemaphoreWaitInfo wi={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,.semaphoreCount=1,.pSemaphores=&sem,.pValues=&value};OK(pokopia_vkWaitSemaphores(d,&wi,5000000000ull));assert(!memcmp(map,map+64,256));printf("MALI_SYNC1_GPU_BUFFER_COPY=PASS\n");
 VkSubmitInfo2 batches[9];VkSemaphoreSubmitInfo signals[9];
 for(unsigned i=0;i<9;i++){signals[i]=signal;signals[i].value=i+2;batches[i]=(VkSubmitInfo2){.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO_2,.signalSemaphoreInfoCount=1,.pSignalSemaphoreInfos=signals+i};}
 OK(pokopia_vkQueueSubmit2(q,9,batches,0));value=10;OK(pokopia_vkWaitSemaphores(d,&wi,5000000000ull));uint64_t got=0;OK(pokopia_vkGetSemaphoreCounterValue(d,sem,&got));assert(got>=10);printf("MALI_SYNC1_BATCH_NINE_TIMELINES=PASS\n");
 OK(vkDeviceWaitIdle(d));vkUnmapMemory(d,mem);vkDestroyBuffer(d,b,0);vkFreeMemory(d,mem,0);vkDestroySemaphore(d,sem,0);vkDestroyCommandPool(d,pool,0);vkDestroyDevice(d,0);vkDestroyInstance(in,0);return 0;
}
