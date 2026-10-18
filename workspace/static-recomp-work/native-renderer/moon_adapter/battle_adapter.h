#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Owned snapshots only: never retain pointers into guest memory across frames.
namespace BattleHUD {
enum class Title { Moon, AlphaSapphire, XY, UltraSunMoon };
enum class Page { Hidden, Commands, Moves, Party, Target, Confirm, Prompt, Unsupported };
enum class Action { Fight, Bag, Pokemon, Run, Move, Party, Target, Yes, No, Advance, Back };
struct Touch { uint16_t x, y; };
struct Choice {
    Action action;
    uint32_t id;
    std::string label;
    std::optional<unsigned> pp, maxPp;
    bool enabled = false;
    std::optional<Touch> authenticTouch;
};
struct Snapshot {
    uint64_t generation = 0;
    Page page = Page::Hidden;
    std::vector<Choice> choices;
    std::optional<uint32_t> selected;
    std::string prompt;
    bool animating = false;
    // Present only when the title verifies an authentic cancel/back action.
    // Absence preserves the game's original B/back handling.
    std::optional<Choice> cancel;
};
class BattleAdapter {
public:
    virtual ~BattleAdapter() = default;
    virtual Title GetTitle() const = 0;
    virtual Snapshot Capture() = 0;
    // Must reject stale generations, disabled choices and unsupported pages.
    // Implementations dispatch authentic game actions, not battle mechanics.
    virtual bool Activate(uint64_t generation, Action action, uint32_t id) = 0;
};
inline bool Interactive(const Snapshot& state) {
    return !state.animating && state.page != Page::Hidden &&
           state.page != Page::Unsupported;
}
inline const Choice* FindChoice(const Snapshot& state, uint64_t generation,
                                Action action, uint32_t id) {
    if (!Interactive(state) || generation != state.generation) return nullptr;
    for (const auto& choice : state.choices)
        if (choice.enabled && choice.action == action && choice.id == id)
            return &choice;
    if(state.cancel&&state.cancel->enabled&&state.cancel->action==action&&state.cancel->id==id)
        return &*state.cancel;
    return nullptr;
}
}
