#pragma once
#include <array>
#include <cstdint>
#include <stdexcept>

namespace Nebby::SwitchPica {
// Tokens name recorded frame generations, not elapsed CPU frames. A token
// becomes complete ONLY after that generation's submitted fence succeeds.
class GpuCompletion {
public:
    struct Slot { uint64_t token=0; bool submitted=false; };
    uint64_t begin(unsigned slot) {
        if (slot>=slots.size() || slots[slot].token) throw std::logic_error("GPU slot still owned");
        current=++issued;
        slots[slot]={current,false};
        return current;
    }
    void submitted(unsigned slot) {
        if (!slots.at(slot).token) throw std::logic_error("submit without recording");
        slots[slot].submitted=true;
    }
    uint64_t owner(unsigned slot) const { return slots.at(slot).token; }
    void complete(unsigned slot, uint64_t token, bool success) {
        const auto s=slots.at(slot);
        if (!success || !s.token || token!=s.token || !s.submitted)
            throw std::logic_error("GPU completion not established for this generation");
        // Single ordered render queue: completion of N also covers N-1.
        completed = completed>s.token ? completed:s.token;
        slots[slot]={};
    }
    bool safe(uint64_t token) const { return token<=completed; }
    uint64_t latest() const { return current; }
    uint64_t done() const { return completed; }
private:
    std::array<Slot,2> slots{};
    uint64_t issued=0,current=0,completed=0;
};
}
