#include <switch.h>
#include <deko3d.h>
#include <cstdio>
static void logl(const char *t){char b[256];int n=snprintf(b,sizeof b,"%s\n",t);svcOutputDebugString(b,(size_t)n);}
int main(void){
  // no consoleInit: it creates a framebuffer window that conflicts with the deko swapchain
  logl("DEKO_PROBE start");
  DkDeviceMaker dm; dkDeviceMakerDefaults(&dm);
  dm.flags = 0;
  DkDevice dev = dkDeviceCreate(&dm);
  logl(dev?"DEKO_PROBE device ok":"DEKO_PROBE device fail");
  if(!dev){for(unsigned i=0;i<20&&appletMainLoop();++i)svcSleepThread(10000000);return 0;}
  DkImageLayoutMaker lm; dkImageLayoutMakerDefaults(&lm,dev);
  lm.flags = DkImageFlags_UsageRender|DkImageFlags_UsagePresent|DkImageFlags_HwCompression;
  lm.format = DkImageFormat_RGBA8_Unorm;
  lm.dimensions[0]=1280; lm.dimensions[1]=720;
  DkImageLayout lay; dkImageLayoutInitialize(&lay,&lm);
  uint32_t align=dkImageLayoutGetAlignment(&lay);
  uint32_t size=(dkImageLayoutGetSize(&lay)+align-1)&~(align-1);
  DkMemBlockMaker mm; dkMemBlockMakerDefaults(&mm,dev,size*2);
  mm.flags=DkMemBlockFlags_GpuCached|DkMemBlockFlags_Image;
  DkMemBlock mem=dkMemBlockCreate(&mm);
  logl(mem?"DEKO_PROBE mem ok":"DEKO_PROBE mem fail");
  DkImage imgs[2]; DkImageView views[2]; const DkImage* ptrs[2];
  for(int i=0;i<2;i++){dkImageInitialize(&imgs[i],&lay,mem,i*size);dkImageViewDefaults(&views[i],&imgs[i]);ptrs[i]=&imgs[i];}
  logl("DEKO_PROBE swapchain enter");
  DkSwapchainMaker sm; dkSwapchainMakerDefaults(&sm,dev,nwindowGetDefault(),ptrs,2);
  DkSwapchain sc=dkSwapchainCreate(&sm);
  logl(sc?"DEKO_PROBE swapchain ok":"DEKO_PROBE swapchain fail");
  logl("DEKO_PROBE done");
  for(unsigned i=0;i<30&&appletMainLoop();++i)svcSleepThread(20000000);
  consoleExit(NULL); return 0;
}
