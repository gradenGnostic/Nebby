// Capability-queried Vulkan 1.1 device setup for the existing Pokopia renderer.
#include "host.h"
#include "vk.h"
#include <stdlib.h>
#include <string.h>
int pokopia_create_legacy_device(VkCtx *c) {
 uint32_t n=0;vkEnumerateDeviceExtensionProperties(c->phys,0,&n,0);VkExtensionProperties *ep=calloc(n,sizeof *ep);if(!ep)return 0;
 vkEnumerateDeviceExtensionProperties(c->phys,0,&n,ep);
 const char *ext[12];unsigned ne=0;int timeline=0;
 for(unsigned i=0;i<n;i++) {
  const char *s=ep[i].extensionName;
  if(!strcmp(s,VK_KHR_SWAPCHAIN_EXTENSION_NAME))ext[ne++]=VK_KHR_SWAPCHAIN_EXTENSION_NAME;
  else if(!strcmp(s,VK_KHR_TIMELINE_SEMAPHORE_EXTENSION_NAME)){ext[ne++]=VK_KHR_TIMELINE_SEMAPHORE_EXTENSION_NAME;timeline=1;}
  else if(!strcmp(s,VK_EXT_PROVOKING_VERTEX_EXTENSION_NAME)){ext[ne++]=VK_EXT_PROVOKING_VERTEX_EXTENSION_NAME;c->has_provoking_vertex=1;}
  else if(!strcmp(s,VK_EXT_CUSTOM_BORDER_COLOR_EXTENSION_NAME)){ext[ne++]=VK_EXT_CUSTOM_BORDER_COLOR_EXTENSION_NAME;c->has_custom_border_color=1;}
  else if(!strcmp(s,VK_EXT_INDEX_TYPE_UINT8_EXTENSION_NAME))ext[ne++]=VK_EXT_INDEX_TYPE_UINT8_EXTENSION_NAME;
  else if(!strcmp(s,VK_KHR_IMAGE_FORMAT_LIST_EXTENSION_NAME))ext[ne++]=VK_KHR_IMAGE_FORMAT_LIST_EXTENSION_NAME;
  else if(!strcmp(s,VK_KHR_SHADER_FLOAT_CONTROLS_EXTENSION_NAME))ext[ne++]=VK_KHR_SHADER_FLOAT_CONTROLS_EXTENSION_NAME;
 }
 free(ep);if(!timeline){rt_log("Android Vulkan1.1 needs VK_KHR_timeline_semaphore");return 0;}
 VkPhysicalDeviceTimelineSemaphoreFeatures ts={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TIMELINE_SEMAPHORE_FEATURES};
 VkPhysicalDeviceProvokingVertexFeaturesEXT pv={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROVOKING_VERTEX_FEATURES_EXT};
 VkPhysicalDeviceCustomBorderColorFeaturesEXT border={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_BORDER_COLOR_FEATURES_EXT};
 VkPhysicalDeviceIndexTypeUint8FeaturesEXT idx={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_INDEX_TYPE_UINT8_FEATURES_EXT};
 // Query only feature structures whose extensions will actually be enabled.
 VkPhysicalDeviceShaderDrawParametersFeatures draw={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DRAW_PARAMETERS_FEATURES};
 ts.pNext=&draw;void **tail=&draw.pNext;
 if(c->has_provoking_vertex){*tail=&pv;tail=&pv.pNext;}
 if(c->has_custom_border_color){*tail=&border;tail=&border.pNext;}
 for(unsigned i=0;i<ne;i++)if(!strcmp(ext[i],VK_EXT_INDEX_TYPE_UINT8_EXTENSION_NAME)){*tail=&idx;tail=&idx.pNext;}
 VkPhysicalDeviceFeatures2 f={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&ts};vkGetPhysicalDeviceFeatures2(c->phys,&f);
 if(!ts.timelineSemaphore){rt_log("Android timeline semaphore feature absent");return 0;}
 vk_caps_driver(c->phys);vk_caps_features(&f.features);
 float priority=1;VkDeviceQueueCreateInfo q[2]={{.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=c->gfx_family,.queueCount=1,.pQueuePriorities=&priority}};unsigned nq=1;
 if(c->xfer_family!=c->gfx_family)q[nq++]=(VkDeviceQueueCreateInfo){.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=c->xfer_family,.queueCount=1,.pQueuePriorities=&priority};
 VkDeviceCreateInfo di={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.pNext=&f,.queueCreateInfoCount=nq,.pQueueCreateInfos=q,.enabledExtensionCount=ne,.ppEnabledExtensionNames=ext};
 VkResult r=vkCreateDevice(c->phys,&di,0,&c->device);if(r){rt_log("Android Vulkan1.1 vkCreateDevice: %d",r);return 0;}
 vkGetDeviceQueue(c->device,c->gfx_family,0,&c->gfx_queue);
 if(c->xfer_family!=c->gfx_family)vkGetDeviceQueue(c->device,c->xfer_family,0,&c->xfer_queue);else{c->xfer_queue=c->gfx_queue;c->xfer_shared=1;}
 c->feedback=VK_FEEDBACK_RESTART;c->has_astc_ldr=f.features.textureCompressionASTC_LDR;c->min_imported_host_alignment=0;
 vk_caps_init(c);
 VmaAllocatorCreateInfo ai={.instance=c->instance,.physicalDevice=c->phys,.device=c->device,.vulkanApiVersion=VK_API_VERSION_1_1};
 if((r=vmaCreateAllocator(&ai,&c->vma))!=VK_SUCCESS){rt_log("Android VMA: %d",r);return 0;}
 VkSemaphoreTypeCreateInfo st={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,.semaphoreType=VK_SEMAPHORE_TYPE_TIMELINE};
 VkSemaphoreCreateInfo si={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,.pNext=&st};
 if((r=vkCreateSemaphore(c->device,&si,0,&c->timeline))!=VK_SUCCESS){rt_log("Android timeline allocation: %d",r);return 0;}
 rt_log("Android Vulkan1.1 device ready: classic passes, baked pipeline state, sync1, CPU BC decode, shadow buffers; ASTC native=%d",c->has_astc_ldr);
 return 1;
}
