#!/usr/bin/env bash
# Install NebbyLDN's isolated Python bridge dependencies. No game files or keys are downloaded.
# The radio/firmware implementation is PokéLDN (AGPL-3.0); the LDN library is GPL-3.0.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
radio="$root/research/nebbyldn/pokeldn"
if [[ ! -d "$radio/.git" ]]; then
  mkdir -p "$(dirname "$radio")"
  git clone --depth 1 https://github.com/Decryptu/pokeldn.git "$radio"
fi
python3 -m venv "$radio/.venv"
"$radio/.venv/bin/pip" install -q --upgrade pip
"$radio/.venv/bin/pip" install -q -e "$radio/vendor/LDN" \
  pyserial==3.5 trio==0.35.0 pycryptodome==3.24.1 zstandard==0.25.0
printf '\nNebbyLDN bridge dependencies installed.\n'
printf 'The bridge creates a TAP interface, which needs CAP_NET_ADMIN.\n'
printf 'Nebby starts it with passwordless `sudo -n`; if you do not want that, run:\n'
printf "  sudo setcap cap_net_admin,cap_net_raw+eip %s\n" "$radio/.venv/bin/python3.14"
printf 'and set NEBBY_LDN_NO_SUDO=1 for Nebby.\n'
printf 'You still need your own ESP32-S3 with PokéLDN radio firmware and prod.keys.\n'
