// Widescreen: a wide view of the levels, read from the game's own memory.
//
// The game unpacks the whole level into EWRAM as ready tilemap entries: BG0 at
// 0x02000000, BG1 at 0x02010000, row by row. It copies only the 32 columns the
// hardware needs into VRAM. One record per layer in IWRAM, 0x20 bytes, from
// 0x030060A0: camera x at +4 and y at +8 (pixels, 32 bit), height and width of
// the map in tiles at +0x18 and +0x1A. Measured on eight scenes of four levels.
#include "level_view.h"

#include "gba_bus.h"
#include "gba_ppu.h"
#include "runtime_arm.h"
#include "runtime.h"
#include "runtime_bus_bridge.h"
#include "view_config.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
constexpr std::uint32_t kLayerRecords = 0x60A0, kRecordSize = 0x20, kBankSize = 0x10000;
constexpr int kOverlayLayer = 3;
constexpr int kMaxWidth = kTempleFrogMaxViewWidth;
struct Layer { int x = 0, y = 0, w = 0, h = 0; };
Layer g_layer[2];
int g_width = 240;
int g_map_width = 0;                   // 0: not in a level
const std::uint8_t* g_io = nullptr;   // the display registers, live

std::uint32_t get(const std::uint8_t* p, int bytes) {
    std::uint32_t v = 0;
    std::memcpy(&v, p, static_cast<std::size_t>(bytes));
    return v;
}

// The scroll registers hold the low bits of the camera position.
void follow_scroll(Layer& l, int bg) {
    l.x += static_cast<std::int8_t>(get(g_io + 0x10 + 4 * bg, 1) - static_cast<unsigned>(l.x));
    l.y += static_cast<std::int8_t>(get(g_io + 0x12 + 4 * bg, 1) - static_cast<unsigned>(l.y));
}

// ---- objects beside the picture ---------------------------------------------
//
// The game draws an object only while it touches the 240 pixels of its own
// screen (0x08009A58) and keeps the ones it draws in a list. That list also
// decides what Frogger can touch, so it stays as it is. The others are drawn
// here, from the same records and the same art in the ROM. Nothing is written
// to the game's memory: with or without the wide view it runs the same.
constexpr std::uint32_t kObjects = 0x3720, kObjectSize = 56;   // IWRAM
constexpr std::uint32_t kState = 0x6110;                       // +0x30 objects, +0x31 drawn ones
constexpr std::uint32_t kDrawn = 0x6160;                       // 8 bytes each, object number first
constexpr std::uint32_t kArt = 0x082F8ADC;                     // 8 bytes per kind: list of animations
constexpr std::uint32_t kSines = 0x080C0EA8;
constexpr std::uint32_t kBuildOam = 0x08005FC8;                // makes the OAM of the coming picture
constexpr int kMaxObjects = 128;

struct Object {
    int x, y, w, h;                       // picture, relative to the screen
    int listed;                           // place in the game's own list, 0: not in it
    unsigned key;                         // the game's drawing order: higher is in front
    std::uint32_t tiles;                  // in the ROM
    std::uint8_t bank, priority, order;
    bool turned;
    int pa, pb, pc, pd;
    std::array<std::uint16_t, 16> colors;
};
// Check of this drawing (TEMPLEFROG_WS_OBJECT_TEST=1, view width 480): the right
// half shows the game's own screen a second time, drawn from the map and the
// object records only. Both halves must be the same. Only in test builds
// (cmake -DTEMPLEFROG_TEST_SWITCHES=ON).
#if defined(TEMPLEFROG_TEST_SWITCHES)
bool g_draw_all = false;
#else
constexpr bool g_draw_all = false;
#endif
std::vector<gba::WsMarginObjPixel> g_row;
int g_left = 0;

std::uint32_t rom(const gba::GbaBus* bus, std::uint32_t at, int bytes) {
    at -= 0x08000000u;
    return bus->rom_ptr() && at + 4 <= bus->rom_size() ? get(bus->rom_ptr() + at, bytes) : 0;
}

int fixed_mul(int a, int b) {
    const int v = a * b;
    return static_cast<std::int16_t>((v < 0 ? v + 255 : v) >> 8);
}

// The key the game sorts by (0x08009188): lower on the screen is in front,
// inside the group that the background priority gives.
unsigned drawing_key(int y, unsigned priority, unsigned flags) {
    static constexpr unsigned two[] = {0xB000, 0xC000, 0xD000, 0xA000}, three[] = {0x7000, 0x8000, 0x9000, 0x6000};
    const unsigned group = priority == 0 ? 0xF000 : priority == 1 ? 0xE000
        : (priority == 2 ? two : three)[flags >> 4 & 3];
    return (static_cast<unsigned>(y) + group) & 0xFFFFu;
}

// What the game's own sprites look like in OAM when a set of objects is on
// screen. The hook below runs before the game copies them there, sometimes a
// picture or two before; a set counts from the picture in which they match.
struct Set {
    std::vector<Object> objects;
    std::vector<std::uint16_t> places;    // attributes 0 and 1 of the drawn ones, position bits only
};
Set g_next, g_now;
bool g_checked = false;                   // for this picture

bool in_oam(const Set& set, gba::GbaBus* bus) {
    for (std::size_t i = 0; i + 1 < set.places.size(); i += 2) {
        const std::uint8_t* at = bus->oam_ptr() + 4 * i;
        if ((get(at, 2) & 0xFFu) != set.places[i] || (get(at + 2, 2) & 0x1FFu) != set.places[i + 1]) return false;
    }
    return !set.places.empty();
}

void collect_objects() {
    g_next.objects.clear();
    g_next.places.clear();
    auto* bus = gbarecomp::active_bus();
    if (!bus || g_width <= 240) return;
    const std::uint8_t* iw = bus->iwram_ptr();
    const auto s16 = [](const std::uint8_t* p) { return static_cast<int>(static_cast<std::int16_t>(get(p, 2))); };
    const int cam_x = s16(iw + kLayerRecords + 0x0C), cam_y = s16(iw + kLayerRecords + 0x10);
    const int count = std::min<int>(iw[kState + 0x30], kMaxObjects), drawn = std::min<int>(iw[kState + 0x31], kMaxObjects);
    std::array<int, 256> on_screen{};     // place in the list, from 1
    std::vector<unsigned> keys;
    for (int i = 0; i < drawn; ++i) {
        const std::uint8_t* o = iw + kObjects + kObjectSize * iw[kDrawn + 8 * i];
        const bool hidden = (get(o + 0x34, 2) & 0x4000u) != 0;
        g_next.places.push_back(static_cast<std::uint16_t>(hidden ? 0xF0 : get(o + 0x0A, 1)));
        g_next.places.push_back(static_cast<std::uint16_t>(hidden ? 0 : get(o + 0x08, 2) & 0x1FFu));
        on_screen[iw[kDrawn + 8 * i]] = i + 1;
        keys.push_back(get(iw + kDrawn + 8 * i + 2, 2));
    }
    for (int i = 0; i < count; ++i) {
        const std::uint8_t* o = iw + kObjects + kObjectSize * static_cast<unsigned>(i);
        const unsigned flags = get(o + 0x34, 2);
        if (((on_screen[static_cast<std::size_t>(i)] != 0) != g_draw_all) || (flags & 0x4008u)) continue;
        const int half_w = o[0x19] / 2, half_h = o[0x18] / 2;
        const int x = s16(o + 2) - cam_x, y = s16(o + 4) - cam_y;
        if (y + half_h < 0 || y - half_h > 160 || x + half_w < -(g_width - 240) || x - half_w > g_width) continue;
        // Frogger himself wears a diving helmet in the levels under water, 7 to 9.
        const bool diving = i == 0 && iw[0x533A] >= 7 && iw[0x533A] <= 9;
        const std::uint32_t animation = rom(bus, kArt + o[0] * 8u, 4) + o[0x1A] * 12u + (diving ? 480u : 0u);
        const std::uint32_t frames = rom(bus, animation, 4), colors = rom(bus, animation + 4, 4);
        const std::uint32_t tiles = rom(bus, frames + o[0x1B] * 16u + 4, 4);
        if (!frames || !colors || tiles < 0x08000000u) continue;
        static constexpr int widths[3][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};
        static constexpr int heights[3][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}};
        const unsigned shape = rom(bus, animation + 9, 1), size = rom(bus, animation + 10, 1);
        if (shape > 2 || size > 3) continue;
        Object d{};
        d.x = x - half_w + (g_draw_all ? 240 : 0); d.y = y - half_h; d.w = widths[shape][size]; d.h = heights[shape][size];
        d.listed = on_screen[static_cast<std::size_t>(i)];
        d.tiles = tiles; d.bank = o[0x16] & 15; d.priority = o[0x17] & 3;
        d.key = drawing_key(s16(o + 0x26) + s16(o + 4), o[0x17], flags);
        if ((flags & 0x40u) != 0) {
            const int angle = s16(o + 0x10), sx = s16(o + 0x0C), sy = s16(o + 0x0E);
            if (!sx || !sy) continue;
            const int c = static_cast<std::int16_t>(rom(bus, kSines + static_cast<unsigned>((angle + 64) * 2), 2));
            const int s = static_cast<std::int16_t>(rom(bus, kSines + static_cast<unsigned>(angle * 2), 2));
            const int ix = static_cast<std::int16_t>(0x10000 / sx), iy = static_cast<std::int16_t>(0x10000 / sy);
            d.turned = true;
            d.pa = fixed_mul(c, ix); d.pb = fixed_mul(s, ix); d.pc = fixed_mul(-s, iy); d.pd = fixed_mul(c, iy);
        }
        for (unsigned k = 0; k < 16; ++k) d.colors[k] = static_cast<std::uint16_t>(rom(bus, colors + 2 * k, 2) & 0x7FFFu);
        d.order = static_cast<std::uint8_t>(g_draw_all ? 0 : std::count_if(keys.begin(), keys.end(), [&](unsigned k) { return k > d.key; }));
        g_next.objects.push_back(d);
    }
    std::stable_sort(g_next.objects.begin(), g_next.objects.end(), [](const Object& a, const Object& b) { return a.key != b.key ? a.key > b.key : a.listed < b.listed; });
}

void on_function(std::uint32_t pc) {
    if (pc == kBuildOam) collect_objects();
}

const gba::WsMarginObjPixel* objects_on_row(int y, int* left, int* width) {
    auto* bus = gbarecomp::active_bus();
    if (!bus || y < 0 || y >= 160) return nullptr;
    if (!g_checked) {
        if (in_oam(g_next, bus)) g_now = g_next;
        else if (!in_oam(g_now, bus)) g_now = {};
        g_checked = true;
    }
    bool any = false;
    for (const Object& o : g_now.objects) {
        const int row = y - o.y;
        if (row < 0 || row >= o.h) continue;
        if (!any) g_row.assign(static_cast<std::size_t>(g_width), {});
        any = true;
        for (int i = 0; i < o.w; ++i) {
            const int at = o.x + i + g_left;
            if (at < 0 || at >= g_width) continue;
            int px = i, py = row;
            if (o.turned) {
                const int dx = i - o.w / 2, dy = row - o.h / 2;
                px = ((o.pa * dx + o.pb * dy) >> 8) + o.w / 2;
                py = ((o.pc * dx + o.pd * dy) >> 8) + o.h / 2;
                if (px < 0 || py < 0 || px >= o.w || py >= o.h) continue;
            }
            const unsigned pair = rom(bus, o.tiles + static_cast<unsigned>((py / 8 * (o.w / 8) + px / 8) * 32 + py % 8 * 4 + px % 8 / 2), 1);
            const unsigned color = px & 1 ? pair >> 4 : pair & 15;
            if (!color) continue;
            auto& out = g_row[static_cast<std::size_t>(at)];
            if (!(out.color & 0x8000u) && out.priority <= o.priority) continue;
            out.color = o.colors[color]; out.priority = o.priority; out.order = o.order;
        }
    }
    if (!any) return nullptr;
    *left = -g_left; *width = g_width;
    return g_row.data();
}

int tile_from_level(int bg, int x, int y, std::uint16_t* out) {
    if (bg == 2) return gba::kWsTilemapKeepWrapped;   // clouds and water: a pattern that repeats
    if (bg > 1) return gba::kWsTilemapUnavailable;
    // The game may set the scroll registers after the frame has begun: what is on
    // screen on this very line decides.
    Layer l = g_layer[bg];
    follow_scroll(l, bg);
    const int px = l.x + x - (g_draw_all ? 240 : 0), py = l.y + y;
    auto* bus = gbarecomp::active_bus();
    if (!bus || px < 0 || py < 0 || px >= l.w * 8 || py >= l.h * 8) return gba::kWsTilemapUnavailable;
    const std::uint32_t at = static_cast<std::uint32_t>(bg) * kBankSize +
        static_cast<std::uint32_t>(py / 8 * l.w + px / 8) * 2u;
    if (at + 2 > static_cast<std::uint32_t>(bg + 1) * kBankSize) return gba::kWsTilemapUnavailable;
    *out = static_cast<std::uint16_t>(get(bus->ewram_ptr() + at, 2));
    return gba::kWsTilemapReplace;
}

// BG3 holds what lies over the level: the status display in the corners, and at
// times a text box or the pause screen. Rows with something in their middle, and
// the rows that touch them, are such a box. It stays together in the middle, and
// what is beside it is filled with an empty tile, or, if the row has none (the
// pattern of the pause screen), with the one it has most of. The first and last
// column of a frame go to the edges, so the box is as wide as the picture.
std::array<bool, 32> g_box_row{}, g_box_framed{};
std::array<int, 32> g_box_fill{};         // a column that holds that tile

void read_overlay(const gba::GbaBus* bus) {
    const unsigned map = (get(g_io + 0x0E, 2) >> 8 & 31u) * 0x800u;
    std::array<bool, 32> used{}, middle{};
    for (unsigned r = 0; r < 32; ++r)
        for (unsigned c = 0; c < 30; ++c)
            if (get(bus->vram_ptr() + map + (r * 32 + c) * 2, 2) & 0x3FFu) {
                used[r] = true;
                middle[r] = middle[r] || (c >= 11 && c < 19);
            }
    for (unsigned r = 0; r < 32; ++r) {
        std::array<unsigned, 30> row;
        for (unsigned c = 0; c < 30; ++c) row[c] = get(bus->vram_ptr() + map + (r * 32 + c) * 2, 2);
        g_box_framed[r] = (row[0] & 0x3FFu) && (row[29] & 0x3FFu);
        auto best = std::find(row.begin() + 1, row.end() - 1, 0u);
        if (best == row.end() - 1) best = std::max_element(row.begin() + 1, row.end() - 1, [&](unsigned a, unsigned b) {
            return std::count(row.begin(), row.end(), a) < std::count(row.begin(), row.end(), b); });
        g_box_fill[r] = static_cast<int>(best - row.begin());
    }
    g_box_row = middle;
    for (unsigned r = 1; r < 32; ++r) g_box_row[r] = g_box_row[r] || (used[r] && g_box_row[r - 1]);
    for (unsigned r = 31; r-- > 0;) g_box_row[r] = g_box_row[r] || (used[r] && g_box_row[r + 1]);
}

int overlay_x(int, int out_x, int y, int* x) {
    if (g_draw_all) { *x = out_x % 240; return 1; }
    const std::size_t row = (static_cast<unsigned>(y) + get(g_io + 0x1E, 2)) / 8 & 31u;
    if (g_box_row[row]) {
        const int at = out_x - (g_width - 240) / 2;
        const int edge = g_box_framed[row] ? 8 : 0;
        *x = out_x < edge ? out_x : out_x >= g_width - edge ? out_x - (g_width - 240)
            : at >= edge && at < 240 - edge ? at : g_box_fill[row] * 8 + (at & 7);
        return 1;
    }
    if (out_x < 120) { *x = out_x; return 1; }
    if (out_x >= g_width - 120) { *x = out_x - (g_width - 240); return 1; }
    return -1;
}

bool read_level(const gbarecomp::ExtendedViewFrameInfo* f) {
    auto* bus = gbarecomp::active_bus();
    if (!bus || !f->io || f->io_size < 0x60) return false;
    g_io = f->io;
    // The mode of the game's main loop: 8 to 23 are the levels, 24 the demos.
    const int mode = bus->iwram_ptr()[0x5339];
    if (mode < 8 || mode > 24) return false;
    const auto io = [f](int a) { return static_cast<int>(get(f->io + a, 2)); };
    if ((io(0) & 0x0307) != 0x0300 || (io(8) & 0xFF00) != 0x1C00 || (io(10) & 0xFF00) != 0x1D00) return false;
    for (int bg = 0; bg < 2; ++bg) {
        const std::uint8_t* r = bus->iwram_ptr() + kLayerRecords + kRecordSize * static_cast<unsigned>(bg);
        Layer& l = g_layer[bg];
        l.x = static_cast<int>(get(r + 4, 4)); l.y = static_cast<int>(get(r + 8, 4));
        l.h = static_cast<int>(get(r + 0x18, 2)); l.w = static_cast<int>(get(r + 0x1A, 2));
        if (l.w < 30 || l.h < 20 || l.w * l.h * 2 > static_cast<int>(kBankSize)) return false;
        follow_scroll(l, bg);   // the record may be a step ahead
        if (l.x < 0 || l.y < 0 || l.x > l.w * 8 - 240 || l.y > l.h * 8 - 160) return false;
    }
    return true;
}
}  // namespace

void templefrog_level_view_init(unsigned, unsigned) {
    gba::g_ws_tilemap_provider = tile_from_level;
    gba::g_ws_bg_x_provider = overlay_x;
    gba::g_ws_obj_margin_provider = objects_on_row;
#if defined(TEMPLEFROG_TEST_SWITCHES)
    if (const char* e = std::getenv("TEMPLEFROG_WS_OBJECT_TEST"); e && e[0] == '1') {
        g_draw_all = true;
        gba::g_ws_obj_native_clip = 1;
    }
#endif
}

void templefrog_level_view_frame(const gbarecomp::ExtendedViewFrameInfo* f) {
    if (!f) return;
    g_width = static_cast<int>(f->view_width);
    const bool level = read_level(f), wide = level && g_width > 240;
    g_map_width = level ? g_layer[0].w * 8 : 0;
    g_runtime_fn_entry_hook = g_width > 240 ? on_function : nullptr;
    gba::g_ws_pillarbox = level ? 0 : 1;
    gba::g_ws_bg_x_provider_layers = !wide ? 0u : g_draw_all ? 0xCu : 1u << kOverlayLayer;
    gba::g_ws_native_view_left = g_draw_all ? 0 : -1;
    g_left = 0;
    g_checked = false;
    // A loaded state may show a scene that stands still: take its objects now.
    // The same when the view has just become wide.
    static std::uint64_t epoch = ~0ull;
    static bool was_wide = false;
    if (f->state_epoch != epoch || wide != was_wide) {
        epoch = f->state_epoch;
        was_wide = wide;
        g_now = {};
        collect_objects();
    }
    if (!wide) return;
    read_overlay(gbarecomp::active_bus());
    if (g_draw_all) return;
    // Slide the picture at the ends of the level, so no margin is empty. A level
    // narrower than the view (only with --view-width) stands in the middle.
    const int extra = g_width - 240, right = g_layer[0].w * 8 - 240 - g_layer[0].x;
    g_left = g_layer[0].x + right >= extra
        ? std::clamp(extra / 2, std::max(0, extra - right), std::min(extra, g_layer[0].x)) : extra / 2;
    gba::g_ws_native_view_left = g_left;
}

void templefrog_level_view_request(gbarecomp::RunOptions::PresentationRequest* request) {
    // Logos, title, menus, world map and ending are pictures of 240 pixels: they
    // get the side bars. A level that loads can look like none for a moment.
    static int without = 0;
    without = g_map_width ? 0 : std::min(without + 1, 100);
    request->native_view = without >= 4;
}

void templefrog_level_view_geometry(gbarecomp::ViewGeometry* geometry, int, int) {
    // Some boss rooms are narrower than the window: the picture takes their width,
    // the space beside it gets the side bars. Narrower only when it lasts.
    static int shown = 0, wanted = 0, asked = 0;
    const auto rank = [](int width) { return width ? width : 1 << 20; };
    asked = g_map_width == wanted ? std::min(asked + 1, 100) : 0;
    wanted = g_map_width;
    if (rank(wanted) >= rank(shown) || asked >= 12) shown = wanted;
    if (shown >= 240 && static_cast<unsigned>(shown) < geometry->width)
        *geometry = gbarecomp::resolve_view_geometry(shown, kMaxWidth, false, kMaxWidth);
}
