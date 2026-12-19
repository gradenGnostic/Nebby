#pragma once
#include <optional>
namespace Nebby::SwitchPica {
/* Copy metadata only, never guest-memory callbacks or borrowed image bytes.
   A top/bottom pair is a native frame, not two independent host presents. */
template<class Transfer> struct ScreenPair {
    std::optional<Transfer> top,bottom;
    bool Observe(const Transfer& value) {
        if(value.OutputWidth!=240)return false;
        if(value.OutputHeight==400)top=value;
        else if(value.OutputHeight==320)bottom=value;
        else return false;
        return top.has_value()&&bottom.has_value();
    }
    void Clear(){top.reset();bottom.reset();}
};
}
