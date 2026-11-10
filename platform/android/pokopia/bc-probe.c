#include "bc_decode.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
 uint64_t blocks[4]={0};unsigned char out[256];uint32_t bpp;
 assert(pokopia_bc_target(VK_FORMAT_BC5_SNORM_BLOCK,&bpp)==VK_FORMAT_R8G8_SNORM&&bpp==2);
 ((unsigned char*)blocks)[0]=0;((unsigned char*)blocks)[1]=0xf8; // 565 red
 ((unsigned char*)blocks)[8]=0;((unsigned char*)blocks)[9]=0xf8;
 memset(out,0xa5,sizeof out);assert(pokopia_bc_decode(VK_FORMAT_BC1_RGB_UNORM_BLOCK,(void*)blocks,3,5,out));
 for(int i=0;i<15;i++)assert(out[i*4]==255&&out[i*4+1]==0&&out[i*4+2]==0&&out[i*4+3]==255);
 assert(out[60]==0xa5); // partial edge blocks must not overrun
 memset(blocks,0,sizeof blocks);((signed char*)blocks)[0]=-127;((signed char*)blocks)[1]=-127;
 assert(pokopia_bc_decode(VK_FORMAT_BC4_SNORM_BLOCK,(void*)blocks,4,4,out));
 for(int i=0;i<16;i++)assert((signed char)out[i]==-127);
 memset(blocks,0,sizeof blocks);assert(pokopia_bc_decode(VK_FORMAT_BC6H_UFLOAT_BLOCK,(void*)blocks,4,4,out));
 for(int i=0;i<16;i++){uint16_t alpha;memcpy(&alpha,out+i*8+6,2);assert(alpha==0x3c00);}
 puts("BC_DECODE_RGB_SIGNED_HDR_EDGE=PASS");return 0;
}
