#!/usr/bin/env bash
# Build TempleFrog's macOS release (Apple Silicon, macOS 15+):
#
#   tools/package_macos.sh <version>
#
# Needs Xcode's command-line tools, cmake, ninja and python3 (Homebrew is fine;
# nothing from Homebrew ends up in the app). No ROM: the app carries no code
# made from the game. The player's ROM and BIOS are recompiled and compiled into
# game modules on their Mac with the game kit packed here
# (gbarecomp/docs/GAME_MODULES.md), so this runs on any arm64 Mac, CI included.
#
# Writes out/release/templefrog-<version>-macos-arm64.zip (TempleFrog.app at the
# top, recomplauncher.json beside it), SHA256SUMS-macos.txt and
# BUILDINFO-macos.json. Like the other packagers it never packages a ROM, BIOS,
# save, the player's settings, images made from the ROM or code recompiled from
# them; the audit (tools/audit_package.py) fails the build if any of those, or a
# personal path, gets in.
#
# The app is ad-hoc signed: players approve it once in System Settings >
# Privacy & Security. A public release can be re-signed with a Developer ID and
# notarized (it then needs com.apple.security.cs.disable-library-validation to
# load the game modules it builds).
set -euo pipefail

version="${1:?usage: tools/package_macos.sh <version>}"
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
work="${MACOS_WORK:-$root/build-macos}"
sdl_src="$root/gbarecomp/platform/android/third_party/SDL"
sdl_prefix="$work/sdl"
name="templefrog-$version-macos-arm64"
out="$root/out/release"
stage="$out/$name"
app="$stage/TempleFrog.app"
contents="$app/Contents"
res="$contents/Resources"
# The official Zig build the game kit carries needs macOS 15.
min_macos=15.0
jobs="$(sysctl -n hw.ncpu)"

[[ "$(uname -s)" == Darwin && "$(uname -m)" == arm64 ]] ||
    { echo "build on an Apple Silicon Mac" >&2; exit 1; }

# Source paths mapped to "." so no local path ends up in a binary. Through
# add_compile_options, which quotes it: the checkout path may have spaces.
mkdir -p "$work"
prefix_map="$work/prefix-map.cmake"
printf 'add_compile_options("-ffile-prefix-map=%s=.")\n' "$root" > "$prefix_map"
common=(-G Ninja -DCMAKE_PROJECT_INCLUDE="$prefix_map" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
        -DCMAKE_OSX_DEPLOYMENT_TARGET="$min_macos"
        # Homebrew's SDL (built for the newest macOS) must not be picked up.
        -DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew -DCMAKE_FIND_FRAMEWORK=LAST)

# ---- SDL2 from gbarecomp's pinned source ------------------------------------
# The same release the Linux AppImage carries, as one dylib the app loads from
# Contents/Frameworks.
if [[ ! -f "$sdl_prefix/lib/libSDL2-2.0.0.dylib" ]]; then
    cmake -S "$sdl_src" -B "$work/sdl-build" "${common[@]}" \
        -DCMAKE_INSTALL_PREFIX="$sdl_prefix" -DCMAKE_INSTALL_LIBDIR=lib \
        -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF -DSDL_RPATH=OFF \
        -DCMAKE_INSTALL_NAME_DIR=@rpath
    cmake --build "$work/sdl-build" -j "$jobs"
    cmake --install "$work/sdl-build"
fi

# ---- the compiler the game kit carries ------------------------------------------
zig_dir="${TEMPLEFROG_ZIG_DIR:-$root/tools/toolchain-cache/zig-macos}"
[[ -x "$zig_dir/zig" ]] || python3 "$root/tools/zig_toolchain.py" --platform macos --dest "$zig_dir"

# ---- TempleFrog ----------------------------------------------------------------
cmake -S "$root" -B "$work/game" "${common[@]}" \
    -DCMAKE_PREFIX_PATH="$sdl_prefix" -DSDL2_DIR="$sdl_prefix/lib/cmake/SDL2" \
    -DSDL2_INCLUDE_DIR="$sdl_prefix/include/SDL2" -DSDL2_LIBRARY="$sdl_prefix/lib/libSDL2-2.0.0.dylib" \
    -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON -DCMAKE_INSTALL_RPATH='@executable_path/../Frameworks' \
    -DTEMPLEFROG_GAME_MODULES=ON -DGBARECOMP_EMBED_SRC_DIR=OFF -DTEMPLEFROG_ZIG_DIR="$zig_dir"
cmake --build "$work/game" --target TempleFrog templefrog_gamekit -j "$jobs"
build="$work/game"

# Everything the app links must be in the system or in the bundle.
check_links() {
    local bad
    bad="$(otool -L "$1" | tail -n +2 | awk '{print $1}' |
           grep -vE '^(/usr/lib/|/System/Library/|@rpath/libSDL2-2.0.0.dylib$|@rpath/'"$(basename "$1")"'$)' || true)"
    [[ -z "$bad" ]] || { echo "$1 links outside the system/bundle:" >&2; echo "$bad" >&2; exit 1; }
}

# ---- TempleFrog.app ----------------------------------------------------------------
rm -rf "$stage"
mkdir -p "$contents/MacOS" "$contents/Frameworks" "$res"

install -m755 "$build/TempleFrog" "$contents/MacOS/TempleFrog"
strip -x "$contents/MacOS/TempleFrog"
cp "$sdl_prefix/lib/libSDL2-2.0.0.dylib" "$contents/Frameworks/"
check_links "$contents/MacOS/TempleFrog"
# HQx is loaded from SDL_GetBasePath(), which is Contents/Resources in a bundle.
[[ -f "$build/gbarecomp-hqx.dylib" ]] && install -m755 "$build/gbarecomp-hqx.dylib" "$res/"

# Art and fonts (never the box art or backdrop: those are made from the player's ROM).
cp -R "$build/assets" "$res/"
rm -f "$res/assets/img/boxart.tga" "$res/assets/img/backdrop.tga"
[[ -d "$build/third-party" ]] && cp -R "$build/third-party" "$res/"
# Preloaded mod packages only (not the player's selection).
mkdir -p "$res/mods"
cp -R "$build/mods/packages" "$res/mods/"
# The game kit: recompiler, module SDK and compiler, run from the bundle
# (src/macos_bundle.cpp points TEMPLEFROG_KIT_DIR here).
cp -R "$build/gamekit" "$res/gamekit"
strip -x "$res/gamekit/gba_recompile"
check_links "$res/gamekit/gba_recompile"
# game.toml with the release-relative BIOS path.
sed 's|path = "gbarecomp/bios/gba_bios.bin"|path = "bios/gba_bios.bin"|' "$root/game.toml" > "$res/game.toml"
mkdir -p "$res/roms" "$res/bios"
printf "Copy your own Frogger's Adventures: Temple of the Frog (USA) ROM here as frog_us.gba,\nor pick it in the launcher (Play > Browse For ROM). SHA-1: 7b4c27009198df18555e63fb5dcad223eaf09815\n" \
    > "$res/roms/PUT YOUR ROM HERE.txt"
printf "Copy your own Game Boy Advance BIOS dump here as gba_bios.bin,\nor pick it in the launcher (Settings > System > BIOS). SHA-1: 300c20df6731a33952ded8c436f7f186d25d3492\n" \
    > "$res/bios/PUT YOUR BIOS HERE.txt"

# Licences.
lic="$res/licenses"
mkdir -p "$lic"
cp "$root/LICENSE" "$lic/TempleFrog-MIT.txt"
cp "$root/THIRD_PARTY_NOTICES.md" "$res/"
cp "$root/gbarecomp/LICENSE" "$lic/gbarecomp-PolyForm-Noncommercial-1.0.0.txt"
cp "$root/recomp-ui/LICENSE" "$lic/recomp-ui-MIT.txt"
cp "$sdl_src/LICENSE.txt" "$lic/SDL2-zlib.txt"
cp "$root/third_party/fonts/Chewy/LICENSE.txt" "$lic/Chewy-Apache-2.0.txt"
cp "$root/third_party/fonts/Fredoka/OFL.txt" "$lic/Fredoka-OFL-1.1.txt"
cp "$root/recomp-ui/assets/common/fonts/NOTICE.md" "$lic/Launcher-fonts-NOTICE.md"
[[ -f "$root/recomp-ui/src/third_party/imgui/LICENSE.txt" ]] &&
    cp "$root/recomp-ui/src/third_party/imgui/LICENSE.txt" "$lic/DearImGui-MIT.txt"
cp "$root/docs/README-release-macos.txt" "$res/README.txt"
cp "$root/recomplauncher.json" "$res/"
python3 -c 'import json,sys; json.load(open(sys.argv[1]))' "$res/recomplauncher.json"

# Icon.
iconset="$work/TempleFrog.iconset"
rm -rf "$iconset"; mkdir -p "$iconset"
for s in 16 32 128 256 512; do
    sips -z $s $s "$root/art/icon/templefrog_1024.png" --out "$iconset/icon_${s}x${s}.png" >/dev/null
    sips -z $((s*2)) $((s*2)) "$root/art/icon/templefrog_1024.png" --out "$iconset/icon_${s}x${s}@2x.png" >/dev/null
done
iconutil -c icns "$iconset" -o "$res/TempleFrog.icns"

cat > "$contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>TempleFrog</string>
    <key>CFBundleDisplayName</key><string>TempleFrog</string>
    <key>CFBundleIdentifier</key><string>io.github.devall96.templefrog</string>
    <key>CFBundleExecutable</key><string>TempleFrog</string>
    <key>CFBundleIconFile</key><string>TempleFrog</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>$version</string>
    <key>CFBundleVersion</key><string>$version</string>
    <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
    <key>LSMinimumSystemVersion</key><string>$min_macos</string>
    <key>LSApplicationCategoryType</key><string>public.app-category.arcade-games</string>
    <key>NSHighResolutionCapable</key><true/>
    <key>GCSupportsControllerUserInteraction</key><true/>
    <key>NSHumanReadableCopyright</key><string>Fan-made port. Not affiliated with Konami or Nintendo.</string>
</dict>
</plist>
PLIST
plutil -lint "$contents/Info.plist" >/dev/null

# Build stamp: src/macos_bundle.cpp refreshes the player's data folder when it changes.
printf '%s-%s\n' "$version" "$(shasum -a 256 "$contents/MacOS/TempleFrog" | cut -c1-16)" > "$res/.build-stamp"

# ---- audit ----------------------------------------------------------------------
audit=(python3 "$root/tools/audit_package.py" "$stage"
       --needle proton.me --needle "Claude Work" --needle "Claude Stuff" --needle devall96@
       --needle "/Users/${USER:-$(id -un)}/" --needle "$HOME/")
[[ -f "$root/roms/frog_us.gba" ]] && audit+=(--rom "$root/roms/frog_us.gba")
[[ -f "$root/gbarecomp/bios/gba_bios.bin" ]] && audit+=(--bios "$root/gbarecomp/bios/gba_bios.bin")
"${audit[@]}"

# ---- sign, inside out ----------------------------------------------------------------
# Ad-hoc. Every Mach-O in the bundle is signed before the bundle itself.
find "$app" -type f -perm -u+x -o -type f -name '*.dylib' | while read -r f; do
    if file -b "$f" | grep -q 'Mach-O'; then
        codesign --force --sign - --timestamp=none "$f"
    fi
done
codesign --force --sign - --timestamp=none "$app"
codesign --verify --strict --verbose=2 "$app"

# ---- zip, sums, build info ----------------------------------------------------------
# RecompLauncher wants the .app at the top of the zip with recomplauncher.json beside it.
cp "$root/recomplauncher.json" "$stage/"
zip_path="$out/$name.zip"
rm -f "$zip_path"
(cd "$stage" && zip -qry "$zip_path" TempleFrog.app recomplauncher.json)

commit() { git -C "$1" rev-parse HEAD; }
cat > "$out/BUILDINFO-macos.json" <<JSON
{
  "name": "TempleFrog",
  "version": "$version",
  "platform": "macos-arm64",
  "built_utc": "$(date -u +%Y-%m-%dT%H:%M:%SZ)",
  "templefrog_commit": "$(commit "$root")",
  "gbarecomp_commit": "$(commit "$root/gbarecomp")",
  "recomp_ui_commit": "$(commit "$root/recomp-ui")",
  "rom_sha1": "7b4c27009198df18555e63fb5dcad223eaf09815",
  "bios_sha1": "300c20df6731a33952ded8c436f7f186d25d3492",
  "min_macos": "$min_macos",
  "signing": "ad-hoc",
  "toolchain": "$(clang --version | head -1), CMake Release"
}
JSON
(cd "$out" && shasum -a 256 "$name.zip" BUILDINFO-macos.json > SHA256SUMS-macos.txt)
ls -la "$zip_path"
