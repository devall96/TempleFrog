## TempleFrog 0.2.2

> [!TIP]
> ### ⬇️ Download: one file for your system
> **Windows:** [**TempleFrog-0.2.2-windows-x64.zip**](https://github.com/devall96/TempleFrog/releases/download/v0.2.2/TempleFrog-0.2.2-windows-x64.zip). Unzip it anywhere you can write to, add your ROM and BIOS, run `TempleFrog.exe`.
> **Linux and Steam Deck:** [**TempleFrog-0.2.2-linux-x86_64.AppImage**](https://github.com/devall96/TempleFrog/releases/download/v0.2.2/TempleFrog-0.2.2-linux-x86_64.AppImage). Make it executable and run it.
> **Mac (Apple Silicon, macOS 15+), new:** [**templefrog-0.2.2-macos-arm64.zip**](https://github.com/devall96/TempleFrog/releases/download/v0.2.2/templefrog-0.2.2-macos-arm64.zip). Open it, move `TempleFrog.app` to Applications and open it; the first time, choose *Open Anyway* in *System Settings → Privacy & Security* (the app isn't notarized by Apple).
> Updating: unzip over your old folder (or replace the AppImage); your saves and settings stay, and the game you already built is used as it is (the game kit is unchanged).

A small fix for starting the Linux AppImage from scripts and shortcuts.

### 🛠️ Fixes
- **Linux: `--game` with a relative path now finds the ROM.** `TempleFrog-0.2.2-linux-x86_64.AppImage --game roms/frog_us.gba` looked for the ROM in TempleFrog's data folder (`~/.local/share/TempleFrog`) instead of the folder you started it from. Absolute paths, RecompLauncher and the launcher's own file picker were not affected. Windows is unchanged.

The fix comes from [Hyperbolic](https://github.com/devall96/Hyperbolic), TempleFrog's sister project. The game plays exactly as in 0.2.1.

### 🍎 New: TempleFrog for Mac
Added to this release on 2026-11-29: a native `TempleFrog.app` for Apple Silicon Macs (M1 or later, macOS 15 or newer). Same game, menus and features as on Windows and Linux; like them, it holds no game code and builds the game from your ROM and BIOS on your Mac (about 20 seconds, once), with the recompiler and compiler inside the app. No Xcode needed.
- Saves and settings live in `~/Library/Application Support/TempleFrog` (or the folder RecompLauncher gives it); the app itself never changes.
- Draws at Retina resolution; fullscreen uses the desktop's own mode.
- `recomplauncher.json` has the Mac entries for RecompLauncher (0.90 Beta 55 or newer finds the app by itself).
- Details, troubleshooting and building it yourself: [docs/macos.md](https://github.com/devall96/TempleFrog/blob/main/docs/macos.md).

### Known limits
- TempleFrog needs a folder it can write to (not *Program Files*), as before: the game is built there.
- If the build fails, `native/build.log` says why; `TempleFrog --kit-selftest` checks the compiler without your ROM. Please send both with a bug report.

> [!IMPORTANT]
> **Made with AI.** Written by Claude (Anthropic) through Claude Code, directed and tested by [devall96](https://github.com/devall96). Bring your own ROM and BIOS: no game files, and no code or data from the game, are included. Not affiliated with Konami or Nintendo. Non-commercial use only (gbarecomp is PolyForm Noncommercial 1.0.0).
