## TempleFrog 0.2.2

> [!TIP]
> ### ⬇️ Download: one file for your system
> **Windows:** [**TempleFrog-0.2.2-windows-x64.zip**](https://github.com/devall96/TempleFrog/releases/download/v0.2.2/TempleFrog-0.2.2-windows-x64.zip). Unzip it anywhere you can write to, add your ROM and BIOS, run `TempleFrog.exe`.
> **Linux and Steam Deck:** [**TempleFrog-0.2.2-linux-x86_64.AppImage**](https://github.com/devall96/TempleFrog/releases/download/v0.2.2/TempleFrog-0.2.2-linux-x86_64.AppImage). Make it executable and run it.
> Updating: unzip over your old folder (or replace the AppImage); your saves and settings stay, and the game you already built is used as it is (the game kit is unchanged).

A small fix for starting the Linux AppImage from scripts and shortcuts.

### 🛠️ Fixes
- **Linux: `--game` with a relative path now finds the ROM.** `TempleFrog-0.2.2-linux-x86_64.AppImage --game roms/frog_us.gba` looked for the ROM in TempleFrog's data folder (`~/.local/share/TempleFrog`) instead of the folder you started it from. Absolute paths, RecompLauncher and the launcher's own file picker were not affected. Windows is unchanged.

The fix comes from [Hyperbolic](https://github.com/devall96/Hyperbolic), TempleFrog's sister project. The game plays exactly as in 0.2.1.

### Known limits
- TempleFrog needs a folder it can write to (not *Program Files*), as before: the game is built there.
- If the build fails, `native/build.log` says why; `TempleFrog --kit-selftest` checks the compiler without your ROM. Please send both with a bug report.

> [!IMPORTANT]
> **Made with AI.** Written by Claude (Anthropic) through Claude Code, directed and tested by [devall96](https://github.com/devall96). Bring your own ROM and BIOS: no game files, and no code or data from the game, are included. Not affiliated with Konami or Nintendo. Non-commercial use only (gbarecomp is PolyForm Noncommercial 1.0.0).
