TempleFrog
==========

A fan-made PC port of Frogger's Adventures: Temple of the Frog (Game Boy Advance), built as a static
recompilation with gbarecomp. Made with AI (Claude). Not affiliated with Konami or Nintendo.

This is the Mac build: Apple Silicon (M1 or newer), macOS 15 or newer.

What you need (not included, never will be)
-------------------------------------------
- Your own Frogger's Adventures: Temple of the Frog (USA) ROM.
  SHA-1 7b4c27009198df18555e63fb5dcad223eaf09815
- Your own Game Boy Advance BIOS dump.
  SHA-1 300c20df6731a33952ded8c436f7f186d25d3492

Getting started
---------------
1. Move TempleFrog.app to Applications (or anywhere you like) and open it.
2. The first time, macOS says it can't check TempleFrog for malicious software, because the app is not
   notarized by Apple. Open System Settings > Privacy & Security, scroll down to the message about
   TempleFrog and choose Open Anyway. You only do this once per version.
3. Pick your ROM (Play > Browse For ROM) and BIOS (Settings > System > BIOS) in the launcher,
   or put them in ~/Library/Application Support/TempleFrog/roms/frog_us.gba and .../bios/gba_bios.bin.
4. Press PLAY.

The first start builds the game from your ROM and BIOS (under a minute on an M-series Mac, once). The app
holds no code or data from the game: its game kit (TempleFrog's recompiler and the Zig compiler, inside
the app) makes it on your Mac, into ~/Library/Application Support/TempleFrog/native. You don't need
Xcode.

TempleFrog keeps everything it writes in ~/Library/Application Support/TempleFrog (or $TEMPLEFROG_HOME if
you set it); the app itself never changes. For a portable setup, put an empty portable.txt next to
TempleFrog.app: everything then lives in TempleFrog-data beside it. Started from RecompLauncher, it uses
the folder RecompLauncher gives it.

In game, Esc (or L3 / R3, or Select + Start on a controller) opens the menu: graphics, audio, save states,
rewind, language, rumble, the speedrun timer and more.

Your saves and save states are in ~/Library/Application Support/TempleFrog/saves. Your settings are in
config.ini and templefrog.ini in the same folder. Delete that folder to start over. (In Finder: Go > Go to
Folder, then type ~/Library/Application Support/TempleFrog.)

If the game build stops with an error, send ~/Library/Application Support/TempleFrog/native/build.log
with a bug report.

Help, updates and the source: https://github.com/devall96/TempleFrog
Licences: LICENSE files in TempleFrog.app/Contents/Resources/licenses, and THIRD_PARTY_NOTICES.md there.
The program as a whole may only be used and shared for non-commercial purposes (gbarecomp is PolyForm
Noncommercial 1.0.0).
