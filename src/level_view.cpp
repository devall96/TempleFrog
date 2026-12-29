// A wide view of the levels, read from the game's own memory. EXPERIMENT.
//
// The game unpacks the whole level into EWRAM as ready tilemap entries: BG0 at
// 0x02000000, BG1 at 0x02010000, row by row. It copies only the 32 columns the
// hardware needs into VRAM. One record per layer in IWRAM, 0x20 bytes, from
// 0x030060A0: camera x at +4 and y at +8 (pixels, 32 bit), height and width of
// the map in tiles at +0x18 and +0x1A. Measured on eight scenes of four levels.
#include "level_view.h"

#include "gba_bus.h"
#include "gba_ppu.h"
#include "runtime.h"
#include "runtime_bus_bridge.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace {
constexpr std::uint32_t kLayerRecords = 0x60A0, kRecordSize = 0x20, kBankSize = 0x10000;
constexpr int kHudLayer = 3;
struct Layer { int x = 0, y = 0, w = 0, h = 0; };
Layer g_layer[2];
int g_width = 240;

std::uint32_t get(const std::uint8_t* p, int bytes) {
    std::uint32_t v = 0;
    std::memcpy(&v, p, static_cast<std::size_t>(bytes));
    return v;
}

int tile_from_level(int bg, int x, int y, std::uint16_t* out) {
    if (bg > 1) return gba::kWsTilemapUnavailable;
    const Layer& l = g_layer[bg];
    const int px = l.x + x, py = l.y + y;
    auto* bus = gbarecomp::active_bus();
    if (!bus || px < 0 || py < 0 || px >= l.w * 8 || py >= l.h * 8) return gba::kWsTilemapUnavailable;
    const std::uint32_t at = static_cast<std::uint32_t>(bg) * kBankSize +
        static_cast<std::uint32_t>(py / 8 * l.w + px / 8) * 2u;
    if (at + 2 > static_cast<std::uint32_t>(bg + 1) * kBankSize) return gba::kWsTilemapUnavailable;
    *out = static_cast<std::uint16_t>(get(bus->ewram_ptr() + at, 2));
    return gba::kWsTilemapReplace;
}

// The status display: its left half to the left edge, its right half to the right.
int hud_x(int, int out_x, int, int* x) {
    if (out_x < 120) { *x = out_x; return 1; }
    if (out_x >= g_width - 120) { *x = out_x - (g_width - 240); return 1; }
    return -1;
}

bool read_level(const gbarecomp::ExtendedViewFrameInfo* f) {
    auto* bus = gbarecomp::active_bus();
    if (!bus || !f->io || f->io_size < 0x20) return false;
    const auto io = [f](int a) { return static_cast<int>(get(f->io + a, 2)); };
    if ((io(0) & 0x0307) != 0x0300 || (io(8) & 0xFF00) != 0x1C00 || (io(10) & 0xFF00) != 0x1D00) return false;
    for (int bg = 0; bg < 2; ++bg) {
        const std::uint8_t* r = bus->iwram_ptr() + kLayerRecords + kRecordSize * static_cast<unsigned>(bg);
        Layer& l = g_layer[bg];
        l.x = static_cast<int>(get(r + 4, 4)); l.y = static_cast<int>(get(r + 8, 4));
        l.h = static_cast<int>(get(r + 0x18, 2)); l.w = static_cast<int>(get(r + 0x1A, 2));
        if (l.w < 30 || l.h < 20 || l.w * l.h * 2 > static_cast<int>(kBankSize)) return false;
        // The scroll registers show what is on screen; the record may be a step ahead.
        l.x += static_cast<std::int8_t>(io(0x10 + 4 * bg) - l.x);
        l.y += static_cast<std::int8_t>(io(0x12 + 4 * bg) - l.y);
        if (l.x < 0 || l.y < 0 || l.x > l.w * 8 - 240 || l.y > l.h * 8 - 160) return false;
    }
    return true;
}
}  // namespace

void templefrog_level_view_init(unsigned, unsigned) {
    gba::g_ws_tilemap_provider = tile_from_level;
    gba::g_ws_bg_x_provider = hud_x;
    gba::g_ws_bg_x_provider_layers = 1u << kHudLayer;
}

void templefrog_level_view_frame(const gbarecomp::ExtendedViewFrameInfo* f) {
    if (!f) return;
    g_width = static_cast<int>(f->view_width);
    const bool level = read_level(f);
    gba::g_ws_pillarbox = level ? 0 : 1;
    gba::g_ws_native_view_left = -1;
    gba::g_ws_pillarbox_left = gba::g_ws_pillarbox_right = 0;
    if (!level) return;
    // Slide the picture at the ends of the level, so no margin is empty.
    const int extra = g_width - 240, right = g_layer[0].w * 8 - 240 - g_layer[0].x;
    if (extra > 0 && g_layer[0].x + right >= extra)
        gba::g_ws_native_view_left = std::clamp(extra / 2, std::max(0, extra - right), std::min(extra, g_layer[0].x));
}
