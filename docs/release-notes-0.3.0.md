## TempleFrog 0.3.0

> [!TIP]
> ### ⬇️ Download: one file for your system
> **Windows:** [**TempleFrog-0.3.0-windows-x64.zip**](https://github.com/devall96/TempleFrog/releases/download/v0.3.0/TempleFrog-0.3.0-windows-x64.zip). Unzip it anywhere you can write to, add your ROM and BIOS, run `TempleFrog.exe`.
> **Linux and Steam Deck:** [**TempleFrog-0.3.0-linux-x86_64.AppImage**](https://github.com/devall96/TempleFrog/releases/download/v0.3.0/TempleFrog-0.3.0-linux-x86_64.AppImage). Make it executable and run it.
> **Mac (Apple Silicon, macOS 15+):** [**templefrog-0.3.0-macos-arm64.zip**](https://github.com/devall96/TempleFrog/releases/download/v0.3.0/templefrog-0.3.0-macos-arm64.zip). Open it, move `TempleFrog.app` to Applications and open it; the first time, choose *Open Anyway* in *System Settings → Privacy & Security* (the app isn't notarized by Apple).
> Updating: unzip over your old folder (or replace the AppImage or app); your saves and settings stay. The game builds itself again once, the first time you start it.

Widescreen for the levels, VSync, a stick that hops straight, and no console maker's logo in the package any more.

### ✨ New
- **Widescreen** (Display > Widescreen, experimental, off by default). The levels go on to the left and right of the original picture, with their enemies, coins, water and clouds. Switching it on makes the window 16:9 at the same height, and full screen uses the whole screen. Off gives back the original window and the original picture. The title, menus, world map and ending are pictures of the original width and keep the side bars, and so do rooms that are narrower than your window.
- **VSync** (Display > VSync, on by default), so the picture doesn't tear. It is off during fast-forward and on screens slower than 59 Hz.

### 🛠️ Fixes
- **The left stick moves Frogger without setting it up first.** Until now you had to assign it yourself. It moves him one direction at a time, so a slightly slanted push doesn't send him the wrong way, and letting go of the stick doesn't count as a push the other way.
- **The settings page keeps what you chose in the in-game menu** (VSync, side bars, pause when unfocused, fast boot, LCD grid).
- **The in-game menu** no longer has a row held by a mouse that isn't moving.
- **The left arrow next to a menu setting goes back.** A mouse click on it went forward.
- **Linux desktops set to 150%, 200% and so on:** the game window and the "Building TempleFrog" window open at their proper size under X11.
- **Mac:** with Widescreen on, the picture and the in-game menu now fill the window on Retina screens.
- The four-colour console logo that the shared launcher brought along, and its photograph of the console, are gone from the package. The launcher already showed TempleFrog's own mark and never the logo; the Player 1 card now shows a drawing in place of the photograph. An update does not delete the old logo file from a folder you unpacked earlier, but nothing uses it.

### Tested
- Widescreen was played by hand on Windows, on a build before the last fixes: roads, the ruins, water, lava, the jungle, the sky, the palace and three of the bosses, and switching the setting on and off. No faults found.
- With Widescreen off, the pictures and the game's memory were compared with 0.2.2 on Linux, over many places of every world.
- The finished files for Windows, Linux and Mac, as automatic tests: the game built from the ROM in an empty folder, and an update from 0.2.2 kept the saves, a save state and the settings.
- Frame times on a fast Linux PC, in three levels: a steady 59.73 fps, the same as 0.2.2. With Widescreen on, the slowest 1% of frames are about 1 fps lower.
- The size of the wide window on a Retina screen, on a Mac, with a build shortly before the last one.

### Not tested
- **Steam Deck:** no test on a real one.
- **A whole playthrough with Widescreen on.** Only parts of each level were seen.
- **Frame times with Widescreen on a slow PC.**

### Known limits
- For a fraction of a second while a level loads, the white screen is as wide as the original picture, with black beside it.
- If you switch Widescreen off while the window is maximized, the window is still wide when you restore it.

> [!IMPORTANT]
> **Made with AI.** Written by Claude (Anthropic) through Claude Code, directed and tested by [devall96](https://github.com/devall96). Bring your own ROM and BIOS: no game files, and no code or data from the game, are included. Not affiliated with Konami or Nintendo. Non-commercial use only (gbarecomp is PolyForm Noncommercial 1.0.0).
