# Moon Multiplayer Presence (PC prototype)

Two players can see each other move and turn in Pokémon Moon EUR 1.0.
Each game keeps its own world, battles, NPCs, progression and save.

1. On both PCs, enable **Moon Multiplayer Presence** in Nebby's Mods.
2. Run **Build / Update Recomp** to include the native adapter.
3. One player chooses **Host**, normally UDP port `27860`.
4. The other chooses **Join** and enters the host's LAN IPv4 address and port,
   for example `192.168.1.20:27860`. Use the same room text on both PCs.
5. Launch Moon and load the same area on both games.

Use `127.0.0.1:27860` only when both games run on the same PC, with separate
Nebby data/save directories. The host's firewall must allow the chosen UDP port.
No router changes are needed for two PCs on the same LAN.

This first version sends position and facing at up to 20 updates per second.
The remote avatar borrows the receiving player's local model and clothing;
outfits and walking animations are not synchronized. Avatars have no collision,
AI, interaction or effect on gameplay. A disconnected peer disappears after
three seconds. Menus and scripted camera scenes suppress presence.

Area selection is manual: the room does not identify or synchronize maps.
Stay in the same area for the test; relaunch both games after changing areas.
This is a LAN prototype, with no matchmaking or internet relay.

Verified with two independent PC Moon processes and copied saves at the Pokémon
League: avatars render on both sides, movement in either game reaches the other,
and disconnect hides the avatar. Original saves were not used for testing.

Transport checks:

```sh
rustc --edition=2024 --test mods/overworld-presence/runtime/network.rs -o /tmp/nebby-presence-tests
/tmp/nebby-presence-tests
```

## Record two clients on this PC

```sh
./scripts/record-moon-multiplayer.py
```

Starts a local relay server and two Moon windows using the tested PC presence
runtime. Each client gets its own full copy of `data/profiles/alola/saves` under
`data/multiplayer-recordings/<timestamp>/`. The original save is never passed to
either game. Logs and process metadata are stored alongside the copies.

Click a window to control that player: **X** confirms/continues, **Z** cancels,
and **I/J/K/L** moves. Continue your save in both windows and enter the same area.
Windows are placed side by side when X11 and `xdotool` are available. Gamepads
may affect both clients. Close either client or press Ctrl-C in the terminal to
stop the session. `--dry-run` checks prerequisites without starting games or
copying saves; `--help` lists path and window-size overrides.

The current protocol 2 native runtime also carries outfits and skeletal poses;
the static-avatar limitations described for the first prototype above apply to
that earlier build. Worlds, battles and progression remain independent.
