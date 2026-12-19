# Battle Test Hotkey — Lusamine / Moon EUR 1.0 desktop

**F8 requests a native trainer battle against Lusamine's first team (ID 131).**
No walking, grass, wild-encounter RNG or nearby trainer NPC is required. This
replaces the earlier encounter-roll version, which did not fit the user's save.

## Use

1. Enable **Battle Test Hotkey** in Moon's Mods, and Build / Update Recomp using
   the updated desktop integration. Old executables cannot gain this hook from
   an environment toggle alone. Relaunch manually into the new test session.
2. Load your save and reach an **idle, controllable field**. Focus the game and
   press **F8** once. You do not need to move.
3. Moon's ordinary trainer-battle event owns the transition, opponent, moves,
   party, menus and return/defeat handling. No story trainer is marked defeated
   by a mod-written flag or fake battle UI. Single Screen is independently usable.

Menus, existing battles, focus loss, movie/title/save modules and CRO transitions
block/cancel requests. An action/event currently running on the player must end
before dispatch. Requests expire after five seconds; auto-repeat is ignored.
Only one battle may be in flight; another request is accepted after the native
battle module has been observed loading and unloading. A startup failure stays
latched until restart rather than repeatedly allocating battle events.

**Not valid during cutscenes, dialogue, title screens or an existing battle.**
This is a real trainer battle for UI testing, not an overlay preview or a
guaranteed win. It uses your current party and native first-team Lusamine data
(five level-41 Pokémon), not the later enhanced encounter. Native defeat/whiteout
behavior can still occur *inside the private session*.

## Normal saves are isolated

When this mod is enabled, **before loading the game or native libraries**, the
runtime copies the existing `POKEMOON_NATIVE_FS_ROOT` profile into a new private
`nebby-battle-test-<pid>-<timestamp>` folder under the host temporary directory.
It then routes the entire game session to that copy. On Unix the sandbox root
is mode 0700. The normal profile is only read to make the copy.

HP/experience, money, native results, manual saving and any whiteout affect only
the copied session. **Nothing is copied back.** Close the game and disable the
mod to resume the normal profile. Starting another test session creates another
fresh copy. The sandbox path is printed as `MOON_BATTLE_TEST sandbox=...` and is
retained for inspection, not silently deleted.

Symlinks/special files, a recursive destination, missing source, oversized profile
(over 1 GiB / 50000 files) or copy errors **abort the launch**, never fall back to
writing the original. Copying requires enough local disk space. This is not a
guest-memory rewind: state persists while the same private session remains open.

No normal profile/config selection is persisted. Merely building/running the
fixtures does not access or copy any real save. No automatic game launch/input
and no Switch/Android/Alpha Sapphire deployment are performed.

## Candidate and checks

Isolated local trainer candidate:
`build/desktop/moon-lusamine-test-20261116-233125/`

- `target/release/pokemoon-native`
- `libmoon_triaevum_frontend_native.so` (same F8 query ABI as the prior frontend)
- `verification.json`, build logs and linked-wrapper evidence.

**Not installed or live-gameplay-tested.** Native battle dispatch/visual return
from the user's actual location still need manual acceptance. Use the matching
frontend via `POKEMOON_TRIAEVUM_FRONTEND_LIB` and the normal runtime's existing
game/profile/library arguments/environment. Private game-linked binaries must
not be redistributed. Prior wild candidate remains separately named, not active.

```sh
AOT_FIXTURE=1 NEBBY_RECOMP_CODE_DIR=/path/to/existing/Moon/code bash scripts/test-moon-battle-test.sh
SANITIZE=1 NEBBY_RECOMP_CODE_DIR=/path/to/existing/Moon/code bash scripts/test-moon-battle-test.sh
cargo test --offline --locked -p nebby-core
```

Checks cover F8 edges/window/focus, disabled behavior, idle-player/native caller
and singleton guards, readable signatures, writable/aligned guest stack, guest
frame preservation, expiry and duplicate suppression, profile-copy isolation,
link rejection and fail-closed errors. The optional local-AOT fixture executes
the **actual compiled CallTrainer budget gate and native field return epilogue**;
it does not run a full game/battle. Host guard tests also run under ASan/UBSan.

## Native route / provenance

- SDL sends a one-shot request only. The cooperative runtime checks module/UI
  context and requires the private test sandbox to exist before allowing it.
- `m040_f_00021E80` is wrapped only at FieldRo +0x21e80 with native caller return
  +0x21c70 (the parent's idle event branch). Live GameManager must match the
  retail singleton; player event/action counters must be idle. Continuations and
  unknown contexts pass through unchanged.
- The wrapper builds the exact native field frame (`push r4-r8,lr`, 0x30 locals)
  on its checked writable guest stack. The 0x14-byte `TrainerBattleParam` has
  trainer 131 at +4; no partner/secondary trainer, special flags or forced effect.
  It dispatches to **0x0038a440**, exported as
  `Field::EventBattleCall::CallTrainer(GameManager*, TrainerBattleParam const&, u32)`.
  The native event factory/enqueue/initialization runs normally.
- Native return is FieldRo +0x22598, the verified handled-event epilogue. The
  original caller receives result 1 and performs its regular event cleanup.
  Parameters and saved registers remain on the guest stack across budget yields
  and SVCs; no host-stack Context is retained and no synchronous guest loop runs
  inside a host frame callback. Only stack memory is written, not ROM or saves.
- The old RNG wrap is removed. Runtime instructions for field prologue/epilogue,
  CallTrainer and GameManager singleton getter are signature-checked before use.

Read-only source of truth: the user's CXI `static.crs` export names, FieldRo's
internal relocation/script table (`CallTrainerBattleCore` at +0x1244c), existing
native generated instructions, and ROM `/a/1/0/5`, `/a/1/0/6` trainer records.
English `/a/0/3/2` text entry 105 independently identifies IDs 131 and 158 as
Lusamine; the ordinary first team is 131. Extracted data stays outside the repo
under the approved cache `moon-trainer-test-recon/`.

Format research only (no donor implementation copied):
[pk3DS GARC references](https://github.com/kwsch/pk3DS/blob/master/pk3DS.Core/Game/GARCReference.cs),
[trainer records](https://github.com/kwsch/pk3DS/blob/master/pk3DS.Core/Structures/Gen7/TrainerData7.cs),
[text format](https://github.com/kwsch/pk3DS/blob/master/pk3DS.Core/TextFile.cs).
