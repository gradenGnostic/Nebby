// BC fallbacks for devices without textureCompressionBC. Decoder: bcdec v0.985,
// Sergii Kudlai, MIT/Unlicense; intact third_party header includes license text.
#include "bc_decode.h"
#include <string.h>
#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#define BCDEC_BC4BC5_PRECISE
#include "third_party/bcdec.h"
VkFormat pokopia_bc_target(VkFormat f,uint32_t *bpp) {
    if(!bpp)return VK_FORMAT_UNDEFINED;
    if(f<VK_FORMAT_BC1_RGB_UNORM_BLOCK||f>VK_FORMAT_BC7_SRGB_BLOCK){*bpp=0;return VK_FORMAT_UNDEFINED;}
    switch(f) {
    case VK_FORMAT_BC4_UNORM_BLOCK:*bpp=1;return VK_FORMAT_R8_UNORM;
    case VK_FORMAT_BC4_SNORM_BLOCK:*bpp=1;return VK_FORMAT_R8_SNORM;
    case VK_FORMAT_BC5_UNORM_BLOCK:*bpp=2;return VK_FORMAT_R8G8_UNORM;
    case VK_FORMAT_BC5_SNORM_BLOCK:*bpp=2;return VK_FORMAT_R8G8_SNORM;
    case VK_FORMAT_BC6H_UFLOAT_BLOCK:case VK_FORMAT_BC6H_SFLOAT_BLOCK:*bpp=8;return VK_FORMAT_R16G16B16A16_SFLOAT;
    case VK_FORMAT_BC1_RGB_SRGB_BLOCK:case VK_FORMAT_BC1_RGBA_SRGB_BLOCK:case VK_FORMAT_BC2_SRGB_BLOCK:case VK_FORMAT_BC3_SRGB_BLOCK:case VK_FORMAT_BC7_SRGB_BLOCK:*bpp=4;return VK_FORMAT_R8G8B8A8_SRGB;
    default:*bpp=4;return VK_FORMAT_R8G8B8A8_UNORM;
    }
}
int pokopia_bc_decode(VkFormat f,const uint8_t *blocks,uint32_t w,uint32_t h,uint8_t *out) {
    uint32_t bpp=0;if(!blocks||!out||!w||!h||pokopia_bc_target(f,&bpp)==VK_FORMAT_UNDEFINED)return 0;
    unsigned block_bytes=(f<=VK_FORMAT_BC1_RGBA_SRGB_BLOCK||f==VK_FORMAT_BC4_UNORM_BLOCK||f==VK_FORMAT_BC4_SNORM_BLOCK)?8:16;
    uint32_t wb=(w+3)/4,hb=(h+3)/4;
    for(uint32_t by=0;by<hb;by++)for(uint32_t bx=0;bx<wb;bx++) {
        const uint8_t *src=blocks+((uint64_t)by*wb+bx)*block_bytes;
        // Aligned scratch is important for bcdec's half/word stores on ARM.
        uint16_t scratch[16*4]={0};uint8_t *p=(uint8_t*)scratch;int pitch=4*bpp;
        switch(f) {
        case VK_FORMAT_BC1_RGB_UNORM_BLOCK:case VK_FORMAT_BC1_RGB_SRGB_BLOCK:case VK_FORMAT_BC1_RGBA_UNORM_BLOCK:case VK_FORMAT_BC1_RGBA_SRGB_BLOCK:
            bcdec_bc1(src,p,pitch);
            if(f==VK_FORMAT_BC1_RGB_UNORM_BLOCK||f==VK_FORMAT_BC1_RGB_SRGB_BLOCK)for(unsigned i=0;i<16;i++)p[i*4+3]=255;
            break;
        case VK_FORMAT_BC2_UNORM_BLOCK:case VK_FORMAT_BC2_SRGB_BLOCK:bcdec_bc2(src,p,pitch);break;
        case VK_FORMAT_BC3_UNORM_BLOCK:case VK_FORMAT_BC3_SRGB_BLOCK:bcdec_bc3(src,p,pitch);break;
        case VK_FORMAT_BC4_UNORM_BLOCK:case VK_FORMAT_BC4_SNORM_BLOCK:bcdec_bc4(src,p,pitch,f==VK_FORMAT_BC4_SNORM_BLOCK);break;
        case VK_FORMAT_BC5_UNORM_BLOCK:case VK_FORMAT_BC5_SNORM_BLOCK:bcdec_bc5(src,p,pitch,f==VK_FORMAT_BC5_SNORM_BLOCK);break;
        case VK_FORMAT_BC6H_UFLOAT_BLOCK:case VK_FORMAT_BC6H_SFLOAT_BLOCK:{
            uint16_t rgb[16*3];bcdec_bc6h_half(src,rgb,12,f==VK_FORMAT_BC6H_SFLOAT_BLOCK);
            for(unsigned i=0;i<16;i++){scratch[i*4]=rgb[i*3];scratch[i*4+1]=rgb[i*3+1];scratch[i*4+2]=rgb[i*3+2];scratch[i*4+3]=0x3c00;}break;
        }
        default:bcdec_bc7(src,p,pitch);break;
        }
        uint32_t nw=w-bx*4<4?w-bx*4:4,nh=h-by*4<4?h-by*4:4;
        for(uint32_t y=0;y<nh;y++)memcpy(out+((uint64_t)(by*4+y)*w+bx*4)*bpp,p+y*pitch,nw*bpp);
    }
    return 1;
}
