#ifdef _WIN32
#include <windows.h>
#endif
#include <cstdlib>
#include <new>
#include <stdexcept>
#include "SharedExternal.h"

namespace {
bool destroyed=false;
int freed=0;
void NRI_CALL Free(void*,void* memory){
    if(!destroyed)throw std::runtime_error("freed before destructor");
    ++freed;
    std::free(memory);
}
struct Device final:nri::DeviceBase{
    nri::DeviceDesc description{};
    explicit Device(const nri::AllocationCallbacks& callbacks):DeviceBase({},callbacks){}
    const nri::DeviceDesc& GetDesc()const override{return description;}
    void Destruct()override{}
};
struct Object{
    Device* device;
    ~Object(){destroyed=true;device=nullptr;}
    Device& GetDevice()const{
        if(destroyed)throw std::runtime_error("GetDevice after object lifetime ended");
        return *device;
    }
};
}
int main(){
    nri::AllocationCallbacks callbacks{};
    callbacks.Free=Free;
    Device device(callbacks);
    auto* memory=std::malloc(sizeof(Object));
    if(!memory)throw std::bad_alloc();
    auto* object=new(memory)Object{&device};
    nri::Destroy<Object>(nullptr);
    nri::Destroy(object);
    if(!destroyed||freed!=1)throw std::runtime_error("invalid destruction/free count");
    return 0;
}
