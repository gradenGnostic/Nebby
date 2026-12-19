#pragma once
#include <cstddef>
#include <cstdint>

namespace Nebby::SwitchPica {
// A synchronous producer-only borrow. Never store the returned pointer in a job,
// draw packet or resource snapshot; those continue to require owned bytes.
using GuestView = const uint8_t* (*)(void*, uint32_t, size_t);
class ScopedGuestView {
    inline static thread_local ScopedGuestView* current_ = nullptr;
    ScopedGuestView* previous_;
    void* context_;
    GuestView view_;
public:
    ScopedGuestView(void* context, GuestView view)
        : previous_(current_),context_(context),view_(view) { current_=this; }
    ~ScopedGuestView(){current_=previous_;}
    ScopedGuestView(const ScopedGuestView&)=delete;
    ScopedGuestView& operator=(const ScopedGuestView&)=delete;
    static const uint8_t* Read(void* context,uint32_t address,size_t size){
        if(!current_||context!=current_->context_||!current_->view_||!size||
           size>(64U<<20)||uint64_t(address)+size>(uint64_t{1}<<32))return nullptr;
        return current_->view_(context,address,size);
    }
};
}
