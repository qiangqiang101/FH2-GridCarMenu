// Jump to manufacturer (make_jump.hpp). Made the way Extra Options makes its own in Forza Horizon 2
// (fh2/manufacturer_jump.c, the game addresses below are from it), with its Forza Horizon 3 look: the pop-up lists the
// car page's groups (GridCarMenu's tabs, in their order) as a four-column grid of name tiles.
//
// - The pop-up is the game's own pop-up menu (the car page's Sort and Filter): game+0xCE2CA0(page) makes it (page
//   +0x2A0 holds it while it's open), its title at +0x460 and message +0x468, its first highlighted item at +0x4B0;
//   game+0xE1B5A0(popup, items) gives it the items (a list from game+0xC65230, each from game+0xC65AB0(&item, &value,
//   &text), added by the list's vtable +0x40), game+0xDD8820(popup, 6) its look, game+0xDD8340(popup, 0, &function,
//   1) what A does (a std::function; game+0xE01A60(popup) is the highlighted item then).
// - Its page is A_MessageBox.xaml, replaced: while the page text GridCarMenu_Picker is "1" (only for this pop-up) its
//   list is the grid (tools/gen_messagebox.py).
// - Moving in the grid: the pop-up's list (+0x4A0) gets each key in game+0x1417E20(list, event) (the key at event
//   +0x64, handled at +0x32), whose up/down go through the list item by item. Here they go a row, left/right an item,
//   LB/RB three rows.
// - View is read from the game's controller (game+0x365D7C8 controller manager, its selected controller at +0xAB28,
//   buttons at +0xC0) and Tab from the keyboard, in the car page's update (game+0xCAE2D0, every car page's).
// - The help bar gets View: Jump to manufacturer (game+0xB00010(panel, 5, &label), panel game+0xCED910(page)).
// - Picked: the page's list (+0xA08) selects the group's first car (game+0x15F8A70 SelectedIndex, game+0x140CAF0);
//   the grid follows it and puts the group in the first column.
#include "make_jump.hpp"

#include "favorites.hpp"   // user_string, loc_release
#include "layout.hpp"
#include "texts.hpp"
#include "fh2mod_l10n.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace gcm {
namespace {

const FH2ModApi* g_api = nullptr;
FH2Mod* g_mod          = nullptr;
MakeJumpHost g_host{};
std::wstring g_ini, g_eo_ini;
bool g_eo      = false;   // Extra Options is installed
bool g_ours    = false;   // GridCarMenu's Jump to manufacturer is the one in use
char* g_b      = nullptr;

const char kPickerText[] = "GridCarMenu_Picker";

// ---- the pop-up ----------------------------------------------------------------------------------------------------
void* g_parent  = nullptr;   // the car page it was opened on
void* g_dialog  = nullptr;   // the pop-up
void* g_buttons = nullptr;   // its items' list (a reference)
std::vector<void*> g_items;  // the items (the list holds them)
std::vector<int> g_item_target;  // each item's place in the page's list: its first car (or rim)
int g_pending   = -1;        // the place picked, gone to once the pop-up has closed
bool g_rims     = false;     // the pop-up is Rim Style's
bool g_car_on   = false;     // GridCarMenu's on the car pages (View)
bool g_rim_on   = false;     // ... and in Rim Style (Y)
bool g_opening  = false;     // inside game+0xCE2CA0: the pop-up's page reads the page text then
bool g_was_down = true;      // View / Tab held at the last update (held when a page opens: no pop-up at once)
void* g_last_page = nullptr;

void release_ui(void* o) {
    if (o && InterlockedDecrement(reinterpret_cast<volatile LONG*>(static_cast<char*>(o) + 0x10)) == 0)
        reinterpret_cast<void (*)(void*)>(g_b + 0x257730)(o);
}

void clear_picker() {
    void* buttons = g_buttons;
    g_buttons = nullptr;
    g_items.clear();
    g_item_target.clear();
    g_parent = g_dialog = nullptr;
    g_pending = -1;
    release_ui(buttons);
}

bool ready(void* page) {
    auto* p        = static_cast<unsigned char*>(page);
    auto* behavior = *reinterpret_cast<unsigned char**>(p + 0x310);
    return behavior && behavior[0x78] && !*reinterpret_cast<void**>(p + 0x2A0);
}

int selected_index(void* selector) {
    void* value = nullptr;
    if (!selector) return -1;
    reinterpret_cast<void** (*)(void*, void**, void*)>(g_b + 0x15E0F10)(selector, &value, *reinterpret_cast<void**>(g_b + 0x36D1DD8));
    const int index = value ? *reinterpret_cast<int*>(static_cast<char*>(value) + 0x28) : -1;
    release_ui(value);
    return index;
}

void select_index(void* selector, int index, void* item) {
    void* boxed = nullptr;
    reinterpret_cast<void** (*)(void**, const int*)>(g_b + 0x336A10)(&boxed, &index);
    if (!boxed) return;
    reinterpret_cast<void (*)(void*, void*, void*)>(g_b + 0x15F8A70)(selector, *reinterpret_cast<void**>(g_b + 0x36D1DD8), boxed);
    reinterpret_cast<void (*)(void*, int)>(g_b + 0x140CAF0)(selector, index);
    if (item) reinterpret_cast<void (*)(void*, void*)>(g_b + 0x14232F0)(selector, item);   // into view
    release_ui(boxed);
}

// The callback (an MSVC std::function: its object, then a pointer to it).
struct PickCallback {
    void** vtable;
    void *page, *dialog;
};
struct NativeFunction {
    PickCallback storage;
    void* target;
};

void* cb_clone(PickCallback* self, void* where) {
    if (!where) where = reinterpret_cast<void* (*)(size_t)>(g_b + 0x3229C0)(sizeof(PickCallback));
    if (where) std::memcpy(where, self, sizeof(PickCallback));
    return where;
}
void cb_accept(PickCallback* self) {
    if (!g_dialog || self->page != g_parent || self->dialog != g_dialog) return;
    void* item = reinterpret_cast<void* (*)(void*)>(g_b + 0xE01A60)(g_dialog);
    for (size_t i = 0; i < g_items.size(); ++i)
        if (g_items[i] == item) g_pending = g_item_target[i];
}
void* cb_type(void*) { return nullptr; }
void cb_destroy(PickCallback* self, unsigned char free_it) {
    if (free_it) reinterpret_cast<void (*)(void*)>(g_b + 0x31C7B0)(self);
}
void* g_cb_vtable[] = {reinterpret_cast<void*>(&cb_clone), reinterpret_cast<void*>(&cb_clone),
                       reinterpret_cast<void*>(&cb_accept), reinterpret_cast<void*>(&cb_type),
                       reinterpret_cast<void*>(&cb_destroy)};

// Rim Style (Extra Options' fh2/manufacturer_jump.c): an UpgradeCarPartsBase page of the wheel styles (vtables
// game+0x2E5E958, 0x2D820D8); its rims are a record set at page+0x420 (count: its list +0x30's vtable +0x48; rows
// +0xA0, a field by their vtable +0x80, a localized one by +0x90), its list at page+0x438.
struct RimString {   // an MSVC std::string
    char data[16];
    size_t length, capacity;
};
RimString rim_column(const char* name) {
    RimString f{};
    f.length   = std::strlen(name);
    f.capacity = f.length < 16 ? 15 : f.length;
    if (f.length < 16) std::memcpy(f.data, name, f.length + 1);
    else std::memcpy(f.data, &name, sizeof name);
    return f;
}
const char* rim_text(const RimString* s) {
    return s ? (s->capacity < 16 ? s->data : *reinterpret_cast<const char* const*>(s->data)) : nullptr;
}
bool is_rim_page(void* page) {
    void* vt = *reinterpret_cast<void**>(page);
    return vt == g_b + 0x2E5E958 || vt == g_b + 0x2D820D8;
}
unsigned char* rim_set(void* page) { return *reinterpret_cast<unsigned char**>(static_cast<char*>(page) + 0x420); }
int rim_count(void* page) {
    unsigned char* set = rim_set(page);
    if (!set) return 0;
    void* list      = set + 0x30;
    const int count = (*reinterpret_cast<int (***)(void*)>(list))[9](list);
    return count >= 0 && count <= 32768 ? count : 0;
}
std::string rim_maker(void* page, int index) {
    unsigned char* set = rim_set(page);
    void* rows         = set ? *reinterpret_cast<void**>(set + 0xA0) : nullptr;
    if (!rows) return {};
    const RimString col = rim_column("ManufacturerName");
    const auto* v = (*reinterpret_cast<const RimString* (***)(void*, int, const RimString*, int)>(rows))[16](rows, index, &col, 0);
    const char* t = rim_text(v);
    return t && v->length && v->length < 256 ? std::string(t, v->length) : std::string();
}
// The maker's name as the game shows it: a "_&" key is a string table's, through the record set; others are literal.
void* rim_maker_text(void* page, int index, const std::string& raw) {
    void* text = nullptr;
    if (raw.size() > 1 && raw[0] == '_' && raw[1] == '&') {
        void* rows          = *reinterpret_cast<void**>(rim_set(page) + 0xA0);
        const RimString col = rim_column("ManufacturerName");
        (*reinterpret_cast<void** (***)(void*, void**, int, const RimString*, unsigned char)>(rows))[18](rows, &text, index, &col, 0);
    } else {
        reinterpret_cast<void** (*)(void**, const char*, int)>(g_b + 0x323310)(&text, raw.c_str(), -1);
    }
    return text;
}

struct Pick {
    void* text;   // a display string (a reference, given to the item)
    int target;   // the place in the page's list
};

// The pop-up of `picks`, `initial` highlighted. Takes the picks' texts.
void open_picker(void* page, std::vector<Pick>& picks, int initial, bool rims) {
    clear_picker();
    reinterpret_cast<void** (*)(void**)>(g_b + 0xC65230)(&g_buttons);
    bool ok = g_buttons != nullptr;
    for (Pick& p : picks) {
        void* item = nullptr;
        int value  = static_cast<int>(g_items.size());
        if (ok && p.text) reinterpret_cast<void** (*)(void**, const int*, void**)>(g_b + 0xC65AB0)(&item, &value, &p.text);
        loc_release(p.text);
        p.text = nullptr;
        if (!item) {
            ok = false;
            continue;
        }
        (*reinterpret_cast<void (***)(void*, int, void*)>(g_buttons))[8](g_buttons, value, item);
        g_items.push_back(item);
        g_item_target.push_back(p.target);
        release_ui(item);   // the list holds it
    }
    if (!ok || g_items.size() < 2) {
        clear_picker();
        return;
    }
    g_parent  = page;
    g_rims    = rims;
    g_opening = true;
    g_dialog  = reinterpret_cast<void* (*)(void*)>(g_b + 0xCE2CA0)(page);
    g_opening = false;
    if (!g_dialog) {
        clear_picker();
        return;
    }
    auto* d = static_cast<char*>(g_dialog);
    *reinterpret_cast<int*>(d + 0x4B0) = initial;
    void** title = reinterpret_cast<void**>(d + 0x460);
    void** body  = reinterpret_cast<void**>(d + 0x468);
    release_ui(*title);
    release_ui(*body);
    *title = *body = nullptr;
    reinterpret_cast<void** (*)(void**, const wchar_t*)>(g_b + 0x13FE8E0)(title, text(kTextJumpToMake).c_str());
    reinterpret_cast<void (*)(void*, void*)>(g_b + 0xE1B5A0)(g_dialog, static_cast<char*>(g_buttons) + 0x38);
    g_api->page_text_changed(g_mod, kPickerText, nullptr);
    reinterpret_cast<void (*)(void*, int)>(g_b + 0xDD8820)(g_dialog, 6);
    NativeFunction function{{g_cb_vtable, page, g_dialog}, nullptr};
    function.target = &function.storage;
    reinterpret_cast<void (*)(void*, int, NativeFunction*, unsigned char)>(g_b + 0xDD8340)(g_dialog, 0, &function, 1);
    if (g_host.log) g_host.log("Jump to manufacturer: %d %s", static_cast<int>(g_items.size()), rims ? "rim makers" : "groups");
}

// The car page: its groups (GridCarMenu's tabs), but the Autoshow's recommended cars (they're in their makers' too).
void show_car_picker(void* page) {
    const int count = layout_group_count();
    if (count < 2) return;
    const int sel   = selected_index(*reinterpret_cast<void**>(static_cast<char*>(page) + 0xA08));
    const int group = sel >= 0 ? layout_group_of(sel) : 0;
    std::vector<Pick> picks;
    int initial = 0;
    for (int g = 0; g < count; ++g) {
        if (layout_group_kind(g) == kGroupRecommended) continue;
        if (g <= group) initial = static_cast<int>(picks.size());   // the selected car's group, or the one before it
        picks.push_back({user_string(layout_group_name(g)), layout_group_first(g)});
    }
    open_picker(page, picks, initial, false);
}

// Rim Style: each maker once, at its first rim, in the list's order.
void show_rim_picker(void* page) {
    const int count = rim_count(page);
    const int sel   = selected_index(*reinterpret_cast<void**>(static_cast<char*>(page) + 0x438));
    const std::string current = sel >= 0 && sel < count ? rim_maker(page, sel) : std::string();
    std::vector<Pick> picks;
    std::vector<std::string> seen;
    int initial = 0;
    for (int i = 0; i < count; ++i) {
        const std::string raw = rim_maker(page, i);
        if (raw.empty()) continue;
        bool dup = false;
        for (const std::string& m : seen) dup |= _stricmp(m.c_str(), raw.c_str()) == 0;
        if (dup) continue;
        if (_stricmp(raw.c_str(), current.c_str()) == 0) initial = static_cast<int>(picks.size());
        seen.push_back(raw);
        picks.push_back({rim_maker_text(page, i, raw), i});
    }
    open_picker(page, picks, initial, true);
}

void finish_picker(void* page) {
    if (g_parent != page || *reinterpret_cast<void**>(static_cast<char*>(page) + 0x2A0)) return;   // still open
    const int target = g_pending;
    const bool rims  = g_rims;
    clear_picker();
    if (target < 0) return;
    void* selector = *reinterpret_cast<void**>(static_cast<char*>(page) + (rims ? 0x438 : 0xA08));
    if (!selector) return;
    if (!rims) {
        if (g_host.arm_jump) g_host.arm_jump();   // the grid follows the selection, the group in its first column
        select_index(selector, target, nullptr);
        return;
    }
    if (target >= rim_count(page)) return;
    select_index(selector, target, nullptr);
    void* selected = nullptr;   // the rim into view
    reinterpret_cast<void** (*)(void*, void**)>(g_b + 0xE25A80)(selector, &selected);
    if (selected) reinterpret_cast<void (*)(void*, void*)>(g_b + 0x14232F0)(selector, selected);
    release_ui(selected);
}

// View (Y in Rim Style): Jump to manufacturer in the help bar, unless the page has something on it already.
void prompt(void* page, int kView) {   // the help bar's button: 5 View, 3 Y
    void* panel = reinterpret_cast<void* (*)(void*)>(g_b + 0xCED910)(page);
    if (!panel) return;
    void* button = reinterpret_cast<void* (*)(void*, int)>(g_b + 0xB2AAE0)(panel, kView);
    if (button) {
        void *attached = nullptr, *description = nullptr;
        reinterpret_cast<void** (*)(void*, void**, void*)>(g_b + 0x15E0F10)(button, &attached, *reinterpret_cast<void**>(g_b + 0x34E2CE8));
        const bool xaml = attached && *(static_cast<unsigned char*>(attached) + 0x28);
        release_ui(attached);
        void* property = xaml ? reinterpret_cast<void* (*)(int)>(g_b + 0xB2E040)(kView) : *reinterpret_cast<void**>(g_b + 0x34E2C18);
        reinterpret_cast<void** (*)(void*, void**, void*)>(g_b + 0x15E0F10)(xaml ? panel : button, &description, property);
        const wchar_t* t = description ? *reinterpret_cast<const wchar_t**>(static_cast<char*>(description) + 0x28) : nullptr;
        const bool shown = t && *t;
        release_ui(description);
        if (shown) return;
    }
    void* label = nullptr;
    reinterpret_cast<void** (*)(void**, const wchar_t*)>(g_b + 0x13FE8E0)(&label, text(kTextJumpToMake).c_str());
    if (label) reinterpret_cast<void (*)(void*, int, void**)>(g_b + 0xB00010)(panel, kView, &label);   // takes the reference
}

bool game_focused() {
    HWND w = GetForegroundWindow();
    DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

bool button_down(unsigned short pad_mask) {   // and Tab
    if (!game_focused()) return false;
    if (GetAsyncKeyState(VK_TAB) & 0x8000) return true;
    auto* manager = *reinterpret_cast<unsigned char**>(g_b + 0x365D7C8);
    if (!manager || *reinterpret_cast<void**>(manager) != g_b + 0x2E7A2E8) return false;
    auto* ctrl                 = *reinterpret_cast<unsigned char**>(manager + 0xAB28);
    const uintptr_t first      = reinterpret_cast<uintptr_t>(manager) + 0x10;
    const uintptr_t c          = reinterpret_cast<uintptr_t>(ctrl);
    if (c < first || c >= first + 8 * 0x1300 || (c - first) % 0x1300 || ctrl[4] != 1) return false;
    return (*reinterpret_cast<unsigned short*>(ctrl + 0xC0) & pad_mask) != 0;
}

void tick(void* page, bool rims) {
    if (page != g_last_page) {
        g_last_page = page;
        g_was_down  = true;
        if (g_parent && g_parent != page) clear_picker();
    }
    finish_picker(page);
    if (!ready(page)) {
        g_was_down = true;
        return;
    }
    if (rims || layout_group_count() >= 2) prompt(page, rims ? 3 : 5);
    const bool down = button_down(rims ? 0x8000 : 0x20);   // Y / View
    if (down && !g_was_down) {
        if (g_api->api_version >= 10) g_api->play_ui_sound(g_mod, FH2_SOUND_SELECT);   // the press's click
        if (rims) show_rim_picker(page);
        else show_car_picker(page);
    }
    g_was_down = down;
}

void forget_picker() {
    g_parent = g_dialog = g_buttons = nullptr;
    g_items.clear();
    g_item_target.clear();
    g_pending = -1;
}
void tick_safe(void* page, bool rims) {
    __try {
        tick(page, rims);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        forget_picker();
    }
}

using UpdateFn = void (*)(void* page);
UpdateFn g_update_orig = nullptr;
void update_detour(void* page) {
    g_update_orig(page);
    if (g_car_on && page && g_host.car_page && page == g_host.car_page()) tick_safe(page, false);
}

// Rim Style's update (game+0xEC7170, every upgrade parts page's).
UpdateFn g_parts_update_orig = nullptr;
bool is_rim_page_safe(void* page) {
    __try {
        return page && is_rim_page(page);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void parts_update_detour(void* page) {
    g_parts_update_orig(page);
    if (g_rim_on && is_rim_page_safe(page)) tick_safe(page, true);
}

// The grid's keys in the pop-up's list.
using KeyFn = void (*)(void* list, void* event);
KeyFn g_key_orig = nullptr;
bool grid_key(void* list, void* event) {
    if (!g_dialog || !g_parent || *reinterpret_cast<void**>(static_cast<char*>(g_parent) + 0x2A0) != g_dialog ||
        *reinterpret_cast<void**>(static_cast<char*>(g_dialog) + 0x4A0) != list)
        return false;
    const int key = *reinterpret_cast<int*>(static_cast<char*>(event) + 0x64);
    if (!((key >= 23 && key <= 26) || key == 19 || key == 20)) return false;
    auto* handled = static_cast<unsigned char*>(event) + 0x32;
    if (*handled) return true;
    *handled = 1;
    const int n = static_cast<int>(g_items.size());
    const int i = selected_index(list);
    if (i < 0 || i >= n) return true;
    constexpr int kCols = 4;
    const int last_row = (n - 1) / kCols;
    int t = i;
    switch (key) {
        case 23: if (i % kCols) --t; break;                                   // left
        case 25: if (i % kCols != kCols - 1 && i + 1 < n) ++t; break;         // right
        case 24: if (i >= kCols) t -= kCols; break;                           // up
        case 26: if (i / kCols < last_row) t = std::min(i + kCols, n - 1); break;   // down
        case 19: t = std::max(i - 3 * kCols, i % kCols); break;              // LB: three rows up
        case 20: {                                                            // RB: three rows down
            const int row = std::min(i / kCols + 3, last_row);
            t = std::min(row * kCols + i % kCols, n - 1);
            break;
        }
    }
    if (t != i) select_index(list, t, g_items[static_cast<size_t>(t)]);
    return true;
}
void key_detour(void* list, void* event) {
    bool done = false;
    __try {
        done = grid_key(list, event);
    } __except (EXCEPTION_EXECUTE_HANDLER) { done = false; }
    if (!done) g_key_orig(list, event);
}

void picker_text(void*, void* page, char* out, size_t size) {
    std::snprintf(out, size, "%s", (g_opening || (g_dialog && page == g_dialog)) ? "1" : "");
}

// ---- Extra Options ------------------------------------------------------------------------------------------------
// Its Jump to manufacturer reads View and Tab too, and Y and Tab in Rim Style ([Bindings] JumpToManufacturerXbox /
// Keyboard and RimJumpToManufacturerXbox / Keyboard in FH2_ExtraOptions.ini). While GridCarMenu's is in use, those
// are None; what they were is kept in GridCarMenu.ini ([ExtraOptions]) and put back when Extra Options' is chosen
// again. Both take effect the next time the game starts.
struct EoBinding {
    const wchar_t* key;
    const wchar_t* fallback;   // Extra Options' default
};
const EoBinding kCarKeys[] = {{L"JumpToManufacturerXbox", L"View"}, {L"JumpToManufacturerKeyboard", L"Tab"}};
const EoBinding kRimKeys[] = {{L"RimJumpToManufacturerXbox", L"Y"}, {L"RimJumpToManufacturerKeyboard", L"Tab"}};
std::wstring read_ini(const std::wstring& file, const wchar_t* section, const wchar_t* key) {
    wchar_t buf[128] = L"";
    GetPrivateProfileStringW(section, key, L"", buf, 128, file.c_str());
    return buf;
}

// Whether Extra Options' Jump to manufacturer (car pages, or Rim Style) answers a button this session (it read its ini
// as the game started).
bool eo_live(const EoBinding (&keys)[2]) {
    for (const EoBinding& k : keys)
        if (_wcsicmp(read_ini(g_eo_ini, L"Bindings", k.key).c_str(), L"None") != 0) return true;   // empty: its default
    return false;
}

void eo_bindings(bool ours) {
    for (const auto* keys : {&kCarKeys, &kRimKeys})
        for (const EoBinding& k : *keys) {
            const std::wstring now = read_ini(g_eo_ini, L"Bindings", k.key);
            if (ours) {
                if (_wcsicmp(now.c_str(), L"None") == 0) continue;
                WritePrivateProfileStringW(L"ExtraOptions", k.key, now.empty() ? k.fallback : now.c_str(), g_ini.c_str());
                WritePrivateProfileStringW(L"Bindings", k.key, L"None", g_eo_ini.c_str());
            } else {
                const std::wstring saved = read_ini(g_ini, L"ExtraOptions", k.key);
                if (saved.empty()) continue;   // GridCarMenu didn't change it
                WritePrivateProfileStringW(L"Bindings", k.key, saved.c_str(), g_eo_ini.c_str());
                WritePrivateProfileStringW(L"ExtraOptions", k.key, nullptr, g_ini.c_str());
            }
        }
}

bool extra_options_here(const wchar_t* azimuth_dir) {
    HMODULE m = GetModuleHandleW(L"winmm.dll");
    wchar_t path[MAX_PATH] = L"";
    if (!m || !GetModuleFileNameW(m, path, MAX_PATH)) return false;
    std::wstring dir = path;
    dir              = dir.substr(0, dir.find_last_of(L"\\/"));
    std::wstring az  = azimuth_dir;
    while (!az.empty() && (az.back() == L'\\' || az.back() == L'/')) az.pop_back();
    return _wcsicmp(dir.c_str(), az.c_str()) == 0 && GetFileAttributesW(g_eo_ini.c_str()) != INVALID_FILE_ATTRIBUTES;
}

void on_choice(void*, const char*, int value) {
    WritePrivateProfileStringW(L"GridCarMenu", L"JumpToManufacturer", value == 0 ? L"0" : L"1", g_ini.c_str());
    eo_bindings(value == 0);
}

bool load_messagebox(const void** data, size_t* size) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&load_messagebox), &self))
        return false;
    HRSRC res = FindResourceW(self, L"MESSAGEBOX_XAML", reinterpret_cast<LPCWSTR>(RT_RCDATA));
    HGLOBAL mem = res ? LoadResource(self, res) : nullptr;
    if (!mem) return false;
    *data = LockResource(mem);
    *size = SizeofResource(self, res);
    return *data && *size;
}

} // namespace

void make_jump_init(const FH2ModApi* api, FH2Mod* mod, const wchar_t* azimuth_dir, const wchar_t* ini,
                    const MakeJumpHost& host) {
    g_api = api, g_mod = mod, g_host = host, g_ini = ini;
    g_eo_ini = std::wstring(azimuth_dir) + L"\\FH2_ExtraOptions.ini";
    g_eo     = extra_options_here(azimuth_dir);
    // 0: GridCarMenu's, 1: Extra Options' (as it was before GridCarMenu had one).
    const int choice = g_eo ? GetPrivateProfileIntW(L"GridCarMenu", L"JumpToManufacturer", 1, ini) : 0;
    g_ours           = choice == 0;
    // Turned off just now: Extra Options' still answers its button until a restart, so GridCarMenu's waits for that.
    g_car_on = g_ours && !(g_eo && eo_live(kCarKeys));
    g_rim_on = g_ours && !(g_eo && eo_live(kRimKeys));
    if (g_eo) {
        eo_bindings(g_ours);
        if (api->api_version >= 9) {
            // L10N(choice): which mod's Jump to manufacturer the car pages use
            static const char* const kChoices[] = {FH2_TR(api, mod, "row.JumpToManufacturer.choice.0", "Grid Car Menu"),
                                                   FH2_TR(api, mod, "row.JumpToManufacturer.choice.1", "Extra Options")};
            FH2Setting s{};
            s.size          = sizeof s;
            s.key           = "JumpToManufacturer";
            s.label         = FH2_TR(api, mod, "row.JumpToManufacturer.label", "Jump to manufacturer");
            s.description   = FH2_TR(api, mod, "row.JumpToManufacturer.description2",
                                     "Which Jump to manufacturer the car pages (View) and Rim Style (Y) use: Grid Car "
                                     "Menu's, a grid of the page's groups or rim makers, or Extra Options' own.");
            s.kind          = FH2_SETTING_CHOICE;
            s.choices       = kChoices;
            s.choice_count  = 2;
            s.value         = choice;
            s.needs_restart = 1;
            s.on_change     = on_choice;
            api->add_setting(mod, &s);
        }
    }
    if (host.log) host.log("Jump to manufacturer: %s", !g_eo ? "Grid Car Menu's (no Extra Options)"
                                                     : g_ours ? "Grid Car Menu's (Extra Options' turned off)"
                                                              : "Extra Options'");
    if (!g_ours) return;
    if (host.log && (!g_car_on || !g_rim_on))
        host.log("Jump to manufacturer: Extra Options' is still on%s until the game restarts; Grid Car Menu's starts then",
                 !g_car_on && !g_rim_on ? "" : !g_car_on ? " on the car pages" : " in Rim Style");
    if (!g_car_on && !g_rim_on) {
        g_ours = false;
        return;
    }
    const void* data = nullptr;
    size_t size      = 0;
    const bool page = load_messagebox(&data, &size) && api->set_file(mod, "UI/Scenes/Anthem/A_MessageBox.xaml", data, size);
    if (!page && host.log)   // the pop-up's grid look
        host.log("Jump to manufacturer: couldn't replace A_MessageBox.xaml; the pop-up is a plain list");
    if (api->api_version >= 11) api->add_page_text(mod, kPickerText, &picker_text, nullptr);
}

bool make_jump_install(char* base) {
    if (!g_ours) return true;
    g_b = base;
    FH2Hook* a = g_api->hook_function(g_mod, "CarSelect update (Jump to manufacturer)", base + 0xCAE2D0,
                                      reinterpret_cast<void*>(&update_detour), reinterpret_cast<void**>(&g_update_orig));
    FH2Hook* b = g_api->hook_function(g_mod, "ItemsSelector key down (Jump to manufacturer grid)", base + 0x1417E20,
                                      reinterpret_cast<void*>(&key_detour), reinterpret_cast<void**>(&g_key_orig));
    FH2Hook* c = g_api->hook_function(g_mod, "Upgrade parts update (Rim Style's Jump to manufacturer)", base + 0xEC7170,
                                      reinterpret_cast<void*>(&parts_update_detour), reinterpret_cast<void**>(&g_parts_update_orig));
    if (!a || !b) {
        if (g_host.log) g_host.log("Jump to manufacturer: couldn't hook the car pages; it's off");
        return false;
    }
    g_api->enable_hooks(g_mod, a);
    g_api->enable_hooks(g_mod, b);
    if (c) g_api->enable_hooks(g_mod, c);
    else if (g_host.log) g_host.log("Jump to manufacturer: couldn't hook Rim Style; Y does nothing there");
    return true;
}

} // namespace gcm
