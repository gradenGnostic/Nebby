// Build-time shader compilation using the existing desktop translator and owned
// captured inputs. This runs no guest game code and requires no emulated CPU.
#include "gfx.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int __wrap_main(int argc,char **argv) {
 if(argc!=2){fprintf(stderr,"usage: prepare-shaders INPUT-DIRECTORY\n");return 1;}
 uint32_t subgroup[3]={16,16,16};gfx_shader_set_host(0,64,subgroup,8);
 DIR *d=opendir(argv[1]);if(!d){perror(argv[1]);return 1;}
 uint8_t (*ids)[32]=calloc(4096,32);size_t n=0;struct dirent *e;
 while((e=readdir(d))) {
  if(strlen(e->d_name)!=67||strcmp(e->d_name+64,".in"))continue;
  if(n>=4096){fprintf(stderr,"too many input shaders\n");return 1;}
  for(unsigned i=0;i<32;i++){unsigned v;if(sscanf(e->d_name+2*i,"%2x",&v)!=1)return 1;ids[n][i]=(uint8_t)v;}
  n++;
 }
 closedir(d);const GfxShader **out=calloc(n,sizeof *out);
 gfx_shader_prewarm((const uint8_t(*)[32])ids,n,out,2,2);
 size_t success=0;for(size_t i=0;i<n;i++)if(out[i])success++;
 printf("MALI_SHADER_INPUTS=%zu COMPILED=%zu FAILED=%zu\n",n,success,n-success);
 free(ids);free(out);return success==n?0:1;
}
