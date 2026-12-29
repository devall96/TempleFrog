#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#if __has_include(<SDL_hints.h>)
#include <SDL_hints.h>  // not SDL.h: it would rename main()
#endif

#include "gax_hq.h"
#include "game_policy.h"
#include "launch_checks.h"
#include "level_view.h"
#include "macos_bundle.h"
#include "runtime.h"

#if defined(GBAGAME_RECOMP_UI)
#include "boxart.h"
#include "game_launcher_boot.h"
#endif
#if defined(TEMPLEFROG_GAME_MODULES)
#include "build_screen.h"
#include "game_build.h"
#include "game_module.h"
#endif

namespace {

void print_usage() {
    std::printf("TempleFrog [--no-launcher] [--game <rom>] [--bios <path>] [--rom <path>] [game.toml]\n"
                "  --game <rom>  start straight into the game with this ROM, using the saved settings\n"
                "  --prepare --game <rom>  build the game from this ROM (and the BIOS, when it is\n"
                "                in place) without a window, printing progress lines, and exit\n");
}

}  // namespace

// One save folder: the battery save is saves/frog_us.sav (game.toml); save
// states and the suspend state go to saves/states instead of next to the ROM,
// so backing up or syncing (Steam Cloud, Syncthing) is one folder. Paths are
// relative to the folder holding game.toml, which is the working directory by
// the time the game starts. An explicit --state-dir wins.
static void use_save_folder(std::vector<std::string>& args) {
    for (const auto& a : args)
        if (a == "--state-dir") return;
    std::error_code ec;
    std::filesystem::create_directories("saves/states", ec);
    args.insert(args.begin() + (args.empty() ? 0 : 1), {"--state-dir", "saves/states"});
}

// --game <path> (or --game=<path>): start straight into the game with this ROM,
// for launchers (RecompLauncher), scripts and shortcuts. Removed from args and
// returned; empty when not given, which leaves every other start as it was.
// The Linux AppImage's AppRun changes to the data folder before starting us and
// passes the folder it was started from in TEMPLEFROG_CALLER_CWD, so a relative
// path is taken against that folder. Elsewhere the variable is unset and the
// path is left as given.
static std::string caller_path(std::string path) {
    const char* cwd = std::getenv("TEMPLEFROG_CALLER_CWD");
    if (path.empty() || !cwd || !cwd[0]) return path;
    std::filesystem::path p(path);
    if (p.is_relative()) {
        std::error_code ec;
        const std::filesystem::path abs = std::filesystem::absolute(std::filesystem::path(cwd) / p, ec);
        if (!ec) return abs.string();
    }
    return path;
}

static std::string take_game_arg(std::vector<std::string>& args) {
    for (size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--game" && i + 1 < args.size()) {
            std::string path = args[i + 1];
            args.erase(args.begin() + static_cast<std::ptrdiff_t>(i),
                       args.begin() + static_cast<std::ptrdiff_t>(i + 2));
            return caller_path(path);
        }
        if (args[i].rfind("--game=", 0) == 0) {
            std::string path = args[i].substr(7);
            args.erase(args.begin() + static_cast<std::ptrdiff_t>(i));
            return caller_path(path);
        }
    }
    return {};
}

static bool has_arg(const std::vector<std::string>& args, const char* prefix);
static void prepare_game_start(std::vector<std::string>& args, const char* argv0);

#if defined(TEMPLEFROG_GAME_MODULES)
// Game modules (src/game_build.h): the code made from the player's ROM and
// BIOS, built on this machine. Called by the runtime once both are verified.
struct NativeCodeContext {
    std::string exe_dir;
};

static int prepare_native_code(const char* rom_path, const char* rom_sha1, const char* bios_path,
                               const char* bios_sha1, void* user) {
    const auto* ctx = static_cast<const NativeCodeContext*>(user);
    const TfBuildPaths paths = tf_build_paths(ctx->exe_dir);
    const bool retail_bios = std::strcmp(bios_sha1, kTfRetailBiosSha1) == 0;
    const bool need_cart = !tf_module_current(paths, TfModule::Cart, rom_sha1);
    const bool need_bios = retail_bios && !tf_module_current(paths, TfModule::Bios, bios_sha1);
    if (need_cart || need_bios) {
        // The box-art helper (src/boxart.cpp) only ever uses a finished build.
        if (const char* e = std::getenv("TEMPLEFROG_BOXART_HELPER"); e && *e && *e != '0')
            return kExitBuildFailed;
        if (!tf_build_kit_present(paths)) {
            std::fprintf(stderr, "[templefrog] the game kit is missing from %s; reinstall "
                                 "TempleFrog (exit %d)\n", paths.kit_dir.c_str(), kExitKitMissing);
            return kExitKitMissing;
        }
        const std::string rom = rom_path, bios = bios_path, rsha = rom_sha1, bsha = bios_sha1;
        auto job = [&](const TfProgress& progress, std::string* error) {
            // The cart takes most of the time; the BIOS is small.
            auto part = [&progress](float from, float to) -> TfProgress {
                return [&progress, from, to](float f, const std::string& text) {
                    progress(from + (to - from) * f, text);
                };
            };
            const float split = need_cart && need_bios ? 0.9f : (need_cart ? 1.0f : 0.0f);
            if (need_cart &&
                !tf_build_module(paths, TfModule::Cart, rom, rsha, part(0.0f, split), error))
                return false;
            if (need_bios &&
                !tf_build_module(paths, TfModule::Bios, bios, bsha, part(split, 1.0f), error))
                return false;
            return true;
        };
        std::string error;
        if (!tf_run_build_screen(job, paths.out_dir + "/build.log", &error)) {
            if (error.empty()) return kExitBuildClosed;
            std::fprintf(stderr, "[templefrog] building the game failed: %s (exit %d)\n",
                         error.c_str(), kExitBuildFailed);
            return kExitBuildFailed;
        }
    }
    std::string error;
    if (!gbarecomp::load_game_module(tf_module_path(paths, TfModule::Cart),
                                     gbarecomp::GameModuleKind::Cart, rom_sha1, &error)) {
        std::fprintf(stderr, "[templefrog] %s (exit %d)\n", error.c_str(), kExitBuildFailed);
        return kExitBuildFailed;
    }
    if (!retail_bios) {
        std::fprintf(stderr, "[templefrog] this BIOS isn't the retail dump; the runtime's "
                             "BIOS replacements (HLE) stand in for it\n");
    } else if (!gbarecomp::load_game_module(tf_module_path(paths, TfModule::Bios),
                                            gbarecomp::GameModuleKind::Bios, bios_sha1, &error)) {
        std::fprintf(stderr, "[templefrog] %s; the runtime's BIOS replacements (HLE) stand in "
                             "for it\n", error.c_str());
    }
    return 0;
}

// --prepare --game <rom>: RecompLauncher's setup step. Builds the game from the
// ROM (and the BIOS when it's in place) without a window. Prints
// "progress <0..1> <text>" lines and exits 0, or with one of the exit codes in
// launch_checks.h.
static int run_prepare(std::string rom, const std::string& exe_dir) {
    std::string rom_sha1;
    if (const int code = templefrog_check_game(rom, exe_dir, &rom_sha1)) return code;
    const TfBuildPaths paths = tf_build_paths(exe_dir);
    if (!tf_build_kit_present(paths)) {
        std::fprintf(stderr, "[templefrog] the game kit is missing from %s (exit %d)\n",
                     paths.kit_dir.c_str(), kExitKitMissing);
        return kExitKitMissing;
    }
    const std::string bios = templefrog_find_bios(exe_dir);
    const std::string bios_sha1 = bios.empty() ? std::string() : templefrog_file_sha1(bios);
    const bool need_cart = !tf_module_current(paths, TfModule::Cart, rom_sha1);
    const bool need_bios = bios_sha1 == kTfRetailBiosSha1 &&
                           !tf_module_current(paths, TfModule::Bios, bios_sha1);
    const float split = need_cart && need_bios ? 0.9f : (need_cart ? 1.0f : 0.0f);
    auto line = [](float from, float to) -> TfProgress {
        return [from, to](float f, const std::string& text) {
            std::printf("progress %.3f %s\n", from + (to - from) * f, text.c_str());
            std::fflush(stdout);
        };
    };
    std::string error;
    if (need_cart &&
        !tf_build_module(paths, TfModule::Cart, rom, rom_sha1, line(0.0f, split), &error)) {
        std::fprintf(stderr, "[templefrog] building the game failed: %s (exit %d)\n",
                     error.c_str(), kExitBuildFailed);
        return kExitBuildFailed;
    }
    if (need_bios &&
        !tf_build_module(paths, TfModule::Bios, bios, bios_sha1, line(split, 1.0f), &error)) {
        std::fprintf(stderr, "[templefrog] building the BIOS failed: %s (exit %d)\n",
                     error.c_str(), kExitBuildFailed);
        return kExitBuildFailed;
    }
    std::printf("progress 1 Ready\n");
    return 0;
}

// --kit-selftest: builds and loads a stand-in module with the game kit, no ROM
// needed (CI, and a first check for a player whose build fails).
extern "C" int runtime_has_static_entry(uint32_t pc, int thumb);
static int run_kit_selftest(const std::string& exe_dir) {
    const TfBuildPaths paths = tf_build_paths(exe_dir);
    if (!tf_build_kit_present(paths)) {
        std::fprintf(stderr, "kit-selftest: the game kit is missing from %s\n", paths.kit_dir.c_str());
        return kExitKitMissing;
    }
    std::string error;
    const std::string module = tf_kit_selftest(paths, &error);
    if (module.empty()) {
        std::fprintf(stderr, "kit-selftest: build failed: %s\n", error.c_str());
        return kExitBuildFailed;
    }
    if (!gbarecomp::load_game_module(module, gbarecomp::GameModuleKind::Cart, "selftest", &error) ||
        !runtime_has_static_entry(0x08000000u, 0)) {
        std::fprintf(stderr, "kit-selftest: load failed: %s\n", error.c_str());
        return kExitBuildFailed;
    }
    std::printf("kit-selftest: ok (%s)\n", module.c_str());
    return 0;
}
#endif

static bool has_arg(const std::vector<std::string>& args, const char* prefix) {
    for (size_t i = 1; i < args.size(); ++i)
        if (args[i].rfind(prefix, 0) == 0) return true;
    return false;
}

// With --game: skip TempleFrog's own launcher screen the usual way
// (--no-launcher still applies the player's saved settings), run from the
// program's folder when the working directory isn't it, and open full screen
// when RecompLauncher starts the game from its Big Picture mode.
static void prepare_game_start(std::vector<std::string>& args, const char* argv0) {
    std::error_code ec;
    if (!std::filesystem::exists("game.toml", ec) && argv0 && argv0[0]) {
        const std::filesystem::path dir = std::filesystem::absolute(argv0, ec).parent_path();
        if (!ec && std::filesystem::exists(dir / "game.toml", ec))
            std::filesystem::current_path(dir, ec);
    }
    if (!has_arg(args, "--launcher") && !has_arg(args, "--no-launcher"))
        args.insert(args.begin() + 1, "--no-launcher");
    const char* mode = std::getenv("RECOMPLAUNCHER_MODE");
    if (mode && std::strcmp(mode, "bigpicture") == 0 && !has_arg(args, "--fullscreen") &&
        !has_arg(args, "--window"))
        args.insert(args.begin() + 1, "--fullscreen=1");
}

int main(int argc, char** argv) {
    // A TempleFrog.app runs from its data folder (src/macos_bundle.cpp): the
    // engine finds its writable files next to argv[0], so argv[0] moves there.
    static std::string bundled_argv0 = templefrog_macos_enter_data_folder();
    if (!bundled_argv0.empty() && argc > 0) argv[0] = bundled_argv0.data();
#if __has_include(<SDL_hints.h>)
    // Before anything starts SDL's controller support (the launcher, or
    // RecompLauncher's SDL_Init ahead of the game): SDL's device notifications
    // and raw-input handling on SDL's own thread, so plugging or unplugging a
    // controller never blocks the game thread. gbarecomp does the device
    // re-scans on its controller thread (host_window.cpp, start_pad_thread).
    // GBARECOMP_PAD_THREAD=0 turns both off.
    {
        const char* pad_thread = std::getenv("GBARECOMP_PAD_THREAD");
        if (!(pad_thread && pad_thread[0] == '0')) SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    }
#endif
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0 ||
            std::strcmp(argv[i], "-h") == 0) {
            print_usage();
            return 0;
        }
    }

    std::string exe_dir = ".";
    {
        std::error_code ec;
        const std::filesystem::path exe = std::filesystem::absolute(argv[0], ec);
        if (!ec && exe.has_parent_path()) exe_dir = exe.parent_path().string();
    }
    bool prepare = false;
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--prepare") == 0) prepare = true;
#if defined(TEMPLEFROG_GAME_MODULES)
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--kit-selftest") == 0) return run_kit_selftest(exe_dir);
    if (prepare) {
        // RecompLauncher reads the progress lines from stdout: no log redirect.
        std::vector<std::string> args(argv, argv + argc);
        const std::string rom = take_game_arg(args);
        if (rom.empty()) {
            std::fprintf(stderr, "[templefrog] --prepare needs --game <rom> (exit %d)\n",
                         kExitRomMissing);
            return kExitRomMissing;
        }
        prepare_game_start(args, argv[0]);
        return run_prepare(rom, exe_dir);
    }
#else
    if (prepare) return 0;  // the game is linked in: nothing to prepare
#endif
    templefrog_start_log(exe_dir);
    {
        // 0.2.0 and earlier shipped HQx as a Mods-page feature; it is now
        // Graphics > Upscaling (src/game_policy.cpp). A copy unzipped over an
        // old one still has the package, which would list a feature with no
        // plugin behind it. Linux's AppRun replaces mods/packages on update.
        std::error_code ec;
        std::filesystem::remove_all(std::filesystem::path(exe_dir) / "mods" / "packages" /
                                        "templefrog.presentation.hqx", ec);
    }

    gbarecomp::RunOptions opts;
    opts.builtin_game_name = "Frogger's Adventures: Temple of the Frog";
    opts.builtin_rom_sha1 = "7b4c27009198df18555e63fb5dcad223eaf09815";
    opts.builtin_rom_crc32 = 0x2EB9EEE6u;
    opts.mod_game_id = "frogger-adventures-temple-of-the-frog-us";

    // Launcher identity and save location (game.toml [rom]/[bios]/[save]).
    opts.launcher_region = "USA";
    opts.launcher_game_version = GBARECOMP_GAME_VERSION;
    opts.launcher_game_config = "game.toml";
    opts.launcher_save_path = "saves/frog_us.sav";

    // "Temple at dusk": every colour comes from the game's own art (title-screen
    // jungle wood, logo cream and lime, level-1 leaf greens, sandstone, the
    // stained-glass blue). Contrast checked to WCAG AA in
    // docs/MENU_DESIGN_RESEARCH.md section 5.3.
    opts.ui_theme =
        "gba"
        ";background=#201010;background2=#302010"
        ";panel=#302010;panel_hovered=#3A2410"
        ";control=#402010;control_hovered=#503018;border=#4E7A14"
        ";accent=#A0E010;accent_dim=#60B000;accent_text=#201010;accent2=#A0F090"
        ";text=#F0F0C0;text_muted=#C8B088;good=#90F0D0;warn=#E0A080"
        ";focus_ring=#D0F080;scanlines=0"
        ";row_height=52;font_body=20;font_title=40;font_small=14";

    // Settings > INSTALL: desktop shortcut and Start menu / applications menu.
    // The icon is TempleFrog's own original art (art/icon), staged next to the exe.
    opts.desktop_entry_id = "templefrog";
    opts.desktop_entry_name = "TempleFrog";
    opts.desktop_entry_comment = "Frogger's Adventures: Temple of the Frog, recompiled for PC";
    opts.desktop_entry_icon_ico = "assets/img/icon.ico";
    opts.desktop_entry_icon_png = "assets/img/icon.png";

    // CHEATS page (mods/preloaded/packages/templefrog.cheats). The lives cheat
    // holds the HUD run-state counter at 9. Whether the battery save keeps
    // lives is not checked, so the wording covers both.
    opts.cheats_warning_title = "Cheats change how the game plays";
    opts.cheats_warning_text =
        "A cheat rewrites the game's memory while it is on. Infinite lives keeps Frogger's lives at 9; "
        "turn it off and lives count down as normal again. If the game saves while a cheat is on, "
        "that save can keep the lives you had then. Changes apply when you press PLAY.";

    // Native high-quality mixer for the game's sound engine ("Enhanced
    // audio" in the in-game menu's Audio tab).
    opts.audio_direct_source = templefrog_gax_hq_source();

    // Display > Widescreen (config.ini adaptive_view), off by default: the levels
    // go on beside the original picture, as wide as the window (src/level_view.cpp).
    opts.launcher_expose_widescreen = false;
    opts.launcher_expose_adaptive_view = true;
    opts.resize_driven_view = true;
    opts.max_resize_view_width = kTempleFrogMaxViewWidth;
    opts.adaptive_view_window_width = 284;   // 16:9: the window is wide while it is on
    opts.extended_view_init = templefrog_level_view_init;
    opts.extended_view_frame = templefrog_level_view_frame;
    opts.presentation_request = templefrog_level_view_request;
    opts.view_geometry = templefrog_level_view_geometry;
    opts.ui_native_view_label = "Off";
    opts.ui_adaptive_view_label = "On";
    opts.ui_view_mode_row_label = "Widescreen";
    opts.ui_view_mode_row_description =
        "Shows more of each level. The window gets wider for it; full screen uses the whole screen. "
        "Off keeps the original picture.";
#if defined(TEMPLEFROG_TEST_SWITCHES)
    // Test builds only: a fixed --view-width without a window.
    if (const char* ws = std::getenv("TEMPLEFROG_WS_EXPERIMENT"); ws && ws[0] == '1')
        opts.max_view_width = kTempleFrogMaxViewWidth;
#endif
    // Let players drag the window to any size; sharp bilinear keeps
    // non-integer sizes even, integer scale letterboxes to exact multiples.
    opts.freely_resizable_window = true;
    // Fast boot: the Konami, "presents" and MusyX screens ignore the buttons.
    // With the BIOS intro skipped they end by frame ~510 and the title is up
    // by 560, so turbo through the first 540 frames.
    opts.fast_boot_frames = 540;
    // Fill the space around the picture with a blurred glow of the game
    // (Graphics > Side bars) instead of flat black.
    opts.ambient_bars_default = true;
    // Save states, fast-forward and rewind in the in-game menu. A state is
    // ~0.6 MB; one every 15 frames for 30 s keeps about 70 MB of history.
    opts.expose_assist_tools = true;
    opts.rewind_history_seconds = 30;
    opts.rewind_capture_interval_frames = 15;

    // Frogger hops up, down, left or right, never diagonally. With two
    // directions held the game only tries up or down.
    opts.stick_four_way = true;

    // Game > Language and Game > Rumble (src/game_policy.cpp).
    {
        std::string exe_dir = ".";
        if (argc > 0 && argv[0] && argv[0][0]) {
            const std::string a0 = argv[0];
            const auto slash = a0.find_last_of("/\\");
            if (slash != std::string::npos) exe_dir = a0.substr(0, slash);
        }
        templefrog_policy_install(opts, exe_dir);
    }
    opts.launcher_expose_sharp_filter = true;
    opts.launcher_default_sharp_filter = false;
    opts.launcher_expose_affine_filter = true;
    opts.launcher_default_affine_filter = false;

#if defined(TEMPLEFROG_GAME_MODULES)
    static NativeCodeContext native_ctx;
    native_ctx.exe_dir = exe_dir;
    opts.prepare_native_code = prepare_native_code;
    opts.prepare_native_code_user = &native_ctx;
#endif

#if defined(GBAGAME_RECOMP_UI)
    // Launcher art from the player's own ROM (first launch only; no-op once made).
    templefrog_ensure_boxart();
    std::vector<std::string> args(argv, argv + argc);
    std::string game_rom = take_game_arg(args);
    if (!game_rom.empty()) {
        prepare_game_start(args, argv[0]);
        if (const int code = templefrog_check_game(game_rom, exe_dir)) return code;
    }
    if (game_launcher_preboot(args, opts)) return 0;  // user closed the launcher
    if (!game_rom.empty()) args.insert(args.end(), {"--rom", game_rom});
    use_save_folder(args);
    std::vector<char*> av;
    av.reserve(args.size());
    for (auto& arg : args) av.push_back(arg.data());
    return gbarecomp::run_game(static_cast<int>(av.size()), av.data(), opts);
#else
    std::vector<std::string> args(argv, argv + argc);
    std::string game_rom = take_game_arg(args);
    if (!game_rom.empty()) {
        prepare_game_start(args, argv[0]);
        if (const int code = templefrog_check_game(game_rom, exe_dir)) return code;
        args.insert(args.end(), {"--rom", game_rom});
    }
    use_save_folder(args);
    std::vector<char*> av;
    av.reserve(args.size());
    for (auto& arg : args) av.push_back(arg.data());
    return gbarecomp::run_game(static_cast<int>(av.size()), av.data(), opts);
#endif
}
