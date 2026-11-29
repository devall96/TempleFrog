// TempleFrog on macOS: run a TempleFrog.app from a writable data folder (see macos_bundle.h).
//
// TempleFrog keeps saves, settings, mods, logs and the game built from the
// player's ROM (native/) next to its program, the same portable layout as the
// Windows zip. A signed .app must not change, so, like the Linux AppImage
// (packaging/linux/AppRun), the program runs from a data folder:
//
//   $TEMPLEFROG_HOME, else $RECOMPLAUNCHER_DATA (RecompLauncher's folder for
//   this game), else TempleFrog-data next to the .app when an empty
//   portable.txt sits beside it, else ~/Library/Application Support/TempleFrog
//
// Shipped files are copied there when the app is a different build; roms/,
// bios/, saves/, logs/, native/, *.ini, *.cfg and mods/state.toml are never
// touched. The game kit and HQx stay in the bundle.
#include "macos_bundle.h"

#if defined(__APPLE__)

#include <mach-o/dyld.h>
#include <unistd.h>

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string read_all(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

fs::path pick_data_folder(const fs::path& app) {
    for (const char* name : {"TEMPLEFROG_HOME", "RECOMPLAUNCHER_DATA"}) {
        const char* v = std::getenv(name);
        if (v && v[0]) return fs::path(v);
    }
    std::error_code ec;
    if (fs::exists(app.parent_path() / "portable.txt", ec))
        return app.parent_path() / "TempleFrog-data";
    const char* home = std::getenv("HOME");
    return fs::path(home && home[0] ? home : "/tmp") / "Library" / "Application Support" /
           "TempleFrog";
}

// Copies what the app ships into the data folder, once per build.
void sync_shipped_files(const fs::path& resources, const fs::path& data) {
    std::error_code ec;
    const std::string stamp = read_all(resources / ".build-stamp");
    if (!stamp.empty() && read_all(data / ".build-stamp") == stamp) return;

    // A removed preloaded mod must go: replace the shipped packages wholesale.
    fs::remove_all(data / "mods" / "packages", ec);
    const auto opts = fs::copy_options::recursive | fs::copy_options::overwrite_existing;
    for (const char* item : {"assets", "third-party", "licenses", "game.toml",
                             "recomplauncher.json", "README.txt", "THIRD_PARTY_NOTICES.md"}) {
        const fs::path from = resources / item;
        if (fs::exists(from, ec)) fs::copy(from, data / item, opts, ec);
    }
    if (fs::exists(resources / "mods" / "packages", ec)) {
        fs::create_directories(data / "mods", ec);
        fs::copy(resources / "mods" / "packages", data / "mods" / "packages", opts, ec);
    }
    for (const char* dir : {"roms", "bios", "saves"}) fs::create_directories(data / dir, ec);
    for (const char* hint : {"roms/PUT YOUR ROM HERE.txt", "bios/PUT YOUR BIOS HERE.txt"}) {
        if (fs::exists(resources / hint, ec))
            fs::copy_file(resources / hint, data / hint, fs::copy_options::overwrite_existing, ec);
    }
    std::ofstream(data / ".build-stamp", std::ios::binary) << stamp;
}

}  // namespace

std::string templefrog_macos_executable_path() {
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> buf(size + 1, '\0');
    if (_NSGetExecutablePath(buf.data(), &size) != 0) return {};
    char real[PATH_MAX];
    return realpath(buf.data(), real) ? std::string(real) : std::string(buf.data());
}

std::string templefrog_macos_enter_data_folder() {
    const fs::path exe = templefrog_macos_executable_path();
    const fs::path macos = exe.parent_path();
    const fs::path contents = macos.parent_path();
    if (exe.empty() || macos.filename() != "MacOS" || contents.filename() != "Contents")
        return {};
    const fs::path resources = contents / "Resources";
    const fs::path app = contents.parent_path();

    const fs::path data = pick_data_folder(app);
    std::error_code ec;
    fs::create_directories(data, ec);
    if (ec) {
        std::fprintf(stderr, "[templefrog] cannot create the data folder %s: %s\n",
                     data.c_str(), ec.message().c_str());
        return {};
    }
    sync_shipped_files(resources, data);

    // The game kit runs from the bundle; only what it builds lands in native/.
    if (!std::getenv("TEMPLEFROG_KIT_DIR")) {
        const fs::path kit = fs::exists(resources / "gamekit", ec) ? resources / "gamekit"
                                                                   : macos / "gamekit";
        setenv("TEMPLEFROG_KIT_DIR", kit.c_str(), 1);
    }
    // A relative --game path still means the folder TempleFrog was started from.
    if (!std::getenv("TEMPLEFROG_CALLER_CWD")) {
        char cwd[PATH_MAX];
        if (getcwd(cwd, sizeof(cwd))) setenv("TEMPLEFROG_CALLER_CWD", cwd, 1);
    }
    if (chdir(data.c_str()) != 0) {
        std::fprintf(stderr, "[templefrog] cannot enter the data folder %s\n", data.c_str());
        return {};
    }
    return (data / "TempleFrog").string();
}

#else

std::string templefrog_macos_enter_data_folder() { return {}; }
std::string templefrog_macos_executable_path() { return {}; }

#endif
