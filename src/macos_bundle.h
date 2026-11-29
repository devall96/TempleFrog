// TempleFrog on macOS: run a TempleFrog.app from a writable data folder.
#pragma once

#include <string>

// When this program runs from inside a TempleFrog.app (Contents/MacOS), picks
// the data folder, fills it with the files the app ships, points the game kit
// at the bundle and makes the data folder the working directory: the macOS
// counterpart of packaging/linux/AppRun. Returns the path argv[0] should take
// so every "folder of the program" lookup lands in the data folder, or an
// empty string outside a bundle (a dev build keeps its folder as it is).
std::string templefrog_macos_enter_data_folder();

// The real executable (not argv[0]), for starting a helper copy of TempleFrog.
std::string templefrog_macos_executable_path();
