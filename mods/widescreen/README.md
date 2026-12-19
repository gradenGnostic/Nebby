# Widescreen 16:9 / 21:9

Select Moon → **Mods → Widescreen 16:9 (Experimental)**.
Run **Build / Update Recomp** once after updating Nebby, then Play.

This expands the 3D scene horizontally without changing vertical FOV. The
window's actual aspect ratio is used, so 16:9 and 21:9 both fill the display
instead of leaving black side bars. Native HUD and battle panes are fitted to
the original safe canvas, so text and touch targets keep their proportions.
Full-height menus stay pixel-correct and centered with intentional side
margins.

The native renderer supports up to **6× internal resolution** on Moon. For
21:9, choose a `2560×1080` or `3440×1440` window (or launch fullscreen).

Direct runtime option: `NEBBY_SCENE_ASPECT=16:9`.

With Single Screen enabled, widescreen menus also show a read-only party strip
from the current save, so the side bands are useful instead of empty. The
native menu remains centered and unscaled.
