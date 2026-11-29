# TempleFrog on macOS

TempleFrog runs natively on Apple Silicon Macs (M1 or newer) with **macOS 15 or newer**. Like the Windows and
Linux releases, the download holds no code or data from the game: your own ROM and BIOS are recompiled and
compiled on your Mac, once, by the game kit inside the app (TempleFrog's recompiler and the Zig compiler).
You don't need Xcode.

Intel Macs aren't supported.

## Installing

1. Download **templefrog-&lt;version&gt;-macos-arm64.zip** from the
   [releases](https://github.com/devall96/TempleFrog/releases) and open it. You get `TempleFrog.app`.
2. Move `TempleFrog.app` to Applications (or anywhere) and open it.
3. The first time, macOS stops it: *"Apple could not verify TempleFrog is free of malware"*. TempleFrog
   isn't notarized by Apple (that needs a paid Apple Developer membership). Open **System Settings >
   Privacy & Security**, scroll down to the message about TempleFrog and choose **Open Anyway**, then
   confirm. You do this once for each new version.
4. In the launcher, pick your ROM (*Play > Browse For ROM*: the .gba, or a .zip with it inside) and your
   BIOS (*Settings > System > BIOS*), and press **PLAY**.

The first PLAY builds the game from your ROM and BIOS (about 20 seconds on an M-series Mac). It is built
again only when an update changes the recompiler, or when you pick a different ROM or BIOS.

Opening the app straight from the Downloads folder works too. macOS then runs it from a read-only copy
("App Translocation"), so TempleFrog copies its game kit (about 250 MB) into its data folder once and builds
from there. Moving the app to Applications first avoids that copy.

## Where your data is

TempleFrog never changes the app itself. Everything it writes goes to one folder:

| Started from | Data folder |
|---|---|
| Finder, the Dock, Quiver Launcher | `~/Library/Application Support/TempleFrog` |
| RecompLauncher | the `recompdata` folder RecompLauncher gives the game |
| With an empty `portable.txt` next to `TempleFrog.app` | `TempleFrog-data` beside the app |
| With `TEMPLEFROG_HOME` set | that folder |

In it: `saves/` (your save and save states), `config.ini` and `templefrog.ini` (settings), `roms/` and `bios/`
(an alternative to picking the files in the launcher), `native/` (the game built from your ROM, and
`build.log`), `logs/` and `mods/`. To get there in Finder: *Go > Go to Folder*, then
`~/Library/Application Support/TempleFrog`. Delete the folder to start over.

## Launchers

- **[RecompLauncher](https://recomplauncher.com)** picks the macOS zip, runs TempleFrog's setup step (building
  the game from your ROM) and starts `TempleFrog.app`. `recomplauncher.json` lists `TempleFrog.app` for
  RecompLauncher 0.90 Beta 55 and newer and `TempleFrog.app/Contents/MacOS/TempleFrog` for older betas.
  On a Mac, saves, settings and the *Game folder* button point at `{data}`, the only folder RecompLauncher
  supports there.
- **[Quiver Launcher](https://quiverlauncher.com)** picks the `-macos-arm64.zip` and starts the app; TempleFrog
  then opens its own launcher and keeps its data in `~/Library/Application Support/TempleFrog`.

## Notes and limits

- **Fullscreen:** *Exclusive* fullscreen behaves like *Borderless* on a Mac. Switching the display's mode
  brings nothing for a 240x160 picture and could leave the screen stuck.
- **Retina:** the game draws at the panel's full resolution. *Integer scaling* and *Sharp bilinear* keep the
  pixels crisp at any window size.
- **Controllers:** connected over USB or Bluetooth, controllers go through SDL and macOS's game controller
  support. So far a DualSense has been tested; reports for Xbox and Switch Pro controllers are welcome.
- **No runtime compiler:** TempleFrog's game code is fully recompiled ahead of time, so the Mac build never
  starts a compiler while you play (it would ask you to install Apple's developer tools).

## Troubleshooting

- **"TempleFrog is damaged and can't be opened"** or the app does nothing after *Open Anyway*: the download
  may be incomplete. Download it again. If it still happens, remove the quarantine flag yourself
  (Terminal): `xattr -dr com.apple.quarantine /Applications/TempleFrog.app`.
- **The game build fails:** send `native/build.log` from the data folder with a bug report.
- **Anything else:** `logs/templefrog.log` in the data folder has the last start (the five most recent are
  kept). Attach it to a bug report.

## Building it on a Mac

With Xcode's command-line tools (`xcode-select --install`) and [Homebrew](https://brew.sh):

```sh
brew install cmake ninja sdl2-compat python@3.12
git clone --recursive https://github.com/devall96/TempleFrog.git
cd TempleFrog
python3 tools/zig_toolchain.py --platform macos --dest tools/toolchain-cache/zig-macos
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build/TempleFrog --kit-selftest
```

A build run from the `build` folder keeps its data there (put `game.toml` next to it with
`path = "bios/gba_bios.bin"` in `[bios]`, as the packagers do). `TEMPLEFROG_GAME_MODULES=OFF` links code
generated by `tools/regen.sh` straight in, for quick work on the game itself.

**Release:** `tools/package_macos.sh <version>` makes `out/release/templefrog-<version>-macos-arm64.zip`. It
builds SDL2 from gbarecomp's pinned source (no Homebrew libraries end up in the app), puts the game kit,
assets and HQx in `Contents/Resources`, signs the app ad hoc and runs `tools/audit_package.py`. GitHub Actions
does the same on an arm64 runner ([`.github/workflows/macos.yml`](../.github/workflows/macos.yml)) and can
attach the zip to a release.

A notarized release would need a Developer ID certificate, `codesign --options runtime` with the
`com.apple.security.cs.disable-library-validation` entitlement (TempleFrog loads the game modules it builds
on the player's Mac) and `xcrun notarytool`.
