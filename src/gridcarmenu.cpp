// GridCarMenu: turns the Autoshow ("Buy Car") and My Cars carousel into a grid of car tiles,
// in the style of newer Forza Horizon menus.
//
// The game's page UI\Scenes\Anthem\A_CarSelect.xaml is used by both screens. This mod swaps it for
// a copy (built into the DLL) with the six-item carousel replaced by a tile grid and a stats column.
#include "fh2mod.h"
#include "gamecore.hpp"
#include "layout.hpp"
#include "favorites.hpp"
#include "texts.hpp"
#include "make_jump.hpp"
#include "fh2mod_l10n.h"

#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>


namespace {

const FH2ModApi* g_api = nullptr;
FH2Mod* g_mod          = nullptr;
std::wstring g_ini;

const char* const kPagePath = "UI/Scenes/Anthem/A_CarSelect.xaml";

void logf(const char* fmt, ...) {
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    g_api->log(g_mod, line);
}

bool read_enabled() {
    return GetPrivateProfileIntW(L"GridCarMenu", L"Enabled", 1, g_ini.c_str()) != 0;
}

// The car's picture on the tiles: 0 its SmallThumbnail (from the front, as the game's carousel shows), 1 its
// BigThumbnail (from the side, as the game's big picture showed). Read as the page is set up: a restart changes it.
int read_picture() {
    return GetPrivateProfileIntW(L"GridCarMenu", L"Picture", 0, g_ini.c_str()) == 1 ? 1 : 0;
}

void write_enabled(bool on) {
    WritePrivateProfileStringW(L"GridCarMenu", L"Enabled", on ? L"1" : L"0", g_ini.c_str());
}

bool load_page(const void** data, size_t* size) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&load_page), &self))
        return false;
    HRSRC res = FindResourceW(self, L"CARSELECT_XAML", reinterpret_cast<LPCWSTR>(RT_RCDATA));
    if (!res) return false;
    HGLOBAL mem = LoadResource(self, res);
    if (!mem) return false;
    *data = LockResource(mem);
    *size = SizeofResource(self, res);
    return *data && *size;
}

// The "Car pictures" setting's side pictures, in a copy of a page: the tile picture's binding `from` (found as `at`, which
// holds it) becomes BigThumbnail. The side picture has more room around the car than the front one: it's drawn larger
// (kSideScale, from its middle) in the same place, over the tile's empty space above and below it, and 12 px higher, clear
// of the status icons at the bottom right (the transform's translation applies after the scale). False if `at` isn't there.
bool use_side_picture(std::string& page, const char* at, const char* from) {
    constexpr const char* kSideScale = "1.2";
    const size_t a = page.find(at);
    if (a == std::string::npos) return false;
    const size_t b   = page.find(from, a);
    const size_t end = b == std::string::npos ? b : page.find("/>", b);
    if (end == std::string::npos) return false;
    page.replace(end, 2, std::string("RenderTransformOrigin=\"0.5,0.5\"><local:FZMaterial.RenderTransform><TransformGroup><ScaleTransform ScaleX=\"") +
                             kSideScale + "\" ScaleY=\"" + kSideScale +
                             "\" /><TranslateTransform Y=\"-12\" /></TransformGroup></local:FZMaterial.RenderTransform></local:FZMaterial>");
    page.replace(b, std::strlen(from), "ImageSource=\"{Binding BigThumbnail}\"");
    return true;
}

// Another page of the DLL's (an RCDATA resource) in place of the game's. With `side_at` / `side_from`: its tile picture
// follows the "Car pictures" setting (use_side_picture).
void install_resource_page(const wchar_t* resource, const char* path, const char* side_at = nullptr,
                           const char* side_from = nullptr) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&install_resource_page), &self))
        return;
    HRSRC res   = FindResourceW(self, resource, reinterpret_cast<LPCWSTR>(RT_RCDATA));
    HGLOBAL mem = res ? LoadResource(self, res) : nullptr;
    const void* data = mem ? LockResource(mem) : nullptr;
    size_t size      = data ? SizeofResource(self, res) : 0;
    std::string side;
    if (data && side_at && read_picture() == 1) {
        side.assign(static_cast<const char*>(data), size);
        if (use_side_picture(side, side_at, side_from)) data = side.data(), size = side.size();
        else logf("%s: its tiles' picture wasn't found; they show the cars from the front", path);
    }
    if (!data || !g_api->set_file(g_mod, path, data, size))
        logf("could not replace %s", path);
}

void install_page() {
    const void* data = nullptr;
    size_t size      = 0;
    if (!load_page(&data, &size)) {
        logf("the page is missing from the DLL; leaving the game's car menu alone");
        return;
    }
    // The side pictures: the tile's binding changed in a copy of the page.
    std::string side;
    if (read_picture() == 1) {
        side.assign(static_cast<const char*>(data), size);
        const char* from = "ImageSource=\"{Binding SmallThumbnail}\"";
        if (use_side_picture(side, from, from)) {
            data = side.data(), size = side.size();
            logf("the tiles show the cars from the side");
        }
    }
    if (g_api->set_file(g_mod, kPagePath, data, size))
        logf("replaced %s (%zu bytes)", kPagePath, size);
    else
        logf("could not replace %s (another mod owns it, or the write failed; see above)", kPagePath);
}

// ---- What this mod changes in the game's code -------------------------------------------------------------------
// Addresses are offsets into forza_durango_release_final.exe (the 24 Nov 2015 build Azimuth runs), found by reading
// its code and by tracing the running game; the platform checks the bytes against the exe before changing anything.
//
// The car page (A_CarSelect.xaml, class ForzaUI.Scenes.Anthem.CarSelect) still drives a hidden ItemsSelector named
// "List" (page+0xA08): it fills it, sorts and filters it, moves its selection on LB/RB and "jump to manufacturer",
// and reads the selected car from it. The player sees and steers our CommonListBox "GridList", whose SelectedIndex
// is bound two-way to the List's. What the page does by itself has to reach the grid too:
//
//   game+0xCAAFE0  CarSelect::Setup(page)                       hooked: remember the page, List and GridList
//   game+0x1418F40 ItemsSelector::OnSelectionChanged(this)      hooked: the page moved the selection (LB/RB, jump)
//   game+0x166C930 ItemsControl items changed(this, a, b)       hooked: a new filter or sort refilled the grid
//   game+0x140B890 CommonListBox::Update(updatable at +0x280)   hooked: on the UI thread, scroll the grid to the
//                                                                selected car and focus its tile
//   game+0x15E0F10 DependencyObject::GetValue(obj, &out, dp, 0, 0)   *out: boxed value (an int at +0x28)
//   game+0x36D1DD8 / 0x36CF118  Selector SelectedIndex / SelectedItem properties (globals)
//   game+0x14232F0 ItemsControl::ScrollIntoView(this, item)
//   game+0x0B5AB70 UIUpdatable::Register(updatable)             a CommonListBox's is at +0x280, flag at +0x2CC,
//                                                                index to focus on its next Update at +0x2C8
//   game+0x1624C20 FindName(scope, &name, &out)  with the game's string (0x1663220 builds, 0x16650A0 frees)
//
// The page binds its stats view toggle (bars / numbers) to the D-pad's up and down (UI commands 0x52 and 0x4C,
// registered at game+0xCAB2E1 and 0xCAB303). The grid needs those to move between rows, so the two bindings are
// patched to the right stick's up and down (0x42 and 0x3E). The game then toggles on the right stick by itself.
char* g_base_ = nullptr;
using PageFn  = void* (*)(void* page);
PageFn g_setup_orig = nullptr;
void* g_list = nullptr; // the page's hidden ItemsSelector
void* g_grid = nullptr; // our CommonListBox "GridList"
void* volatile g_page_obj = nullptr; // the car page
LONG g_sorted = 0;                   // its cars were found unsorted and the page asked to sort them (once per page)

void request_sync();
void tabs_follow(int selected);
volatile LONG g_tab_frames = 0;   // frames left to work the tabs out again after the page opens
void tabs_reset();
// Set when the player presses a button that makes the page jump to another group (LB/RB, View for Jump to
// manufacturer, X for a new sort...), cleared by the D-pad and by the next selection change: only a selection
// change it's set for puts the selected car's group in the first column. The D-pad just scrolls the car into view.
volatile LONG g_jump_armed = 0;

void release_obj(void* o);

void* find_name(void* page, const char* name) {
    using Ctor = void* (*)(void* self, const char* s, int len);
    using Dtor = void (*)(void* self);
    using Find = void* (*)(void* scope, void* str, void* out);
    alignas(16) unsigned char str[0x80] = {};
    void* out = nullptr;
    reinterpret_cast<Ctor>(g_base_ + 0x1663220)(str, name, -1);
    InterlockedIncrement(reinterpret_cast<volatile LONG*>(str + 0x10));
    void* found = reinterpret_cast<Find>(g_base_ + 0x1624C20)(page, str, &out);
    reinterpret_cast<Dtor>(g_base_ + 0x16650A0)(str);
    return found;
}

// The page and its two lists are held (a reference each, +0x10) while GridCarMenu knows them, so their memory can't
// be reused by other controls (the race results screen's, say) that the hooks would then take for the car page's.
// Once only that hold is left on the page, the game is done with it: everything is let go (car_page_alive).
void* g_held[3] = {}; // page, list, grid

void hold(void* o) {
    if (o) InterlockedIncrement(reinterpret_cast<volatile LONG*>(static_cast<char*>(o) + 0x10));
}

void drop_held() {
    void* held[3] = {g_held[0], g_held[1], g_held[2]};
    g_held[0] = g_held[1] = g_held[2] = nullptr;
    for (int i = 2; i >= 0; --i) {
        __try { release_obj(held[i]); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
}

// A closed page's holds are let go later, not when the hooks notice it closed: they notice in the middle of the game's
// own call on the page or its grid (CommonListBox::Update on the grid, DispatchCommand on the page), and with our
// hold the last one left, letting go there freed the grid under that call (the game crashed reading it, on closing
// the car page). So they're kept a moment (kStaleMs) and let go from the next list update that isn't on one of them.
void* g_stale[3]      = {};   // page, list, grid
ULONGLONG g_stale_at  = 0;
constexpr ULONGLONG kStaleMs = 500;

void drop_stale() {
    void* stale[3] = {g_stale[0], g_stale[1], g_stale[2]};
    g_stale[0] = g_stale[1] = g_stale[2] = nullptr;
    for (int i = 2; i >= 0; --i) {
        __try { release_obj(stale[i]); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
}

// The holds set aside to let go later (any set aside before go now: that page's calls are long over).
void set_held_aside() {
    drop_stale();
    for (int i = 0; i < 3; ++i) g_stale[i] = g_held[i], g_held[i] = nullptr;
    g_stale_at = GetTickCount64();
}

// From the list update hook: the holds set aside let go, once they've waited and this update isn't on one of them.
void drop_stale_if_due(void* updatable) {
    if (!g_stale[0] && !g_stale[1] && !g_stale[2]) return;
    if (GetTickCount64() - g_stale_at < kStaleMs) return;
    for (void* o : g_stale)
        if (o && updatable == static_cast<char*>(o) + 0x280) return;
    drop_stale();
}

// The UI-thread hooks call this first: false (and GridCarMenu forgets the page) once the game has let go of it.
bool car_page_alive() {
    void* page = g_page_obj;
    if (!page) return false;
    LONG refs = 2;
    __try { refs = *reinterpret_cast<volatile LONG*>(static_cast<char*>(page) + 0x10); } __except (EXCEPTION_EXECUTE_HANDLER) { refs = 0; }
    if (refs > 1) return true;
    logf("car page closed; letting it go");
    g_page_obj = nullptr;
    g_list     = nullptr;
    g_grid     = nullptr;
    tabs_reset();
    InterlockedExchange(&g_tab_frames, 0);
    InterlockedExchange(&g_jump_armed, 0);
    gcm::layout_set_grid(nullptr);
    set_held_aside();   // not let go here: see g_stale
    return false;
}

void* setup_detour(void* page) {
    void* r = g_setup_orig(page);
    void* list = nullptr;
    void* grid = nullptr;
    __try {
        list = *reinterpret_cast<void**>(static_cast<char*>(page) + 0xA08);
        grid = find_name(page, "GridList");
    } __except (EXCEPTION_EXECUTE_HANDLER) { grid = nullptr; }
    // The new ones are held before the old ones are let go, in case they're the same.
    hold(page);
    hold(list);
    hold(grid);
    drop_held();
    drop_stale();
    g_held[0] = page;
    g_held[1] = list;
    g_held[2] = grid;
    g_page_obj = page;
    g_sorted   = 0;
    g_list     = list;
    g_grid     = grid;
    if (!g_grid) logf("this car page has no grid (another mod's page?); leaving it alone");
    tabs_reset();   // the tabs are made again for this page
    InterlockedExchange(&g_tab_frames, 90);
    gcm::layout_set_grid(g_grid);
    request_sync();
    return r;
}

using GetValueFn = void** (*)(void* obj, void** out, void* dp, void* r9, int zero);
using ScrollFn   = void (*)(void* ic, void* item);
using SelChgFn   = uint64_t (*)(void* self);
using ItemsChgFn = uint64_t (*)(void* self, void* a, void* b);
using UpdateFn   = uint64_t (*)(void* updatable);
SelChgFn g_selchg_orig       = nullptr;
ItemsChgFn g_itemschg_orig   = nullptr;
UpdateFn g_update_orig       = nullptr;
volatile LONG g_sync_pending = 0;

void release_obj(void* o) {
    if (o && InterlockedDecrement(reinterpret_cast<volatile LONG*>(static_cast<char*>(o) + 0x10)) == 0)
        reinterpret_cast<void (*)(void*)>(g_base_ + 0x257730)(o);
}

void* dp(uint32_t global) { return *reinterpret_cast<void**>(g_base_ + global); }

int get_selected_index(void* list) {
    void* out = nullptr;
    void** r  = reinterpret_cast<GetValueFn>(g_base_ + 0x15E0F10)(list, &out, dp(0x36D1DD8), nullptr, 0);
    const int idx = (r && *r) ? *reinterpret_cast<int*>(static_cast<char*>(*r) + 0x28) : -1;
    release_obj(out);
    return idx;
}

// make_jump.cpp's pick: the selection change it makes puts its group in the first column.
void arm_jump() { InterlockedExchange(&g_jump_armed, 1); }

// The car page that's open, or null (favorites.cpp makes its list again).
void* car_page() { return g_page_obj && car_page_alive() ? g_page_obj : nullptr; }

// Called on the UI thread (from the hooks above): sync on the grid's next Update, outside the change in progress.
void request_sync() {
    char* grid = static_cast<char*>(g_grid);
    if (!grid) return;
    InterlockedExchange(&g_sync_pending, 1);
    __try {
        if (!grid[0x2CC]) {
            reinterpret_cast<void (*)(void*)>(g_base_ + 0xB5AB70)(grid + 0x280);
            grid[0x2CC] = 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

// Inside the grid's Update, just before it focuses the index pending at +0x2C8.
void do_sync() {
    void* list = g_list;
    void* grid = g_grid;
    if (!list || !grid) return;
    __try {
        const int idx = get_selected_index(list);
        if (idx < 0) return;
        gcm::layout_set_focus(idx);
        tabs_follow(idx);
        // The page moved the selection itself (LB/RB, a jump, a new sort): its group starts at the left edge.
        const bool jump = InterlockedExchange(&g_jump_armed, 0) != 0;
        if (!jump || !gcm::layout_scroll_to_column_of(idx)) {
            void* item = nullptr;
            reinterpret_cast<GetValueFn>(g_base_ + 0x15E0F10)(list, &item, dp(0x36CF118), nullptr, 0);
            if (item) {
                reinterpret_cast<ScrollFn>(g_base_ + 0x14232F0)(grid, item);
                release_obj(item);
            }
        }
        *reinterpret_cast<int*>(static_cast<char*>(grid) + 0x2C8) = idx;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("sync failed; the grid stops following the page until it opens again");
        g_grid = nullptr;
    }
}

volatile LONG g_tick_pending = 0;
volatile LONG g_sort_pending = 0;   // the cars came unsorted: sort them after the grid's next Update

// A race's car picker lists the cars unsorted (in the order they were bought) until X picks a sort, so they can't be
// grouped. The page is asked once to sort them by manufacturer (game+0xCB5040 sorts the list, rebuilds it and keeps
// the sort at +0xA14 for X), after the grid's Update, outside the layout pass that found them unsorted.
void poke_tick();
void on_unsorted() {
    if (g_sorted || !g_page_obj) return;
    g_sorted = 1;
    InterlockedExchange(&g_sort_pending, 1);
    poke_tick();
}

// The page's sort (page+0xA14, game+0xCA29D0's column for it: 0 MakeName, 1 PerformanceIndex, 2 Year, 3 CarValue,
// 4 CarPackOfferId, 5 IsPhotoCaptured, 6 CarBucket) as the layout's key (0 manufacturer, 1 class, 2 decade,
// 3 championship, 4 value), or -1.
int page_sort_key() {
    char* page = static_cast<char*>(g_page_obj);
    if (!page) return -1;
    int sort = -1;
    __try { sort = *reinterpret_cast<int*>(page + 0xA14); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
    switch (sort) {
        case 0: return 0;
        case 1: return 1;
        case 2: return 2;
        case 3: return 4;
        case 6: return 3;
        default: return -1;
    }
}

void apply_sort() {
    char* page = static_cast<char*>(g_page_obj);
    if (!page || !car_page_alive()) return;
    __try {
        logf("the cars came unsorted (the page's sort was %d); sorting them by manufacturer",
             *reinterpret_cast<int*>(page + 0xA14));
        reinterpret_cast<void (*)(void*, int)>(g_base_ + 0xCB5040)(page, 0);   // 0: MakeName (game+0xCA29D0)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("couldn't sort the cars");
    }
}
void poke_tick() {
    char* grid = static_cast<char*>(g_grid);
    if (!grid) return;
    InterlockedExchange(&g_tick_pending, 1);
    __try {
        if (!grid[0x2CC]) {
            reinterpret_cast<void (*)(void*)>(g_base_ + 0xB5AB70)(grid + 0x280);
            grid[0x2CC] = 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

// The tabs need the groups and the selection, which come in some order as the page opens: they're worked out again
// every frame for a while after it opens (cheap), whatever came last.
void tabs_follow_safe() {
    __try {
        if (g_list) tabs_follow(get_selected_index(g_list));
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

uint64_t update_detour(void* updatable) {
    drop_stale_if_due(updatable);
    void* grid      = (g_page_obj && car_page_alive()) ? g_grid : nullptr;
    const bool ours = grid && updatable == static_cast<char*>(grid) + 0x280;
    if (ours && InterlockedExchange(&g_tick_pending, 0)) gcm::layout_tick();
    if (ours && InterlockedExchange(&g_sync_pending, 0)) do_sync();
    const bool tabs = ours && g_tab_frames > 0;
    if (tabs) {
        InterlockedDecrement(&g_tab_frames);
        tabs_follow_safe();
    }
    const uint64_t r = g_update_orig(updatable);
    if (tabs && g_tab_frames > 0) poke_tick();   // the update unregisters the grid: again next frame
    if (ours && InterlockedExchange(&g_sort_pending, 0)) apply_sort();
    return r;
}

// The car page's update (game+0xCAE2D0, every car page's), once a frame while it's open: the tab row's slide steps here
// (the grid's own update only runs when it's asked for, and missed frames: the slide stuttered), and Jump to
// manufacturer reads its button.
void tab_slide_step();   // the tab row's slide (below, with the tabs)
using PageUpdateFn = void (*)(void* page);
PageUpdateFn g_page_update_orig = nullptr;
void page_update_detour(void* page) {
    g_page_update_orig(page);
    if (!page || page != g_page_obj || !car_page_alive()) return;
    tab_slide_step();
    gcm::make_jump_car_update(page);
}

uint64_t selchg_detour(void* self) {
    const uint64_t r = g_selchg_orig(self);
    if (self && self == g_list && car_page_alive()) request_sync();
    return r;
}

uint64_t itemschg_detour(void* self, void* a, void* b) {
    const uint64_t r = g_itemschg_orig(self, a, b);
    if (self && self == g_grid && car_page_alive()) {
        gcm::layout_invalidate();
        request_sync();
    }
    return r;
}

// ---- Navigation in the grouped layout ----------------------------------------------------------------------
// game+0x140B930 UIElement::DispatchCommand(element, command id, pressed) -> handled. The page gets each D-pad (or
// left stick) press as two commands: its own (0x52 up, 0x4C down, 0x4E left, 0x50 right) and a navigation one
// (0x18 up, 0x1A down, 0x17 left, 0x19 right) that, unhandled, moves the grid's focus by index: +-1 for up/down,
// +-rows for left/right. In the grouped layout that's wrong (groups are padded to whole columns), so while it's
// in use the navigation commands are handled here: the tile next to the selected one in the layout gets the
// focus (game+0x140CA40 CommonListBox::FocusItemAtIndex; the selection follows the focus), or nothing happens
// at an edge, as in the game's other grids.
using DispatchFn = bool (*)(void* element, int id, bool pressed);
using FocusFn    = void (*)(void* list, int index);
DispatchFn g_dispatch_orig = nullptr;

bool navigate(int id) {
    int dcol = 0, drow = 0;
    switch (id) {
        case 0x17: dcol = -1; break;
        case 0x19: dcol = 1; break;
        case 0x18: drow = -1; break;
        case 0x1A: drow = 1; break;
        default: return false;
    }
    void* list = g_list;
    void* grid = g_grid;
    if (!list || !grid || !gcm::layout_active()) return false;
    const int cur = get_selected_index(list);
    if (cur < 0) return false;
    const int target = gcm::layout_neighbour(cur, dcol, drow);
    if (target >= 0 && target != cur) {
        gcm::layout_set_focus(target);
        gcm::layout_reveal(target);   // a tile that isn't made yet can't take the focus
        reinterpret_cast<FocusFn>(g_base_ + 0x140CA40)(grid, target);
    }
    return true;
}

bool navigate_safe(int id) {
    __try {
        return navigate(id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The plain grids (designs, photos, My Designs, Barn Finds): their page's D-pad (its list is named DesignList, ItemList
// or List).
bool plain_nav_safe(void* element, int id, bool pressed) {
    __try {
        for (const char* name : {"DesignList", "ItemList", "List"})
            if (void* list = find_name(element, name))
                if (gcm::layout_plain_nav(list, id, pressed)) return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return false;
}

// LB / RB into or out of GridCarMenu's own groups (the buy button's, the current car's, the recommended cars'): the
// page's own LB / RB go by the sort's key (the previous or next manufacturer...), which knows nothing of them (from the
// current car, first after the buy button, LB found no manufacturer before it and refused). There, the first car of
// the group before or after is selected here, and the grid puts its group at the left edge. True if handled.
volatile LONG g_bumper_held = 0;   // the bumper whose press was handled here (its release is too): 0x13 / 0x14
bool group_bumper(int id) {
    if (!g_list || !gcm::layout_active()) return false;
    const int cur = get_selected_index(g_list);
    const int g   = gcm::layout_group_of(cur);
    const int to  = g + (id == 0x13 ? -1 : 1);
    if (g < 0 || to < 0 || to >= gcm::layout_group_count()) return false;   // the page's own (or nothing) at the ends
    if (gcm::layout_group_kind(g) == gcm::kGroupCars && gcm::layout_group_kind(to) == gcm::kGroupCars) return false;
    int target = gcm::layout_group_first(to);
    if (target < 0) return false;
    void* boxed = nullptr;
    reinterpret_cast<void** (*)(void**, const int*)>(g_base_ + 0x336A10)(&boxed, &target);
    if (!boxed) return false;
    arm_jump();   // the grid follows the selection, the group in its first column
    reinterpret_cast<void (*)(void*, void*, void*)>(g_base_ + 0x15F8A70)(g_list, dp(0x36D1DD8), boxed);
    reinterpret_cast<void (*)(void*, int)>(g_base_ + 0x140CAF0)(g_list, target);
    release_obj(boxed);
    if (g_api->api_version >= 10) g_api->play_ui_sound(g_mod, FH2_SOUND_SELECT);
    return true;
}
bool group_bumper_safe(int id) {
    __try {
        return group_bumper(id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool dispatch_detour(void* element, int id, bool pressed) {
    // (Barn Finds is a car page too, set up as one: no GridList, its List a plain grid)
    if (element && (element != g_page_obj || !g_grid) && id >= 0x17 && id <= 0x1A && plain_nav_safe(element, id, pressed)) return true;
    if (!element || element != g_page_obj || !car_page_alive()) return g_dispatch_orig(element, id, pressed);
    if ((id == 0x13 || id == 0x14) && gcm::layout_active()) {
        if (!pressed && InterlockedCompareExchange(&g_bumper_held, 0, id) == id) return true;   // its press was handled here
        if (pressed && group_bumper_safe(id)) {
            InterlockedExchange(&g_bumper_held, id);
            InterlockedExchange(&g_jump_armed, 1);
            return true;
        }
    }
    if (element && element == g_page_obj && id == 0x14 && gcm::layout_active()) {
        // RB in the last group: the page's own "next manufacturer" goes somewhere in the middle of the list there.
        // Nothing comes after the last group, so RB does nothing (as LB does in the first).
        int cur = -1;
        __try { cur = g_list ? get_selected_index(g_list) : -1; } __except (EXCEPTION_EXECUTE_HANDLER) { cur = -1; }
        if (cur >= 0 && gcm::layout_group_of(cur) == gcm::layout_group_count() - 1) return true;
    }
    // The right stick's click (command 0x77) toggles the stats too, as its up and down do (the patched bindings, 0x42 /
    // 0x3E): a keyboard has no stick to push, and FH2 Mouse & Keyboard's right stick click key (V, or the middle mouse
    // button) presses this.
    if (element && element == g_page_obj && id == 0x77) return g_dispatch_orig(element, 0x42, pressed);
    if (element && element == g_page_obj && pressed) {
        // Not the D-pad / left stick (navigation 0x17..0x1A, the page's own 0x4C..0x52) and not A/B/X/Y/the stick toggle:
        // LB 0x13, RB 0x14, View (Jump to manufacturer) and the like.
        const bool nav = (id >= 0x17 && id <= 0x1A) || id == 0x4C || id == 0x4E || id == 0x50 || id == 0x52 || id == 0x3E || id == 0x42 ||
                         id == 0x77;
        InterlockedExchange(&g_jump_armed, nav ? 0 : 1);
    }
    if (element && element == g_page_obj && id >= 0x17 && id <= 0x1A) {
        if (!pressed && gcm::layout_active()) return true;   // its release: the press was handled here
        if (pressed && navigate_safe(id)) return true;
    }
    return g_dispatch_orig(element, id, pressed);
}

// The page's sort (game+0xCB5040) sorts its cars (the record set at page+0x428: 8-byte records at +0x28) with the
// quicksort game+0xC95DB0(set, first, last, comparer), then makes the list from them. After it, the current car is
// moved to the front (after the buy / rental buttons, if they're in it), where the grid gives it a group of its own.
using SortFn = void (*)(void* set, int first, int last, void* cmp);
SortFn g_sort_orig = nullptr;

bool record_flag(void* rec, const char* name) {
    void* b       = gcm::get_property(rec, name);
    const bool on = b && *reinterpret_cast<unsigned char*>(static_cast<char*>(b) + 0x28);
    release_obj(b);
    return on;
}

void current_first(void* set, int first, int last) {
    __try {
        void** recs = *reinterpret_cast<void***>(static_cast<char*>(set) + 0x28);
        if (!recs) return;
        int to = first;
        while (to <= last && (record_flag(recs[to], "IsBuyCarButton") || record_flag(recs[to], "IsRentalCarsButton") ||
                              record_flag(recs[to], "IsAllCarsButton")))
            ++to;
        for (int i = to; i <= last; ++i)
            if (record_flag(recs[i], "IsCurrent")) {
                void* cur = recs[i];
                for (int j = i; j > to; --j) recs[j] = recs[j - 1];
                recs[to] = cur;
                break;
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

void sort_detour(void* set, int first, int last, void* cmp) {
    g_sort_orig(set, first, last, cmp);
    current_first(set, first, last);
}

DWORD WINAPI hook_thread(LPVOID) {
    char* base = static_cast<char*>(g_api->wait_for_code(0xFFFFFFFFu));
    if (!base) return 0;
    g_base_ = base;
    gcm::g_base = base;

    FH2Hook* setup = g_api->hook_function(g_mod, "CarSelect::Setup", base + 0xCAAFE0, reinterpret_cast<void*>(&setup_detour),
                                          reinterpret_cast<void**>(&g_setup_orig));
    FH2Hook* sel   = g_api->hook_function(g_mod, "ItemsSelector::OnSelectionChanged", base + 0x1418F40,
                                          reinterpret_cast<void*>(&selchg_detour), reinterpret_cast<void**>(&g_selchg_orig));
    FH2Hook* items = g_api->hook_function(g_mod, "ItemsControl::ItemsChanged", base + 0x166C930,
                                          reinterpret_cast<void*>(&itemschg_detour), reinterpret_cast<void**>(&g_itemschg_orig));
    FH2Hook* upd   = g_api->hook_function(g_mod, "CommonListBox::Update", base + 0x140B890,
                                          reinterpret_cast<void*>(&update_detour), reinterpret_cast<void**>(&g_update_orig));
    FH2Hook* pupd  = g_api->hook_function(g_mod, "CarSelect update (the tab row's slide, Jump to manufacturer)", base + 0xCAE2D0,
                                          reinterpret_cast<void*>(&page_update_detour), reinterpret_cast<void**>(&g_page_update_orig));
    const bool hooked = setup && sel && items && upd && pupd;
    gcm::layout_install(g_api, g_mod, base, &logf);
    gcm::layout_set_poke(&poke_tick);
    gcm::layout_set_on_built(&request_sync);     // the tabs need the groups: refresh them once they're known
    gcm::layout_set_on_unsorted(&on_unsorted);
    gcm::layout_set_page_sort(&page_sort_key);
    FH2Hook* sorter = g_api->hook_call(g_mod, "CarSelect sort: current car first", base + 0xCB510A,
                                       reinterpret_cast<void*>(&sort_detour), reinterpret_cast<void**>(&g_sort_orig));
    if (sorter) g_api->enable_hooks(g_mod, sorter);
    else logf("could not hook the car page's sort; the current car stays where the sort puts it");
    g_api->hook_function(g_mod, "UIElement::DispatchCommand", base + 0x140B930, reinterpret_cast<void*>(&dispatch_detour),
                         reinterpret_cast<void**>(&g_dispatch_orig));
    if (!hooked) logf("could not hook the car page; the grid won't follow LB/RB, filters or sorting");

    // mov edx, 0x52 / 0x4C  ->  mov edx, 0x42 / 0x3E
    static const unsigned char up_old[] = {0xBA, 0x52, 0, 0, 0}, up_new[] = {0xBA, 0x42, 0, 0, 0};
    static const unsigned char dn_old[] = {0xBA, 0x4C, 0, 0, 0}, dn_new[] = {0xBA, 0x3E, 0, 0, 0};
    FH2Hook* p1 = g_api->patch_bytes(g_mod, "CarSelect: stats toggle on right stick up", base + 0xCAB2E1, up_old, up_new, 5);
    FH2Hook* p2 = g_api->patch_bytes(g_mod, "CarSelect: stats toggle on right stick down", base + 0xCAB303, dn_old, dn_new, 5);
    if (!(p1 && p2)) logf("could not move the stats toggle to the right stick; D-pad up/down toggles it as before");

    if (hooked) g_api->enable_hooks(g_mod, setup), g_api->enable_hooks(g_mod, sel), g_api->enable_hooks(g_mod, items),
        g_api->enable_hooks(g_mod, upd), g_api->enable_hooks(g_mod, pupd);
    if (p1 && p2) g_api->enable_hooks(g_mod, p1), g_api->enable_hooks(g_mod, p2);
    if (hooked) g_api->enable_hooks(g_mod, nullptr);   // the layout's hooks
    gcm::favorites_install(base);
    gcm::make_jump_install(base);
    return 0;
}

// ---- Long names ---------------------------------------------------------------------------------------------
// The game's TextTrimming goes wrong on a name much longer than its tile: it draws it smaller first and then
// cuts it short, leaving a gap. So a long name is cut here, at the width the tile's title has (an estimate from
// Anthem_B at 28 px, capitals: about 22 average letters), and given to the tile with "..." (page text, API 11);
// every other car gets "" and the tile shows its own binding.
double letter_width(wchar_t c) {
    switch (c) {
        case L' ': case L'.': case L',': case L'\'': case L'I': case L'1': case L'J': case L'(': case L')': case L'-': return 0.55;
        case L'M': case L'W': return 1.35;
        default: return 1.0;
    }
}
constexpr double kTitleWidth = 23.0;   // a name this wide or less fits as it is
constexpr double kCutWidth   = 21.0;   // what's kept of a longer one, before "..."

void long_name_body(void* rec, char* out, size_t size) {
    out[0] = 0;
    if (gcm::class_name(rec) != "CarRecord") return;
    void* b          = gcm::get_property(rec, "DisplayName");
    std::wstring nm  = gcm::boxed_string(b);
    gcm::release(b);
    if (nm.empty()) return;
    CharUpperBuffW(nm.data(), static_cast<DWORD>(nm.size()));
    double w = 0;
    for (wchar_t c : nm) w += letter_width(c);
    if (w <= kTitleWidth) return;
    std::wstring cut;
    double used = 0;
    for (wchar_t c : nm) {
        if (used + letter_width(c) > kCutWidth) break;
        cut += c;
        used += letter_width(c);
    }
    while (!cut.empty() && cut.back() == L' ') cut.pop_back();
    cut += L"...";
    WideCharToMultiByte(CP_UTF8, 0, cut.c_str(), -1, out, static_cast<int>(size), nullptr, nullptr);
}
void long_name(void*, void* rec, char* out, size_t size) {
    __try {
        long_name_body(rec, out, size);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out[0] = 0;
    }
}

// ---- The group tabs -------------------------------------------------------------------------------------------
// The strip over the grid shows the group before the selected car's (or all of them, when they fit), the selected car's, and the ones after it (page
// texts GridCarMenu_Tab0..13 on the page, Tab1 the selected group's; empty when the cars aren't grouped or there's no
// such group). They're worked out on the UI thread (do_sync) and read there too.
constexpr int kTabs = 14;
int g_tab_group = -1;            // the group in Tab0
std::wstring g_tab_sig;          // the grouping the tabs were made for: a new sort or filter refreshes them
std::string g_tab_text[kTabs];
// The recommended cars' group has no name of the game's in the car data: its tab shows the game's own translated
// "Recommended" (CarFlow.IDS_ModelSelect_IsRecommended, in the page) while GridCarMenu_Tab<k>Rec is "1".
bool g_tab_rec[kTabs] = {};
bool g_tab_buy[kTabs] = {};   // the page's buttons' group: the game's own "Buy car" (ScreenTitles.IDS_BuyCar)
std::string g_tab_click[kTabs];   // for FH2 Mouse & Keyboard: what a click on the tab presses ("FH2Mouse:RB 3")
bool g_tab_sel[kTabs] = {};   // the selected car's group: highlighted (GridCarMenu_Tab<k>Sel)

// ---- The tab row's slide ----
// When the row's first tab changes (LB/RB: the group before the selected one is first), the row is drawn where its
// tabs were (shifted by the width of the tabs that left at the left, or that came in there) and slides back to 0,
// chasing it as the grid's slide does, a step each frame of the car page's update. The widths are the tabs' own
// (ActualWidth, before their texts change) or, failing that, the estimate the strip's fit uses.
int g_tab_start   = -1;     // the group in Tab0 now
float g_tab_shift = 0;      // the row drawn this far right
double g_tab_t0   = 0;      // the last step
void* g_tab_btn[kTabs] = {};   // the tabs (Buttons GCM_Tab0..13), found once per page

double tab_now_ms() {
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return 1000.0 * static_cast<double>(t.QuadPart) / static_cast<double>(f.QuadPart);
}

void set_tab_shift(float x) {
    if (x == g_tab_shift) return;
    g_tab_shift = x;
    g_api->page_text_changed(g_mod, "GridCarMenu_TabX", nullptr);
    g_api->page_text_changed(g_mod, "GridCarMenu_TabXFine", nullptr);
}

float tab_estimate(int group) { return 38.0f + 11.0f * static_cast<float>(gcm::layout_group_name(group).size()); }

// Tab k's width on screen now (0 if it can't be read).
float tab_width(int k) {
    if (!g_page_obj || k < 0 || k >= kTabs) return 0;
    if (!g_tab_btn[k]) g_tab_btn[k] = find_name(g_page_obj, ("GCM_Tab" + std::to_string(k)).c_str());
    void* b = g_tab_btn[k] ? gcm::get_property(g_tab_btn[k], "ActualWidth") : nullptr;
    float w = 0;
    if (b) {
        const double d = *reinterpret_cast<double*>(static_cast<char*>(b) + 0x28);
        const float f  = *reinterpret_cast<float*>(static_cast<char*>(b) + 0x28);
        w              = (d > 1 && d < 2000) ? static_cast<float>(d) : (f > 1 && f < 2000 ? f : 0);
        release_obj(b);
    }
    static bool told = false;
    if (!told) {
        told = true;
        logf("tab row slide: the tabs' widths are %s", w > 0 ? "read from the page" : "estimated from their names");
    }
    return w;
}

// The first tab goes from group `from` to `to`: the row starts where its tabs were.
bool g_slide_on_tabs();   // the setting (below)
void tab_slide(int from, int to) {
    if (!g_slide_on_tabs()) return set_tab_shift(0);
    const int d = to - from;
    if (d == 0 || d > 6 || d < -6) return set_tab_shift(0);   // far: as it was, at once
    float w = 0;
    if (d > 0) {
        // the tabs leaving at the left, as they are now (before their texts change)
        for (int k = 0; k < d; ++k) {
            const float m = tab_width(k);
            w += m > 0 ? m : tab_estimate(from + k);
        }
    } else {
        for (int k = 0; k < -d; ++k) w -= tab_estimate(to + k);   // the ones coming in, not laid out yet
    }
    if (g_tab_shift == 0) g_tab_t0 = tab_now_ms();
    set_tab_shift(g_tab_shift + w);
}

void tab_slide_step() {
    if (g_tab_shift == 0) return;
    const double now = tab_now_ms();
    const double dt  = std::min(now - g_tab_t0, 100.0);
    g_tab_t0         = now;
    const float s    = static_cast<float>(g_tab_shift * std::exp(-dt / gcm::kSlideChaseMs));
    set_tab_shift(s > -0.5f && s < 0.5f ? 0.0f : s);
}

void tabs_follow(int selected) {
    const int group = gcm::layout_group_of(selected);
    std::wstring sig = std::to_wstring(gcm::layout_group_count()) + L"|" + gcm::layout_group_name(0) + L"|" + gcm::layout_group_name(1);
    if (group == g_tab_group && sig == g_tab_sig) return;
    const bool g_tab_sig_kept = sig == g_tab_sig;
    g_tab_group = group;
    g_tab_sig.swap(sig);
    // When every group fits in the strip (an estimate from the names' lengths: Anthem_B at 30 px plus the tab's
    // margins, in the strip's 1290 px), all of them show from the first; otherwise from the one before the selected.
    const int count = gcm::layout_group_count();
    int width = 0;
    for (int g = 0; g < count && width <= 1290; ++g) width += 38 + 11 * static_cast<int>(gcm::layout_group_name(g).size());
    const int start = (count <= kTabs && width <= 1290) ? 0 : (group > 0 ? group - 1 : 0);
    if (g_tab_start >= 0 && group >= 0 && start != g_tab_start && g_tab_sig_kept) tab_slide(g_tab_start, start);
    g_tab_start = group >= 0 ? start : -1;
    for (int k = 0; k < kTabs; ++k) {
        const std::wstring w = group >= 0 ? gcm::layout_group_name(start + k) : L"";
        const bool sel       = group >= 0 && start + k == group;
        char buf[256] = "";
        WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, buf, sizeof buf, nullptr, nullptr);
        const int kind = group >= 0 ? gcm::layout_group_kind(start + k) : gcm::kGroupCars;
        const bool rec = kind == gcm::kGroupRecommended, buy = kind == gcm::kGroupBuy;
        // Only the texts that changed are read again: each one makes the page lay the strip out anew.
        const std::string name = "GridCarMenu_Tab" + std::to_string(k);
        if (g_tab_text[k] != buf) g_tab_text[k] = buf, g_api->page_text_changed(g_mod, name.c_str(), nullptr);
        if (g_tab_rec[k] != rec) g_tab_rec[k] = rec, g_api->page_text_changed(g_mod, (name + "Rec").c_str(), nullptr);
        if (g_tab_sel[k] != sel) g_tab_sel[k] = sel, g_api->page_text_changed(g_mod, (name + "Sel").c_str(), nullptr);
        if (g_tab_buy[k] != buy) g_tab_buy[k] = buy, g_api->page_text_changed(g_mod, (name + "Buy").c_str(), nullptr);
        // A click on a tab: LB or RB as many times as there are groups between it and the selected car's.
        const int steps   = group >= 0 ? start + k - group : 0;
        std::string click = "FH2Mouse:";
        if (steps) click += (steps > 0 ? "RB " : "LB ") + std::to_string(steps > 0 ? steps : -steps);
        if (g_tab_click[k] != click) g_tab_click[k] = click, g_api->page_text_changed(g_mod, (name + "Click").c_str(), nullptr);
    }
}

void tabs_reset() {
    g_tab_group = -1, g_tab_sig.clear();
    g_tab_start = -1;
    for (void*& b : g_tab_btn) b = nullptr;
    if (g_tab_shift != 0) set_tab_shift(0);
}

void tab_text(void* user, void*, char* out, size_t size) {
    const int k = static_cast<int>(reinterpret_cast<intptr_t>(user));
    std::snprintf(out, size, "%s", k >= 0 && k < kTabs ? g_tab_text[k].c_str() : "");
}

void tab_rec(void* user, void*, char* out, size_t size) {
    const int k = static_cast<int>(reinterpret_cast<intptr_t>(user));
    std::snprintf(out, size, "%s", k >= 0 && k < kTabs && g_tab_rec[k] ? "1" : "");
}

void tab_buy(void* user, void*, char* out, size_t size) {
    const int k = static_cast<int>(reinterpret_cast<intptr_t>(user));
    std::snprintf(out, size, "%s", k >= 0 && k < kTabs && g_tab_buy[k] ? "1" : "");
}

void tab_click(void* user, void*, char* out, size_t size) {
    const int k = static_cast<int>(reinterpret_cast<intptr_t>(user));
    std::snprintf(out, size, "%s", k >= 0 && k < kTabs ? g_tab_click[k].c_str() : "");
}

void tab_sel(void* user, void*, char* out, size_t size) {
    const int k = static_cast<int>(reinterpret_cast<intptr_t>(user));
    std::snprintf(out, size, "%s", k >= 0 && k < kTabs && g_tab_sel[k] ? "1" : "");
}

void add_tab_texts(const FH2ModApi* api) {
    if (api->api_version < 11) return;
    for (int k = 0; k < kTabs; ++k) {
        const std::string name = "GridCarMenu_Tab" + std::to_string(k);
        api->add_page_text(g_mod, name.c_str(), &tab_text, reinterpret_cast<void*>(static_cast<intptr_t>(k)));
        api->add_page_text(g_mod, (name + "Rec").c_str(), &tab_rec, reinterpret_cast<void*>(static_cast<intptr_t>(k)));
        api->add_page_text(g_mod, (name + "Sel").c_str(), &tab_sel, reinterpret_cast<void*>(static_cast<intptr_t>(k)));
        api->add_page_text(g_mod, (name + "Buy").c_str(), &tab_buy, reinterpret_cast<void*>(static_cast<intptr_t>(k)));
        api->add_page_text(g_mod, (name + "Click").c_str(), &tab_click, reinterpret_cast<void*>(static_cast<intptr_t>(k)));
    }
}

// The "Scroll animation" setting: the grid's and the tab row's slides (on at once, no restart).
bool g_slide_on = true;
bool g_slide_on_tabs() { return g_slide_on; }
bool read_slide() { return GetPrivateProfileIntW(L"GridCarMenu", L"Slide", 1, g_ini.c_str()) != 0; }
void apply_slide(bool on) {
    g_slide_on = on;
}

bool read_placeholders() { return GetPrivateProfileIntW(L"GridCarMenu", L"Placeholders", 0, g_ini.c_str()) != 0; }

void on_toggle(void*, const char* key, int value) {
    if (std::strcmp(key, "Placeholders") == 0) {
        WritePrivateProfileStringW(L"GridCarMenu", L"Placeholders", value ? L"1" : L"0", g_ini.c_str());
        gcm::layout_set_placeholders(value != 0);
        return;
    }
    if (std::strcmp(key, "Slide") == 0) {
        WritePrivateProfileStringW(L"GridCarMenu", L"Slide", value ? L"1" : L"0", g_ini.c_str());
        apply_slide(value != 0);
        if (g_api->api_version >= 11) g_api->page_text_changed(g_mod, "GridCarMenu_Slide", nullptr);   // the grids' XAML
        return;
    }
    if (std::strcmp(key, "Picture") == 0) {
        WritePrivateProfileStringW(L"GridCarMenu", L"Picture", value == 1 ? L"1" : L"0", g_ini.c_str());
        return;
    }
    if (std::strcmp(key, "Grid") != 0) return;
    write_enabled(value != 0);
}

} // namespace

FH2MOD_EXPORT int fh2mod_init(const FH2ModApi* api) {
    if (api->api_version < 4) return 1; // settings rows need API 4 (set_file needs 2)
    g_api = api;

    FH2ModInfo info{};
    info.size             = sizeof info;
    info.name             = "Grid Car Menu";
    info.version          = GRIDCARMENU_VERSION;
    info.github_repo      = "qiangqiang101/FH2-GridCarMenu";
    info.platform_version = FH2MOD_PLATFORM_VERSION;
    info.check_updates    = 1;
    info.description      = FH2_TR_DESCRIPTION("Shows the Autoshow and My Cars as a grid of car tiles instead of a single row.");
    g_mod                 = api->register_mod(&info);
    if (!g_mod) return 1;
    gcm::texts_init(api, g_mod);

    g_ini = std::wstring(api->azimuth_dir) + L"/fh2-mods/GridCarMenu.ini";
    const bool enabled = read_enabled();

    FH2Setting s{};
    s.size          = sizeof s;
    s.key           = "Grid";
    // L10N(row-label): the switch that turns the mod on and off (the mod's name)
    s.label         = FH2_TR(api, g_mod, "row.Grid.label", "Grid Car Menu");
    s.description   = FH2_TR(api, g_mod, "row.Grid.description", "Autoshow and My Cars as a grid of tiles.");
    s.value         = enabled ? 1 : 0;
    s.needs_restart = 1;
    s.on_change     = on_toggle;
    api->add_setting(g_mod, &s);

    if (enabled && api->api_version >= 9) {
        // L10N(choice): the car's picture on the tiles: seen from the front / from the side
        static const char* const kPictures[] = {FH2_TR(api, g_mod, "row.Picture.choice.0", "Front"),
                                                FH2_TR(api, g_mod, "row.Picture.choice.1", "Side")};
        FH2Setting p{};
        p.size          = sizeof p;
        p.key           = "Picture";
        p.label         = FH2_TR(api, g_mod, "row.Picture.label", "Car pictures");
        p.description   = FH2_TR(api, g_mod, "row.Picture.description",
                                 "The picture of each car on the tiles: from the front, or from the side.");
        p.kind          = FH2_SETTING_CHOICE;
        p.choices       = kPictures;
        p.choice_count  = 2;
        p.value         = read_picture();
        p.needs_restart = 1;
        p.on_change     = on_toggle;
        api->add_setting(g_mod, &p);
    }

    if (enabled) {
        apply_slide(read_slide());
        FH2Setting a{};
        a.size        = sizeof a;
        a.key         = "Slide";
        // L10N(row-label): the switch for the grid's and the tabs' sliding when they scroll
        a.label       = FH2_TR(api, g_mod, "row.Slide.label", "Scroll animation");
        a.description = FH2_TR(api, g_mod, "row.Slide.description",
                               "The grid of cars and the group tabs slide when they scroll. Off: they move at once.");
        a.value       = g_slide_on ? 1 : 0;
        a.on_change   = on_toggle;
        api->add_setting(g_mod, &a);

        gcm::layout_set_placeholders(read_placeholders());
        FH2Setting e{};
        e.size        = sizeof e;
        e.key         = "Placeholders";
        // L10N(row-label): the switch for the frosted tiles in the grid's empty cells
        e.label       = FH2_TR(api, g_mod, "row.Placeholders.label", "Empty tile placeholders");
        e.description = FH2_TR(api, g_mod, "row.Placeholders.description",
                               "The grid's empty cells show a frosted tile. Turning it on can cost some frame rate.");
        e.value       = read_placeholders() ? 1 : 0;
        e.on_change   = on_toggle;
        api->add_setting(g_mod, &e);

    }

    if (enabled) {
        install_page();
        install_resource_page(L"DESIGNS_XAML", "UI/Scenes/Anthem/A_RecommendedDesigns.xaml");   // the designs' grid
        install_resource_page(L"PHOTOS_XAML", "UI/Scenes/Anthem/A_PhotoCuration.xaml");          // the Photo Gallery's grid
        // the garage's My Designs and Barn Finds: their tiles' car picture follows the "Car pictures" setting
        install_resource_page(L"LOADSAVE_XAML", "UI/Scenes/Anthem/A_LoadSave.xaml",
                              "ImageSource=\"{Binding Thumbnail}\" Stretch=\"Uniform\" Width=\"256\"", "ImageSource=\"{Binding Thumbnail}\"");
        install_resource_page(L"BARNFINDS_XAML", "UI/Scenes/Anthem/A_CarSelectBarnFinds.xaml",
                              "x:Name=\"TilePicture\" ImageSource=\"{Binding SmallThumbnail}\"", "ImageSource=\"{Binding SmallThumbnail}\"");
        if (api->api_version >= 11) api->add_page_text(g_mod, "GridCarMenu_LongName", &long_name, nullptr);
        else logf("this FH2 Mod Platform (API %d) is too old for the group tabs and long names (they need API 11); "
                  "use the DWrite.dll that comes with GridCarMenu", api->api_version);
        add_tab_texts(api);
        // the tab row's slide, for the XAML's two transforms: a coarse part in 32 px steps and the rest, so each page
        // text keeps to few different values (at most 256 each in a session)
        if (api->api_version >= 11) {
            // the "Scroll animation" setting for the grids' XAML: "0" off (their panel's slide cut to nothing)
            api->add_page_text(g_mod, "GridCarMenu_Slide", [](void*, void*, char* out, size_t size) {
                std::snprintf(out, size, "%s", g_slide_on ? "1" : "0");
            }, nullptr);
            api->add_page_text(g_mod, "GridCarMenu_TabX", [](void*, void*, char* out, size_t size) {
                std::snprintf(out, size, "%d", static_cast<int>(std::lround(g_tab_shift / 32.f)) * 32);
            }, nullptr);
            api->add_page_text(g_mod, "GridCarMenu_TabXFine", [](void*, void*, char* out, size_t size) {
                std::snprintf(out, size, "%d", static_cast<int>(std::lround(g_tab_shift - static_cast<float>(std::lround(g_tab_shift / 32.f)) * 32.f)));
            }, nullptr);
        }
        gcm::favorites_init(api, g_mod, g_ini.c_str(), &logf, &car_page);
        gcm::make_jump_init(api, g_mod, api->azimuth_dir, g_ini.c_str(), {&car_page, &arm_jump, &logf});
        if (api->api_version >= 7)
            if (HANDLE t = CreateThread(nullptr, 0, hook_thread, nullptr, 0, nullptr)) CloseHandle(t);
    } else {
        api->clear_file(g_mod, nullptr);
        logf("switched off in the settings; the game's own car menu is used");
    }
    return 0;
}
