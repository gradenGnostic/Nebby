// Nebby Pokopia device probe. No game data or game execution.
#include <vulkan/vulkan.h>
#include <sys/mman.h>
#include <stdio.h>
#include <stdint.h>
#include <errno.h>
#include <string.h>
int main(void) {
 VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="Nebby Pokopia probe",.apiVersion=VK_API_VERSION_1_1};
 VkInstanceCreateInfo ci={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};VkInstance in;
 VkResult rc=vkCreateInstance(&ci,0,&in);printf("create_instance=%d\n",rc);if(rc)return 1;
 uint32_t count=0;vkEnumeratePhysicalDevices(in,&count,0);VkPhysicalDevice ds[8];if(count>8)count=8;vkEnumeratePhysicalDevices(in,&count,ds);
 for(uint32_t d=0;d<count;d++) {
  VkPhysicalDeviceProperties p;VkPhysicalDeviceFeatures f;VkPhysicalDeviceMemoryProperties m;
  vkGetPhysicalDeviceProperties(ds[d],&p);vkGetPhysicalDeviceFeatures(ds[d],&f);vkGetPhysicalDeviceMemoryProperties(ds[d],&m);
  printf("device=%s api=%u.%u.%u driver=%u float64=%u int64=%u BC=%u ASTC=%u ETC2=%u buffer_alignment=%llu\n",p.deviceName,VK_VERSION_MAJOR(p.apiVersion),VK_VERSION_MINOR(p.apiVersion),VK_VERSION_PATCH(p.apiVersion),p.driverVersion,f.shaderFloat64,f.shaderInt64,f.textureCompressionBC,f.textureCompressionASTC_LDR,f.textureCompressionETC2,(unsigned long long)p.limits.minStorageBufferOffsetAlignment);
  for(uint32_t i=0;i<m.memoryHeapCount;i++)printf("heap=%u size=%llu flags=%x\n",i,(unsigned long long)m.memoryHeaps[i].size,m.memoryHeaps[i].flags);
  for(uint32_t i=0;i<m.memoryTypeCount;i++)printf("memory_type=%u heap=%u flags=%x\n",i,m.memoryTypes[i].heapIndex,m.memoryTypes[i].propertyFlags);
  uint32_t n=256;VkExtensionProperties ex[256];vkEnumerateDeviceExtensionProperties(ds[d],0,&n,ex);for(uint32_t i=0;i<n;i++)printf("extension=%s\n",ex[i].extensionName);
 }
 // MAP_FIXED_NOREPLACE fails safely if something occupies this guest range.
 uintptr_t addresses[]={0x7000000000ull,0x8000000ull,0x100000000ull};
 for(unsigned i=0;i<3;i++){void *p=mmap((void*)addresses[i],64*1024*1024,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE|0x100000,-1,0);printf("guest_map=%#llx result=%p error=%s\n",(unsigned long long)addresses[i],p,p==MAP_FAILED?strerror(errno):"none");if(p!=MAP_FAILED){if(p==(void*)addresses[i]&&!mprotect(p,4096,PROT_READ|PROT_WRITE)){*(volatile uint64_t*)p=0x1234;printf("guest_page_commit=pass\n");}munmap(p,64*1024*1024);}}
 vkDestroyInstance(in,0);return 0;
}
