#!/usr/bin/env python3
"""Report non-black pixel fraction for captured Ryujinx window screenshots."""
import sys
from collections import Counter
from pathlib import Path
from PIL import Image


def main():
    root = Path(sys.argv[1] if len(sys.argv) > 1 else "build/switch/logs")
    for path in sorted(root.rglob("window-*.png")):
        try:
            image = Image.open(path).convert("RGB")
        except Exception:
            continue
        # Approximate window chrome only. Nonblack pixels are not proof of
        # genuine game output; screenshots still require visual inspection.
        width, height = image.size
        if height <= 72:
            continue
        game = image.crop((0, 32, width, height - 40))
        game_pixels = list(game.getdata())
        game_nonblack = sum(1 for r, g, b in game_pixels if r + g + b > 24)
        print(f"{path} game_nonblack={game_nonblack}/{len(game_pixels)}"
              f" ({100.0 * game_nonblack / max(1, len(game_pixels)):.1f}%)")
        # Distinct dominant colors of the game area (coarse).
        coarse = Counter((r >> 5, g >> 5, b >> 5) for r, g, b in game_pixels)
        print("   top colors:", coarse.most_common(3))


if __name__ == "__main__":
    main()
