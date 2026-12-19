# NebbyLDN host bridge

`bridge.py` is Nebby's small, isolated control bridge. It starts an ESP32-S3 access point through
PokéLDN, creates the `ldn-tap` data plane, mirrors the recompiled game's hosted ldn:u session over
the radio, and seats retail stations back into the game's ldn_mitm control server.

It does **not** implement Pia, generate Pokémon, or fabricate peers. Game packets cross the TAP
interface unchanged. Nextendo remains independent: the bridge never sets
`LARECOMP_NET_ENABLED` or any Nextendo host.

## Requirements

- Linux x86-64 (first milestone)
- ESP32-S3 with PokéLDN radio firmware 1.12.x
- Your own `prod.keys`
- `scripts/nebbyldn/setup.sh` and TAP permissions

The upstream PokéLDN checkout is AGPL-3.0 and is kept under `research/nebbyldn/pokeldn`
(ignored by git). The vendored LDN library is GPL-3.0. Nebby's bridge file is separate and is
not linked into the launcher.
