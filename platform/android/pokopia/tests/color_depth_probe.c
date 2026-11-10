// Synthetic GPU round-trip: RGBA8 red -> float buffer -> D32 -> CPU.
// No game content. Also checks non-workgroup-aligned dimensions and array layers.
#include <vulkan/vulkan.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "color_depth_spv.h"
#ifndef PROBE_CUBE
#define PROBE_CUBE 0
#endif
#define CHECK(call) do{VkResult probe_result=(call);if(probe_result!=VK_SUCCESS){fprintf(stderr,"%s=%d\n",#call,probe_result);exit(1);}}while(0)
static VkDevice device;
static VkPhysicalDeviceMemoryProperties memory_properties;
static VkDeviceMemory memories[16];static unsigned memory_count;
static VkDeviceMemory allocate(VkMemoryRequirements requirements,VkMemoryPropertyFlags flags){
    unsigned type=0;
    while(type<memory_properties.memoryTypeCount && (!(requirements.memoryTypeBits&(1u<<type)) ||
          (memory_properties.memoryTypes[type].propertyFlags&flags)!=flags))type++;
    if(type==memory_properties.memoryTypeCount)exit(2);
    VkMemoryAllocateInfo info={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=requirements.size,.memoryTypeIndex=type};
    VkDeviceMemory memory;CHECK(vkAllocateMemory(device,&info,0,&memory));memories[memory_count++]=memory;return memory;
}
static VkBuffer buffer(VkDeviceSize size,VkBufferUsageFlags usage,void **mapping){
    VkBufferCreateInfo info={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=size,.usage=usage};VkBuffer result;
    CHECK(vkCreateBuffer(device,&info,0,&result));VkMemoryRequirements requirements;vkGetBufferMemoryRequirements(device,result,&requirements);
    VkDeviceMemory memory=allocate(requirements,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    CHECK(vkBindBufferMemory(device,result,memory,0));CHECK(vkMapMemory(device,memory,0,VK_WHOLE_SIZE,0,mapping));return result;
}
static VkImage image(VkFormat format,unsigned width,unsigned height,unsigned layers){
    VkImageCreateInfo info={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.flags=PROBE_CUBE?VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT:0,.imageType=VK_IMAGE_TYPE_2D,.format=format,
        .extent={width,height,1},.mipLevels=1,.arrayLayers=layers,.samples=VK_SAMPLE_COUNT_1_BIT,.tiling=VK_IMAGE_TILING_OPTIMAL,
        .usage=VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT};VkImage result;
    CHECK(vkCreateImage(device,&info,0,&result));VkMemoryRequirements requirements;vkGetImageMemoryRequirements(device,result,&requirements);
    CHECK(vkBindImageMemory(device,result,allocate(requirements,0),0));return result;
}
static void transition(VkCommandBuffer command,VkImage image,VkImageAspectFlags aspect,unsigned layers){
    VkImageMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.dstAccessMask=VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT,
        .oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_GENERAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=image,.subresourceRange={aspect,0,1,0,layers}};
    vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,0,0,0,1,&barrier);
}
static void barrier(VkCommandBuffer command){
    VkMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT,
        .dstAccessMask=VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT};
    vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,1,&barrier,0,0,0,0);
}
int main(void){
    enum{W=PROBE_CUBE?8:9,H=7+PROBE_CUBE,L=PROBE_CUBE?6:2,N=W*H*L};
    VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.apiVersion=VK_API_VERSION_1_1};
    VkInstanceCreateInfo instance_info={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};VkInstance instance;
    CHECK(vkCreateInstance(&instance_info,0,&instance));uint32_t count=8;VkPhysicalDevice devices[8];CHECK(vkEnumeratePhysicalDevices(instance,&count,devices));
    VkPhysicalDevice physical=devices[0];vkGetPhysicalDeviceMemoryProperties(physical,&memory_properties);
    uint32_t families=0;vkGetPhysicalDeviceQueueFamilyProperties(physical,&families,0);VkQueueFamilyProperties properties[32];
    if(families>32)return 2;vkGetPhysicalDeviceQueueFamilyProperties(physical,&families,properties);unsigned family=0;
    while(family<families&&!(properties[family].queueFlags&VK_QUEUE_COMPUTE_BIT))family++;if(family==families)return 2;
    float priority=1;VkDeviceQueueCreateInfo queue_info={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
    VkPhysicalDeviceFeatures supported;vkGetPhysicalDeviceFeatures(physical,&supported);
    VkPhysicalDeviceFeatures enabled={.imageCubeArray=PROBE_CUBE?supported.imageCubeArray:0};
    VkDeviceCreateInfo device_info={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,.pQueueCreateInfos=&queue_info,.pEnabledFeatures=&enabled};CHECK(vkCreateDevice(physical,&device_info,0,&device));VkQueue queue;vkGetDeviceQueue(device,family,0,&queue);
    uint8_t *input;float *output,*roundtrip;
    VkBuffer input_buffer=buffer(N*4,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,(void**)&input);
    VkBuffer output_buffer=buffer(N*4,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT,(void**)&output);
    VkBuffer read_buffer=buffer(N*4,VK_BUFFER_USAGE_TRANSFER_DST_BIT,(void**)&roundtrip);
    for(unsigned i=0;i<N;i++){input[i*4]=i==N-1?255:(i*37)&255;input[i*4+1]=7;input[i*4+2]=255-input[i*4];input[i*4+3]=i&255;output[i]=roundtrip[i]=-123;}
    VkImage source=image(VK_FORMAT_R8G8B8A8_UNORM,W,H,L),depth=image(VK_FORMAT_D32_SFLOAT,W,H,L);
    VkImageView cube_view=VK_NULL_HANDLE,cube_array_view=VK_NULL_HANDLE;
    if(PROBE_CUBE){VkImageViewCreateInfo cube={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=depth,.viewType=VK_IMAGE_VIEW_TYPE_CUBE,.format=VK_FORMAT_D32_SFLOAT,.subresourceRange={VK_IMAGE_ASPECT_DEPTH_BIT,0,1,0,6}};CHECK(vkCreateImageView(device,&cube,0,&cube_view));if(enabled.imageCubeArray){cube.viewType=VK_IMAGE_VIEW_TYPE_CUBE_ARRAY;CHECK(vkCreateImageView(device,&cube,0,&cube_array_view));}}
    VkImageViewCreateInfo view_info={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=source,.viewType=VK_IMAGE_VIEW_TYPE_2D_ARRAY,.format=VK_FORMAT_R8G8B8A8_UNORM,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,L}};VkImageView view;CHECK(vkCreateImageView(device,&view_info,0,&view));
    VkSamplerCreateInfo sampler_info={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.maxLod=1};VkSampler sampler;CHECK(vkCreateSampler(device,&sampler_info,0,&sampler));
    VkDescriptorSetLayoutBinding bindings[2]={{0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_COMPUTE_BIT,0},{1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,0}};
    VkDescriptorSetLayoutCreateInfo set_info={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=bindings};VkDescriptorSetLayout set_layout;CHECK(vkCreateDescriptorSetLayout(device,&set_info,0,&set_layout));
    VkPushConstantRange push={VK_SHADER_STAGE_COMPUTE_BIT,0,16};VkPipelineLayoutCreateInfo layout_info={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&set_layout,.pushConstantRangeCount=1,.pPushConstantRanges=&push};VkPipelineLayout layout;CHECK(vkCreatePipelineLayout(device,&layout_info,0,&layout));
    VkShaderModuleCreateInfo module_info={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sizeof colour_depth_spv,.pCode=colour_depth_spv};VkShaderModule module;CHECK(vkCreateShaderModule(device,&module_info,0,&module));
    VkComputePipelineCreateInfo pipeline_info={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=module,.pName="main"},.layout=layout};VkPipeline pipeline;CHECK(vkCreateComputePipelines(device,0,1,&pipeline_info,0,&pipeline));
    VkDescriptorPoolSize sizes[2]={{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1}};VkDescriptorPoolCreateInfo pool_info={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=2,.pPoolSizes=sizes};VkDescriptorPool pool;CHECK(vkCreateDescriptorPool(device,&pool_info,0,&pool));
    VkDescriptorSetAllocateInfo set_allocate={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&set_layout};VkDescriptorSet set;CHECK(vkAllocateDescriptorSets(device,&set_allocate,&set));
    VkDescriptorImageInfo sampled={sampler,view,VK_IMAGE_LAYOUT_GENERAL};VkDescriptorBufferInfo stored={output_buffer,0,N*4};
    VkWriteDescriptorSet writes[2]={{.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.dstBinding=0,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&sampled},{.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.dstBinding=1,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&stored}};vkUpdateDescriptorSets(device,2,writes,0,0);
    VkCommandPoolCreateInfo commands_info={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.queueFamilyIndex=family};VkCommandPool commands;CHECK(vkCreateCommandPool(device,&commands_info,0,&commands));VkCommandBufferAllocateInfo command_allocate={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=commands,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};VkCommandBuffer command;CHECK(vkAllocateCommandBuffers(device,&command_allocate,&command));VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};CHECK(vkBeginCommandBuffer(command,&begin));
    transition(command,source,VK_IMAGE_ASPECT_COLOR_BIT,L);transition(command,depth,VK_IMAGE_ASPECT_DEPTH_BIT,L);
    VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,L},.imageExtent={W,H,1}};vkCmdCopyBufferToImage(command,input_buffer,source,VK_IMAGE_LAYOUT_GENERAL,1,&region);barrier(command);
    uint32_t dimensions[4]={W,H,L,0};vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&set,0,0);vkCmdPushConstants(command,layout,VK_SHADER_STAGE_COMPUTE_BIT,0,16,dimensions);vkCmdDispatch(command,(W+7)/8,(H+7)/8,L);barrier(command);
    region.imageSubresource.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT;vkCmdCopyBufferToImage(command,output_buffer,depth,VK_IMAGE_LAYOUT_GENERAL,1,&region);barrier(command);vkCmdCopyImageToBuffer(command,depth,VK_IMAGE_LAYOUT_GENERAL,read_buffer,1,&region);barrier(command);CHECK(vkEndCommandBuffer(command));VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&command};CHECK(vkQueueSubmit(queue,1,&submit,0));CHECK(vkQueueWaitIdle(queue));
    unsigned bad=0;double max_error=0;for(unsigned i=0;i<N;i++){double expected=input[4*i]/255.0;double error=fmax(fabs(output[i]-expected),fabs(roundtrip[i]-expected));if(!isfinite(error)||error>1e-7)bad++;if(error>max_error)max_error=error;}
    printf("COLOR_DEPTH_ROUNDTRIP %s texels=%u max_error=%.9g bad=%u\n",bad?"FAIL":"PASS",N,max_error,bad);
    vkDestroyCommandPool(device,commands,0);vkDestroyDescriptorPool(device,pool,0);vkDestroyPipeline(device,pipeline,0);vkDestroyShaderModule(device,module,0);vkDestroyPipelineLayout(device,layout,0);vkDestroyDescriptorSetLayout(device,set_layout,0);vkDestroySampler(device,sampler,0);vkDestroyImageView(device,view,0);if(cube_array_view)vkDestroyImageView(device,cube_array_view,0);if(cube_view)vkDestroyImageView(device,cube_view,0);vkDestroyImage(device,source,0);vkDestroyImage(device,depth,0);vkDestroyBuffer(device,input_buffer,0);vkDestroyBuffer(device,output_buffer,0);vkDestroyBuffer(device,read_buffer,0);for(unsigned i=0;i<memory_count;i++)vkFreeMemory(device,memories[i],0);vkDestroyDevice(device,0);vkDestroyInstance(instance,0);return bad!=0;
}
