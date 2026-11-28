## TempleFrog 0.2.1

> [!TIP]
> ### ⬇️ Download: one file for your system
> **Windows:** [**TempleFrog-0.2.1-windows-x64.zip**](https://github.com/devall96/TempleFrog/releases/download/v0.2.1/TempleFrog-0.2.1-windows-x64.zip). Unzip it anywhere you can write to, add your ROM and BIOS, run `TempleFrog.exe`.
> **Linux and Steam Deck:** [**TempleFrog-0.2.1-linux-x86_64.AppImage**](https://github.com/devall96/TempleFrog/releases/download/v0.2.1/TempleFrog-0.2.1-linux-x86_64.AppImage). Make it executable and run it.
> Updating: unzip over your old folder (or replace the AppImage); your saves and settings stay, and the game you already built is used as it is (the game kit is unchanged).

Fixes for fullscreen, controllers and the menus, plus two new places for things: **Graphics > Upscaling** and a **CHEATS** page.

### ✨ New
- **Graphics > Upscaling** in the in-game menu: Off, HQ2x, HQ3x or HQ4x. It replaces *Pixel Smoothing* on the Mods page, and your choice is kept between starts. If you had Pixel Smoothing on, pick it again here.
- **A CHEATS page** in the launcher. Infinite lives moved there from MODS, with a note on what cheats do. *Turn all cheats off* clears only that page.

### 🛠️ Fixes
- **Exclusive fullscreen no longer changes your monitor's resolution.** It switched the screen to the game window's size, and Windows then shrank your other windows. It now keeps your desktop's resolution.
- **Plugging in or unplugging a controller no longer makes the game hitch**: controllers are handled on their own thread.
- **Bilinear and Sharp bilinear now work with Integer scaling.** Integer scaling kept the picture sharp, so turning a filter on did nothing. Turning one on now turns the other off, and the menu shows what's on screen.
- **Fullscreen, window scale, smoothing and volume** changed in the in-game menu are now remembered.
- **Scene loads** no longer show one picture for two frames after a slow frame.

These fixes come from [Hyperbolic](https://github.com/devall96/Hyperbolic), TempleFrog's sister project. The game plays exactly as in 0.2.0, frame for frame, and frame times are unchanged (no hitches in the test runs).

### Known limits
- TempleFrog needs a folder it can write to (not *Program Files*), as before: the game is built there.
- If the build fails, `native\build.log` says why; `TempleFrog.exe --kit-selftest` checks the compiler without your ROM. Please send both with a bug report.

> [!IMPORTANT]
> **Made with AI.** Written by Claude (Anthropic) through Claude Code, directed and tested by [devall96](https://github.com/devall96). Bring your own ROM and BIOS: no game files, and no code or data from the game, are included. Not affiliated with Konami or Nintendo. Non-commercial use only (gbarecomp is PolyForm Noncommercial 1.0.0).
