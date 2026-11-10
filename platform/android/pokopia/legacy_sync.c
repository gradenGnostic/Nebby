// Vulkan 1.0/1.1 synchronization adapters, informed by LASRecompAndroid
// runtime/nvn/vulkan/device.c @95dcc2ab (MIT, upstream notices retained in references).
// No submit/barrier is dropped or truncated. Multi-device submissions are rejected.
#define POKOPIA_LEGACY_IMPL
#include "legacy_vk.h"
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>
#include <time.h>
static uint64_t submit_clock(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000000000ull+t.tv_nsec;}
static VkResult traced_submit(VkQueue q,uint32_t n,const VkSubmitInfo *s,VkFence fence,void *caller) {
    const char *mode=getenv("NEBBY_GPU_SYNC_MODE");int serial_wait=mode&&atoi(mode)>=3;
    const char *verbose=getenv("NEBBY_GPU_TRACE");int trace=serial_wait&&verbose&&atoi(verbose);
    static unsigned serial;unsigned id=__atomic_add_fetch(&serial,1,__ATOMIC_RELAXED);
    Dl_info info={0};if(trace)dladdr(caller,&info);
    if(trace)fprintf(stderr,"Android queue submit %u batches %u commands %u signals %u caller +%#llx begin\n",id,n,n?s[0].commandBufferCount:0,n?s[0].signalSemaphoreCount:0,(unsigned long long)((uintptr_t)caller-(uintptr_t)info.dli_fbase));
    VkResult r=vkQueueSubmit(q,n,s,fence);
    if(serial_wait&&r==VK_SUCCESS){
        uint64_t started=submit_clock();r=vkQueueWaitIdle(q);
        uint64_t elapsed=submit_clock()-started;
        // Called under the existing queue mutex, so counters need no new lock.
        static uint64_t wait_ns,max_ns;static unsigned waits;
        wait_ns+=elapsed;if(elapsed>max_ns)max_ns=elapsed;
        if(++waits==256){fprintf(stderr,"Android queue wait summary: %u waits, total %.2f ms, max %.2f ms\n",waits,wait_ns/1e6,max_ns/1e6);waits=0;wait_ns=max_ns=0;}
    }
    if(trace||r!=VK_SUCCESS)fprintf(stderr,"Android queue submit %u complete %d\n",id,r);
    return r;
}
VkResult pokopia_vkQueueSubmit(VkQueue q,uint32_t n,const VkSubmitInfo *s,VkFence f) {
    return traced_submit(q,n,s,f,__builtin_return_address(0));
}
static VkPipelineStageFlags stages(VkPipelineStageFlags2 s,int src) {
    VkPipelineStageFlags r=(VkPipelineStageFlags)(s&0x7fffffffull);
    if(s&(VK_PIPELINE_STAGE_2_COPY_BIT|VK_PIPELINE_STAGE_2_BLIT_BIT|VK_PIPELINE_STAGE_2_RESOLVE_BIT|VK_PIPELINE_STAGE_2_CLEAR_BIT))r|=VK_PIPELINE_STAGE_TRANSFER_BIT;
    if(s&(VK_PIPELINE_STAGE_2_INDEX_INPUT_BIT|VK_PIPELINE_STAGE_2_VERTEX_ATTRIBUTE_INPUT_BIT))r|=VK_PIPELINE_STAGE_VERTEX_INPUT_BIT;
    if(s&VK_PIPELINE_STAGE_2_PRE_RASTERIZATION_SHADERS_BIT)r|=VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT;
    return r?r:(s?VK_PIPELINE_STAGE_ALL_COMMANDS_BIT:(src?VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT:VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT));
}
static VkAccessFlags access_flags(VkAccessFlags2 a) {
    VkAccessFlags r=(VkAccessFlags)(a&0xffffffffull);
    if(a&(VK_ACCESS_2_SHADER_SAMPLED_READ_BIT|VK_ACCESS_2_SHADER_STORAGE_READ_BIT))r|=VK_ACCESS_SHADER_READ_BIT;
    if(a&VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT)r|=VK_ACCESS_SHADER_WRITE_BIT;
    return r;
}
void pokopia_vkCmdPipelineBarrier2(VkCommandBuffer cb,const VkDependencyInfo *d) {
    for(uint32_t i=0;i<d->memoryBarrierCount;i++) {
        const VkMemoryBarrier2 *m=d->pMemoryBarriers+i;
        VkMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=access_flags(m->srcAccessMask),.dstAccessMask=access_flags(m->dstAccessMask)};
        vkCmdPipelineBarrier(cb,stages(m->srcStageMask,1),stages(m->dstStageMask,0),d->dependencyFlags,1,&b,0,0,0,0);
    }
    for(uint32_t i=0;i<d->bufferMemoryBarrierCount;i++) {
        const VkBufferMemoryBarrier2 *m=d->pBufferMemoryBarriers+i;
        VkBufferMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=access_flags(m->srcAccessMask),.dstAccessMask=access_flags(m->dstAccessMask),.srcQueueFamilyIndex=m->srcQueueFamilyIndex,.dstQueueFamilyIndex=m->dstQueueFamilyIndex,.buffer=m->buffer,.offset=m->offset,.size=m->size};
        vkCmdPipelineBarrier(cb,stages(m->srcStageMask,1),stages(m->dstStageMask,0),d->dependencyFlags,0,0,1,&b,0,0);
    }
    for(uint32_t i=0;i<d->imageMemoryBarrierCount;i++) {
        const VkImageMemoryBarrier2 *m=d->pImageMemoryBarriers+i;
        VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=access_flags(m->srcAccessMask),.dstAccessMask=access_flags(m->dstAccessMask),.srcQueueFamilyIndex=m->srcQueueFamilyIndex,.dstQueueFamilyIndex=m->dstQueueFamilyIndex,.image=m->image,.subresourceRange=m->subresourceRange,.oldLayout=m->oldLayout,.newLayout=m->newLayout};
        vkCmdPipelineBarrier(cb,stages(m->srcStageMask,1),stages(m->dstStageMask,0),d->dependencyFlags,0,0,0,0,1,&b);
    }
}
VkResult pokopia_vkQueueSubmit2(VkQueue q,uint32_t n,const VkSubmitInfo2 *input,VkFence fence) {
    // Keep the entire batch in one vkQueueSubmit: fence signaling and failure
    // behavior match the original batch, including n=0.
    VkSubmitInfo *s=calloc(n?n:1,sizeof *s);
    VkTimelineSemaphoreSubmitInfo *t=calloc(n?n:1,sizeof *t);
    VkResult result=VK_ERROR_OUT_OF_HOST_MEMORY;
    if(!s||!t)goto done;
    for(uint32_t i=0;i<n;i++) {
        const VkSubmitInfo2 *a=input+i;
        if(a->flags||a->pNext){result=VK_ERROR_FEATURE_NOT_PRESENT;goto done;}
        uint32_t nw=a->waitSemaphoreInfoCount,ns=a->signalSemaphoreInfoCount,nc=a->commandBufferInfoCount;
        VkSemaphore *sem=calloc(nw+ns?nw+ns:1,sizeof *sem);
        uint64_t *values=calloc(nw+ns?nw+ns:1,sizeof *values);
        VkPipelineStageFlags *wait=calloc(nw?nw:1,sizeof *wait);
        VkCommandBuffer *cmd=calloc(nc?nc:1,sizeof *cmd);
        s[i]=(VkSubmitInfo){.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.pNext=t+i,.waitSemaphoreCount=nw,.pWaitSemaphores=sem,.pWaitDstStageMask=wait,.commandBufferCount=nc,.pCommandBuffers=cmd,.signalSemaphoreCount=ns,.pSignalSemaphores=sem?sem+nw:0};
        t[i]=(VkTimelineSemaphoreSubmitInfo){.sType=VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO,.waitSemaphoreValueCount=nw,.pWaitSemaphoreValues=values,.signalSemaphoreValueCount=ns,.pSignalSemaphoreValues=values?values+nw:0};
        if(!sem||!values||!wait||!cmd){result=VK_ERROR_OUT_OF_HOST_MEMORY;goto done;}
        for(uint32_t j=0;j<nw;j++){const VkSemaphoreSubmitInfo *v=a->pWaitSemaphoreInfos+j;if(v->deviceIndex||v->pNext){result=VK_ERROR_FEATURE_NOT_PRESENT;goto done;}sem[j]=v->semaphore;values[j]=v->value;wait[j]=stages(v->stageMask,0);}
        for(uint32_t j=0;j<ns;j++){const VkSemaphoreSubmitInfo *v=a->pSignalSemaphoreInfos+j;if(v->deviceIndex||v->pNext){result=VK_ERROR_FEATURE_NOT_PRESENT;goto done;}sem[nw+j]=v->semaphore;values[nw+j]=v->value;}
        for(uint32_t j=0;j<nc;j++){const VkCommandBufferSubmitInfo *v=a->pCommandBufferInfos+j;if(v->pNext||v->deviceMask>1){result=VK_ERROR_FEATURE_NOT_PRESENT;goto done;}cmd[j]=v->commandBuffer;}
    }
    result=traced_submit(q,n,s,fence,__builtin_return_address(0));
 done:
    if(s)for(uint32_t i=0;i<n;i++){free((void*)s[i].pWaitSemaphores);free((void*)s[i].pWaitDstStageMask);free((void*)s[i].pCommandBuffers);if(t)free((void*)t[i].pWaitSemaphoreValues);}
    free(t);free(s);return result;
}
void pokopia_vkCmdWriteTimestamp2(VkCommandBuffer cb,VkPipelineStageFlags2 stage,VkQueryPool pool,uint32_t query) {
    // BOTTOM waits for all earlier stages. It is conservative for timestamp
    // diagnostics and avoids selecting a later stage's lowest numeric bit.
    vkCmdWriteTimestamp(cb,stage==VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT?VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT:VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,pool,query);
}
VkResult pokopia_vkGetSemaphoreCounterValue(VkDevice d,VkSemaphore s,uint64_t *v) {
    PFN_vkGetSemaphoreCounterValueKHR f=(PFN_vkGetSemaphoreCounterValueKHR)vkGetDeviceProcAddr(d,"vkGetSemaphoreCounterValueKHR");
    return f?f(d,s,v):VK_ERROR_EXTENSION_NOT_PRESENT;
}
VkResult pokopia_vkWaitSemaphores(VkDevice d,const VkSemaphoreWaitInfo *s,uint64_t timeout) {
    PFN_vkWaitSemaphoresKHR f=(PFN_vkWaitSemaphoresKHR)vkGetDeviceProcAddr(d,"vkWaitSemaphoresKHR");
    return f?f(d,s,timeout):VK_ERROR_EXTENSION_NOT_PRESENT;
}
VkResult pokopia_vkSignalSemaphore(VkDevice d,const VkSemaphoreSignalInfo *s) {
    PFN_vkSignalSemaphoreKHR f=(PFN_vkSignalSemaphoreKHR)vkGetDeviceProcAddr(d,"vkSignalSemaphoreKHR");
    return f?f(d,s):VK_ERROR_EXTENSION_NOT_PRESENT;
}
