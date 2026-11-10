// Nebby SDL3 Android boundary for the existing native Pokopia runtime.
#include <SDL3/SDL.h>
#include <android/log.h>
#include <jni.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <mutex>
#include <cstdint>
#include <algorithm>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
extern "C" int pokopia_main(int,char**);
static std::mutex input_lock;
static uint64_t input_buttons;
static uint64_t input_latch_until[64];
extern "C" uint64_t pokopia_input_frame_count(void);
static int32_t input_sticks[4];
extern "C" void pokopia_android_input_state(uint64_t *buttons,int32_t *sticks) {
    std::lock_guard<std::mutex> guard(input_lock); *buttons=input_buttons;
    uint64_t frame=pokopia_input_frame_count();
    for(unsigned i=0;i<64;i++)if(frame<input_latch_until[i])*buttons|=1ull<<i;
    static uint64_t reported;static unsigned samples;
    if(*buttons!=reported&&samples++<32){fprintf(stderr,"Android guest input frame=%llu buttons=%#llx\n",(unsigned long long)frame,(unsigned long long)*buttons);reported=*buttons;}
    std::copy(input_sticks,input_sticks+4,sticks);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nebby_moon_PokopiaGameActivity_nativeInput(JNIEnv*,jobject,jint buttons,jfloat x,jfloat y,jfloat rx,jfloat ry) {
    constexpr unsigned bits[]={0,1,11,10,14,12,13,15,7,6,2,3,8,9};
    std::lock_guard<std::mutex> guard(input_lock);uint64_t previous=input_buttons;input_buttons=0;
    for(unsigned i=0;i<14;i++)if((unsigned)buttons&(1u<<i))input_buttons|=1ull<<bits[i];
    uint64_t rising=input_buttons&~previous,frame=pokopia_input_frame_count();
    for(unsigned i=0;i<64;i++)if(rising&(1ull<<i))input_latch_until[i]=frame+2;
    if(input_buttons!=previous)__android_log_print(ANDROID_LOG_INFO,"NebbyPokopia","touch input raw=%x guest=%llx frame=%llu",buttons,(unsigned long long)input_buttons,(unsigned long long)frame);
    float axes[]={x,y,rx,ry};for(unsigned i=0;i<4;i++)input_sticks[i]=(int32_t)(std::clamp(axes[i],-1.f,1.f)*32767.f);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nebby_moon_PokopiaGameActivity_nativeResetInput(JNIEnv*,jobject) {
    std::lock_guard<std::mutex> guard(input_lock);input_buttons=0;
    std::fill(input_sticks,input_sticks+4,0);std::fill(input_latch_until,input_latch_until+64,0);
}
extern "C" __attribute__((visibility("default"))) int SDL_main(int argc,char **argv) {
    if(argc<2)return 1;
    const std::string root=argv[1];
    mkdir(root.c_str(),0700);chdir(root.c_str());
    const std::string log=root+"/pokopia-boot.log";
    int fd=open(log.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0600);
    if(fd>=0){dup2(fd,1);dup2(fd,2);close(fd);setvbuf(stdout,nullptr,_IOLBF,0);setvbuf(stderr,nullptr,_IOLBF,0);}
    __android_log_print(ANDROID_LOG_INFO,"NebbyPokopia","native library loaded; startup log %s",log.c_str());
    fprintf(stderr,"NEBBY_POKOPIA_LIBRARY_LOADED=1 ABI=arm64-v8a\n");
    setenv("POKOPIA_ANDROID_RUNTIME_DIR",(root+"/runtime").c_str(),1);
    setenv("TOTK_ROMFS_INDEX",(root+"/runtime/romfs-index.bin").c_str(),1);
    setenv("TOTK_FPS_LIMIT","30",1);
    FILE *quality_file=fopen((root+"/runtime/low-graphics").c_str(),"r");
    // Android defaults to the low-end profile; the private file can opt out.
    int low_graphics=1;
    if(quality_file){low_graphics=fgetc(quality_file)=='1';fclose(quality_file);}
    char render_scale[16]="0.25";
    FILE *scale_file=fopen((root+"/runtime/render-scale").c_str(),"r");
    if(scale_file){if(!fgets(render_scale,sizeof render_scale,scale_file))strcpy(render_scale,low_graphics?"0.25":"0.5");fclose(scale_file);render_scale[strcspn(render_scale,"\r\n")]=0;}
    else strcpy(render_scale,low_graphics?"0.25":"0.5");
    setenv("POKOPIA_RENDER_SCALE",render_scale,1);
    setenv("TOTK_LOW_END",low_graphics?"1":"0",1);
    FILE *shadow_file=fopen((root+"/runtime/no-shadows").c_str(),"r");
    int no_shadows=shadow_file && fgetc(shadow_file)=='1';
    if(shadow_file)fclose(shadow_file);
    setenv("TOTK_NO_SHADOWS",no_shadows?"1":"0",1);

    // Mali shares physical RAM with Android and the guest. The desktop 90%
    // heap threshold leaves almost no headroom; only reconstructible released
    // textures are eligible for the renderer's existing pressure eviction.
    setenv("TOTK_TEX_VRAM_PRESSURE",low_graphics?"20":"30",1);
    fprintf(stderr,"POKOPIA_LOW_END=%d%s\n",low_graphics,low_graphics?" (mip bias +1, anisotropy 1x on mipmapped colour samplers)":"");
    setenv("TOTK_ASYNC_PREEMPT","0",1);
    setenv("TOTK_FREEZE_IDLE","0",1);
    setenv("TOTK_AUDIO_OUT_LATENCY_MS","40",1);
    setenv("TOTK_MIRROR_MB","0",1);
    setenv("TOTK_MEMORY","import",1);
    setenv("TOTK_SHADOW","1",1);
    setenv("TOTK_VRAM_HEADROOM","0",1);
    setenv("TOTK_VK_RECORDER","0",1);
    // Validation is useful for fault diagnosis, but costly during gameplay.
    // Keep it available through the private runtime/validation switch.
    FILE *validation_file=fopen((root+"/runtime/validation").c_str(),"r");
    int validation=validation_file && fgetc(validation_file)=='1';
    if(validation_file)fclose(validation_file);
    setenv("TOTK_VK_VALIDATION",validation?"1":"0",1);
    // Android's global gpu_debug_layers setting can inject the validation
    // layer even when the app does not ask for it. The loader honours this
    // disable list, so release/benchmark runs stay on the fast path while the
    // runtime/validation file still enables validation explicitly for debug.
    if(!validation)setenv("VK_LOADER_LAYERS_DISABLE","VK_LAYER_KHRONOS_validation",1);
    else unsetenv("VK_LOADER_LAYERS_DISABLE");
    FILE *freeze_file=fopen((root+"/runtime/shadow-freeze").c_str(),"r");
    int freeze=freeze_file && fgetc(freeze_file)=='1';
    if(freeze_file)fclose(freeze_file);
    setenv("NEBBY_SHADOW_FREEZE",freeze?"1":"0",1);
    FILE *trace_file=fopen((root+"/runtime/gpu-trace").c_str(),"r");
    int trace=trace_file && fgetc(trace_file)=='1';
    if(trace_file)fclose(trace_file);
    setenv("NEBBY_GPU_TRACE",trace?"1":"0",1);
    // Private diagnostic switch: 1 per-op completion; 2 shadow CPU ownership.
    char sync_mode[2]={'2',0};
    FILE *sync_file=fopen((root+"/runtime/gpu-sync-mode").c_str(),"r");
    if(sync_file){int value=fgetc(sync_file);if(value>='1'&&value<='4')sync_mode[0]=(char)value;fclose(sync_file);}
    setenv("NEBBY_GPU_SYNC_MODE",sync_mode,1);
    fprintf(stderr,"NEBBY_GPU_SYNC_MODE=%s\n",sync_mode);
    setenv("TOTK_XLATE",(root+"/runtime/totk_xlate").c_str(),1);
    setenv("TOTK_SHADER_CACHE",(root+"/runtime/shader-cache").c_str(),1);
    std::string exefs=root+"/exefs",romfs=root+"/romfs",profile=root+"/profile";
    // Local performance experiments can use a copied profile without changing
    // the player's save. The fixed alternate path cannot escape the app root.
    FILE *isolated_file=fopen((root+"/runtime/isolated-profile").c_str(),"r");
    int isolated=isolated_file && fgetc(isolated_file)=='1';
    if(isolated_file)fclose(isolated_file);
    if(isolated){profile=root+"/profile-perf";fprintf(stderr,"Pokopia isolated performance profile: %s\n",profile.c_str());}
    char name[]="pokopia",ex[]="--exefs",ro[]="--romfs",pr[]="--profile";
    char *args[]={name,ex,exefs.data(),ro,romfs.data(),pr,profile.data(),nullptr};
    return pokopia_main(7,args);
}
