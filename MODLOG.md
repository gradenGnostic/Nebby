# Nebby Trainer — PC first

2026-10-20: User requested a trainer under Nebby Mods: free camera, visual model
changer, infinite player HP, 10x EXP and walk through walls. PC Moon first;
Android only when explicitly requested. Shared settings/UI with title-specific,
revision-checked native adapters. Other games must not accept Moon addresses.

Recon: native AOT GNU-wrap mods exist under mods/modern-camera. Moon EUR1.0
code identity fbe0ce6da21542542f49645fff78ba1b7e5e7cc172ce4daceeb5c26ab54adba1.
Retail symbol inventory/private generated C consulted for semantic hooks:
CoreParam::AddExp 0031D6C4, SetHp0031A430, GetHp00492C28. SetHp is shared by
opponents: no blanket suppression. Existing safe free-field camera ownership
checks are reusable. Do not edit generated game C or user saves. Tests use a
separate copied save profile; back up before any modded game launch.

Knowledge base um kb search Pokemon Moon: no results. Primary community refs:
https://github.com/AnalogMan151/sumoCheatMenu
https://github.com/biometrix76/AlolanCTRPluginFramework
Use as research, not raw patch writes: recomp code patches don't affect AOT.

Trainer paused at user's explicit request; KEEP all changes. UI/preferences,
EXP/WTW AOT override sources, HP/free-camera code exist but no native runtime
build or real-game cheat verification yet. Model changer not implemented. Unit
C test needs -lm and minor warning cleanup. Root core24 tests and UI cargo check
passed before later native edits. No user save changed by trainer work.

New task: small PC Moon multiplayer presence mod. Two players see each other
move; game worlds, NPCs, battle, progression and saves stay independent. Need
actual cosmetic avatar rendering, same-scene gating and nonblocking two-peer
transport. Investigating player ModelInstanceNode clone, not retail networking.

2026-10-20 PC presence proof achieved. New mods/overworld-presence contains
Host/Join preferences, Mods UI, bounded nonblocking two-peer UDP pose transport
(20 Hz, room/session/sequence checks, 3-second disconnect), and Moon EUR1.0
cosmetic model adapter. No gameplay events, NPC state, battle or save data cross
the socket. Managed native build tracks/includes the adapter and checks the
runtime presence capability. Trainer stays paused and all trainer changes kept.

Verified with TWO actual Moon PC processes using separate COPIED saves:
bidirectional avatar rendering and movement, visibility suppressed while the
other player opens the menu, visibility restored afterward, disconnect hides
the avatar. Walked stairs and triggered the throne camera event without crash.
Area unload/destruction cleanup remains unverified; prototype instructions say
same area, relaunch both after changing areas. Room is manual grouping, NOT an
automatic map identity. Outfits/animations are not synced: remote avatar borrows
receiver's local outfit and stands in the default pose while moving/turning.

Critical retail details: movement model player+F8 -> BaseModel+4 is the hidden
skeleton root. Visible clothing parts are factory00328720 instances whose third
argument references that root; factory003286C0 uses external shared resources.
Clone the root and nine joint-reference parts, retarget their reference to the
cloned root. The effective render hook is f_00334ED8 (DrawManager list insertion),
called across generated translation units from code076. Inject matching cloned
parts there. SceneRenderPath::SetDrawableNode and permanent ModelRenderPath list
hooks were ineffective and removed. GNU --wrap cannot reliably intercept calls
within the same generated C translation unit. Keep this in mind for lifecycle
hooks and the paused trainer. SRT XYZ+20, scale+2C, quaternion+38, dirty flags+78
verified against original BaseModel getters/setters. Nested factory calls need
more than 8 KiB guest stack (one helper allocates 0x2080); use a preserved 32 KiB
slice. Guest calls stay on the cooperative game thread; sockets run host-side.

Validation: nebby-core 25 tests passed; UDP transport 2 tests passed; nebby-ui
dev build and isolated Moon presence release build passed. Runtime capabilities:
presence=true, trainer=false. Trainer AOT overrides still not regenerated/tested.
No Android edits in this task. Isolated binary:
workspace/static-recomp-work/native-renderer/moon-presence-target/release/pokemoon-native.
Normal UI requires Build / Update Recomp once to rebuild its managed runtime.

Proof screenshots/logs and lab saves:
data/presence-lab/20261020-164434/proof/. Test processes stopped. Original PC
save SHA256 remains df957fd441cd9afba88e13c6d224a0c69934c90673d172fabaad1e06193396c2.
See mods/overworld-presence/README.md for setup and prototype limits.

### 2026-10-20 — Local multiplayer recording launcher

- Added `scripts/record-moon-multiplayer.py`: starts two PC Moon clients and a
  loopback-only UDP relay using the current protocol 2 presence runtime.
- Copies the existing PC save filesystem separately for both clients; records
  the source SHA256 and keeps session logs/copies in `data/multiplayer-recordings`.
- Optional X11 window placement, prerequisite dry-run and owned-child cleanup.
- Verified prerequisites against the installed runtime and original save; tested
  unchanged bidirectional relay forwarding and rejection of a third endpoint.
- Stopped the earlier sync-test clients/proxy. No new gameplay session launched.
