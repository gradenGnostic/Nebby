#pragma once
// Host-rendered X menu state. It owns only presentation and cursor state; the
// retail FieldMenu still performs every action through a native touch.
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace MoonNativeXMenu {
enum ButtonBits : uint32_t {
    A=1u<<0,B=1u<<1,Select=1u<<2,Start=1u<<3,Right=1u<<4,Left=1u<<5,
    Up=1u<<6,Down=1u<<7,R=1u<<8,L=1u<<9,X=1u<<10,Y=1u<<11,
};
struct Entry {
    const char* Label;
    const char* Sub;
    uint8_t Col,Row;
    uint16_t NativeX,NativeY;
    uint32_t Color;
};
// Moon page 1: the six pills visible in the retail X menu. The native taps
// are bottom-screen coordinates, verified from the same 320x240 layout.
inline constexpr Entry Entries[]={
    {"Pokémon","TEAM",0,0, 88, 48,0x00A860},
    {"Pokédex","DEX", 1,0,230, 48,0xE82C40},
    {"Bag",    "ITEMS",0,1, 88,108,0xF47C14},
    {"Save",   "GAME",1,1,230,108,0x11B6FF},
    {"Quick Link","LINK",0,2, 88,168,0x1048E0},
    {"Festival Plaza","FEST",1,2,230,168,0x10A4AA},
};
inline constexpr unsigned Count=sizeof(Entries)/sizeof(Entries[0]);
inline std::atomic<bool> Active{false};
inline std::atomic<int> Cursor{0};
inline std::atomic<uint32_t> Queued{0};       // valid bit + x/y
inline std::atomic<int> QueuedFrames{0};
inline std::atomic<uint32_t> Pending{0};      // valid bit + x/y
inline std::atomic<int> PendingFrames{0};

inline void SetActive(bool value){Active=value;}
inline void Reset(){Cursor=0;Queued=0;QueuedFrames=0;Pending=0;PendingFrames=0;}
inline void QueueTap(uint16_t x,uint16_t y){
    Queued.store(0x80000000u|(uint32_t(x&0x7fff)<<16)|y);QueuedFrames=4;
}
inline void QueueAfter(uint16_t x,uint16_t y,int frames){
    Pending.store(0x80000000u|(uint32_t(x&0x7fff)<<16)|y);PendingFrames=frames;
}
inline bool ConsumeTouch(uint16_t&x,uint16_t&y){
    if(QueuedFrames.load()>0){
        const auto value=Queued.load();x=uint16_t((value>>16)&0x7fff);y=uint16_t(value&0xffff);
        if(--QueuedFrames<=0)Queued=0;
        return true;
    }
    if(PendingFrames.load()>0){
        if(--PendingFrames<=0){
            const auto value=Pending.load();Pending=0;
            QueueTap(uint16_t((value>>16)&0x7fff),uint16_t(value&0xffff));
            return ConsumeTouch(x,y);
        }
    }
    return false;
}
inline void Move(int dx,int dy){
    if(Active&&Cursor>=0&&Cursor<int(Count)){
        int best=-1,bestScore=1<<30;
        const auto& f=Entries[Cursor];
        for(unsigned i=0;i<Count;++i){
            const auto& c=Entries[i];
            int score;
            if(dx){
                if(c.Row!=f.Row||(int(c.Col)-int(f.Col))*dx<=0)continue;
                score=(int(c.Col)-int(f.Col))*dx;
            }else if(dy){
                if(c.Col!=f.Col||(int(c.Row)-int(f.Row))*dy<=0)continue;
                score=(int(c.Row)-int(f.Row))*dy*100;
            }else continue;
            if(score<bestScore){bestScore=score;best=i;}
        }
        if(best>=0)Cursor=best;
    }
}
namespace MoonNativeParty {
using MoonNativeXMenu::A;using MoonNativeXMenu::B;using MoonNativeXMenu::Up;using MoonNativeXMenu::Down;using MoonNativeXMenu::Left;using MoonNativeXMenu::Right;
enum Kind : uint8_t { List=0, Actions=1 };
inline std::atomic<bool> Requested{false};
inline std::atomic<bool> Active{false};
inline std::atomic<uint8_t> Mode{List};
inline std::atomic<int> Cursor{0};
inline std::atomic<int> Action{0};
inline std::atomic<int> Count{0};
inline constexpr uint16_t SlotTaps[6][2]={{87,35},{247,52},{87,95},{247,112},{87,155},{247,172}};
inline constexpr uint16_t ActionTaps[4][2]={{266,134},{266,162},{266,190},{266,218}};
inline void SetActive(bool v){Active=v;}
inline void Reset(){Requested=false;Active=false;Mode=List;Cursor=0;Action=0;}
inline void Press(uint32_t buttons){
    if(!Active)return;
    const bool actions=Mode.load()==Actions;
    if(buttons&B){
        if(actions){Mode=List;MoonNativeXMenu::QueueTap(266,218);}
        else{MoonNativeXMenu::QueueTap(16,223);Requested=false;}
        return;
    }
    if(actions){
        if(buttons&Up)Action=std::max(0,Action.load()-1);
        if(buttons&Down)Action=std::min(3,Action.load()+1);
        if(buttons&A){
            const int a=Action.load();
            MoonNativeXMenu::QueueTap(ActionTaps[a][0],ActionTaps[a][1]);
            if(a==3){Mode=List;Action=0;}
            else if(a==0){Requested=false;Active=false;}
            else {Mode=List;Action=0;}
        }
        return;
    }
    const int count=std::clamp(Count.load(),0,6);
    if(buttons&Up)Cursor=std::max(0,Cursor.load()-2);
    if(buttons&Down)Cursor=std::min(std::max(0,count-1),Cursor.load()+2);
    if(buttons&Left)Cursor=std::max(0,Cursor.load()-1);
    if(buttons&Right)Cursor=std::min(std::max(0,count-1),Cursor.load()+1);
    if(buttons&A){
        const int i=Cursor.load();
        if(i>=0&&i<count&&i<6){
            MoonNativeXMenu::QueueTap(SlotTaps[i][0],SlotTaps[i][1]);
            Mode=Actions;Action=0;
        }
    }
}
} // namespace MoonNativeParty

inline void Press(uint32_t buttons){
    if(!Active)return;
    if(buttons&Up)Move(0,-1);
    if(buttons&Down)Move(0,1);
    if(buttons&Left)Move(-1,0);
    if(buttons&Right)Move(1,0);
    if(buttons&B){QueueTap(16,224);return;}
    if(buttons&A){
        const int i=Cursor.load();
        if(i>=0&&i<int(Count)){
            if(std::getenv("MOON_NATIVE_XMENU_TRACE"))std::fprintf(stderr,"MOON_XMENU_A cursor=%d tap=%u,%u\n",i,Entries[i].NativeX,Entries[i].NativeY);
            MoonNativeParty::Requested=(i==0);
            QueueTap(Entries[i].NativeX,Entries[i].NativeY);
        }
    }
}
} // namespace MoonNativeXMenu

