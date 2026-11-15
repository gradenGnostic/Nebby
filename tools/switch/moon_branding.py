#!/usr/bin/env python3
"""Shared Pokemon Moon NRO / future NSP-forwarder title and icon assets.

Artwork and generated control assets stay in ignored build/switch, not Git.
This can repackage an existing ELF without recompiling or launching the game.
"""
import argparse
import hashlib
import json
import shutil
from pathlib import Path

from build_moon import OUT, run, sdk_environment
from validate_nro import validate_nro

TITLE = "Pokemon Moon"
AUTHOR = "Nebby"
VERSION = "0.1.0"
BRANDING = OUT / "branding/pokemon_moon"


def prepare_branding(sdk, env, log, source=None):
    from PIL import Image, ImageOps

    if source is None:
        source = next((p for p in (
            BRANDING / "icon.jpg",
            Path.home() / "Downloads/images.jpg",
            Path.home() / "Downloads/images.jpeg",
        ) if p.is_file()), None)
    if source is None or not Path(source).is_file():
        raise FileNotFoundError("Moon artwork missing; supply --icon /path/to/image.jpg")
    BRANDING.mkdir(parents=True, exist_ok=True)
    icon = BRANDING / "icon.jpg"
    # Do not repeatedly recompress the canonical image on incremental builds.
    if Path(source).resolve() != icon.resolve():
        with Image.open(source) as image:
            image = ImageOps.exif_transpose(image).convert("RGB")
            image = ImageOps.fit(image, (256, 256), method=Image.Resampling.LANCZOS)
            image.save(icon, "JPEG", quality=95, subsampling=0, optimize=True, progressive=False)
    with Image.open(icon) as image:
        if image.format != "JPEG" or image.mode != "RGB" or image.size != (256, 256):
            raise ValueError("Switch icon must be a 256x256 RGB JPEG")
    if icon.stat().st_size > 128 * 1024:
        raise ValueError("Switch icon exceeds 128 KiB")
    nacp = BRANDING / "control.nacp"
    run([sdk / "tools/bin/nacptool", "--create", TITLE, AUTHOR, VERSION, nacp], env, log)
    control = bytearray(nacp.read_bytes())
    if len(control) != 0x4000:
        raise ValueError("Invalid generated NACP size")
    # Older nacptool builds populate only their known language slots. Give
    # every Switch language slot the same requested title/publisher.
    primary = control[:0x300]
    for language in range(16):
        control[language * 0x300:(language + 1) * 0x300] = primary
    nacp.write_bytes(control)
    (BRANDING / "forwarder-branding.json").write_text(json.dumps(dict(
        title=TITLE, author=AUTHOR, version=VERSION,
        icon="icon.jpg", control="control.nacp",
        icon_sha256=hashlib.sha256(icon.read_bytes()).hexdigest(),
        nro_target="sdmc:/switch/nebby/pokemon_moon/Pokemon_Moon.nro",
        note="Future NSP forwarder must embed this same icon and title in its own control assets; NRO assets are not inherited automatically.",
    ), indent=2) + "\n")
    return icon, nacp


def package_nro(sdk, env, log, elf, nro, source=None):
    icon, nacp = prepare_branding(sdk, env, log, source)
    shutil.copy2(nacp, Path(nro).with_suffix(".nacp"))
    run([sdk / "tools/bin/elf2nro", elf, nro, "--nacp=" + str(nacp),
         "--icon=" + str(icon)], env, log)
    report = validate_nro(nro)
    if not {"icon", "nacp"}.issubset({a["name"] for a in report["assets"]}):
        raise ValueError("Packaged NRO missing branding assets")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--elf", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--icon", type=Path)
    args = parser.parse_args()
    sdk, env = sdk_environment()
    log = OUT / "logs/moon-branding.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    print(json.dumps(package_nro(sdk, env, log, args.elf, args.output, args.icon), indent=2))
