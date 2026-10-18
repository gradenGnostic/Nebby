#pragma once
#include "battle_adapter.h"
#include <functional>
#include <utility>

namespace BattleHUD {
// Runs on the guest input thread. A renderer may enqueue a semantic request,
// but only this adapter resolves it against the current authentic UI snapshot.
// Coordinates must come from verified title bounds, never guessed layouts.
class TouchAdapter final : public BattleAdapter {
public:
    using CaptureFn = std::function<Snapshot()>;
    TouchAdapter(Title title, CaptureFn capture)
        : title_(title), capture_(std::move(capture)) {}
    Title GetTitle() const override { return title_; }
    Snapshot Capture() override { return capture_(); }
    bool Activate(uint64_t generation, Action action, uint32_t id) override {
        if (phase_ != Phase::Idle) return false;
        const auto state = Capture();
        const auto* choice = FindChoice(state, generation, action, id);
        if (!choice || !choice->authenticTouch ||
            choice->authenticTouch->x >= 320 || choice->authenticTouch->y >= 240)
            return false;
        pending_ = *choice->authenticTouch;
        generation_ = generation;
        action_ = action;
        id_ = id;
        phase_ = Phase::Press;
        return true;
    }
    struct Sample { bool overrideTouch = false, down = false; Touch point{}; };
    // Once per authentic game input update, not once per rendered frame.
    // Always publish a release after an injected press, even if menus change.
    Sample Tick(bool originalTwoScreenLayout = false) {
        if (phase_ == Phase::Release) {
            phase_ = Phase::Idle;
            return {true, false, pending_};
        }
        if (phase_ != Phase::Press) return {};
        const auto state = Capture();
        const auto* choice = FindChoice(state, generation_, action_, id_);
        if (originalTwoScreenLayout || !choice || !choice->authenticTouch ||
            choice->authenticTouch->x != pending_.x ||
            choice->authenticTouch->y != pending_.y) {
            phase_ = Phase::Idle;
            return {};
        }
        phase_ = Phase::Release;
        return {true, true, pending_};
    }
private:
    enum class Phase { Idle, Press, Release };
    Title title_;
    CaptureFn capture_;
    Phase phase_ = Phase::Idle;
    Touch pending_{};
    uint64_t generation_ = 0;
    Action action_ = Action::Advance;
    uint32_t id_ = 0;
};
}
