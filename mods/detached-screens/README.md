# Detached Screens (experimental)

Enable **Detached Screens (Experimental)** under Moon's Mods in Nebby.
Restart the game after changing this option. It takes precedence over the
overlay-style Single Screen mod; disable that mod when testing this one.

- **Alt+Enter** toggles the main window's fullscreen mode.
- Drag the touch-screen window to another monitor, resize or minimize it.
- **F8** restores the touch-screen window. Closing that window minimizes it;
  closing the main window exits the game.
- Keyboard controls work from either window; mouse touch belongs exclusively
  to the detached window, with aspect-correct letterboxing.

This prototype reads back the real GPU bottom-screen image at **10 Hz** and
displays it through SDL software presentation. Main gameplay still uses the
existing TriAevum Vulkan renderer. Readback may reduce performance; minimize
the second window to skip that overhead. No extra game instance is launched.

For direct runtime testing, set `NEBBY_DETACHED_SCREENS=1` before launching.
Unset it or disable the mod to restore the original dual-screen layout.
