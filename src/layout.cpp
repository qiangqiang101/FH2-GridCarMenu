#include "layout.hpp"

#include "gamecore.hpp"
#include "texts.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <string>
#include <unordered_map>
#include <vector>

// The game's VirtualizingTilePanel (Orientation Vertical: items fill a column, then the next):
//   game+0x140E930  GetChildRect(panel, Rect* out, int index, Size* final)  row = index % rows, col = index / rows
//                   (also used by BringIndexIntoView, game+0x1408480)
//   game+0x1408DF0  CalculateExtent(panel, Size* out, Size* available, int itemCount)   from UpdateScrollInfo
//   game+0x14107E0  GetVisibleRange(panel, int* first, int* last)   which items to realize for the scroll offset
//   game+0x140E7C0  GetCleanupRange(panel, int* first, int* last)   which realized items CleanUpItems keeps
//   game+0x14D8CB0  ItemsOwner(panel) -> the ItemsControl it hosts items for (no reference)
//   game+0x1432BE0  ChildHeight(panel), game+0x1432C70 ChildWidth(panel)  (floats)
// Panel fields: +0x264 extent (w, h), +0x26C viewport (w, h), +0x274 offset (x, y).

namespace gcm {
namespace {

using RectFn   = float* (*)(void* panel, float* out, int index, float* final_size);
using ExtentFn = float* (*)(void* panel, float* out, float* available, int count);
using RangeFn  = void (*)(void* panel, int* first, int* last);
using OwnerFn  = void* (*)(void* panel);
using FloatFn  = float (*)(void* panel);

RectFn o_rect     = nullptr;
ExtentFn o_extent = nullptr;
RangeFn o_range   = nullptr;
RangeFn o_keep    = nullptr;
void (*g_log)(const char*, ...) = nullptr;
void (*g_on_built)() = nullptr;
int (*g_page_sort)() = nullptr;   // the page's own sort, as one of the groups' keys (-1: none or unknown)
void (*g_on_unsorted)() = nullptr;   // 4 or more cars in no order the groups know: the mod asks the page to sort them   // the groups were (re)worked out: the mod refreshes what shows them

void* g_grid = nullptr;
bool g_dirty = true;
int g_count  = -1;
int g_rows   = 3;
std::vector<int> g_slot;          // item index -> layout slot
std::vector<int> g_item_at_slot;  // slot -> item index, or -1 for padding
int g_total_slots = 0;
// Columns of one group sit closer than the gap between groups (as Forza Horizon 6 has it): column c is drawn
// g_tight[c] * kTightenBy px left of where the panel puts it, g_tight[c] being how many same-group column
// boundaries come before it.
constexpr float kTightenBy = 7.0f;
constexpr float kEndRoom   = 24.0f;   // after the last column   // the tiles' 16 px gap becomes 9 px inside a group
std::vector<int> g_tight;
// How far left of the panel's place column `col` is drawn (before the first: none; after the last: as the last).
float tighten(int col) {
    if (col <= 0 || g_tight.empty()) return 0.0f;
    const int t = col < static_cast<int>(g_tight.size()) ? g_tight[static_cast<size_t>(col)] : g_tight.back();
    return static_cast<float>(t) * kTightenBy;
}
float col_x(int col, float cw) { return static_cast<float>(col) * cw - tighten(col); }
// The column whose left edge is at x or before it.
int col_at(float x, float cw) {
    int lo = 0, hi = static_cast<int>(g_tight.size()) - 1;
    while (lo < hi) {
        const int mid = (lo + hi + 1) / 2;
        if (col_x(mid, cw) <= x) lo = mid; else hi = mid - 1;
    }
    return lo;
}
float g_arranged_height = 0;
bool g_active     = false;

bool is_our_panel(void* panel) {
    if (!g_grid || !panel) return false;
    __try {
        return reinterpret_cast<OwnerFn>(g_base + 0x14D8CB0)(panel) == g_grid;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// ---- Working out the groups -------------------------------------------------------------------------------
// The page sorts the list itself (X: manufacturer, class, year, value, championship); the sort isn't told to the
// list, so it's read off the cars: the key whose values come in the fewest runs, as long as that's clearly a
// grouping. The cars the page puts first as recommended ("IsRecommended") are one group of their own.
struct Car {
    bool recommended = false;
    bool special     = false;   // the page's "buy a car" / "rental cars" / "all cars" button, not a car
    bool current     = false;   // the car the player is in
    bool all_cars    = false;   // the paint shop's "All cars" button (special too)
    long long make = 0, cls = 0, year = 0, decade = 0, bucket = 0, price = 0, value = 0, band = 0;
    std::wstring make_name, bucket_name;   // for the group tabs
};

// The groups in order, for the tab strip: the first car of each and its name.
struct Group {
    int first;
    std::wstring name;
    int kind;   // GroupKind
};
std::vector<Group> g_groups;
int g_sort = -1;   // the sort the cars were last found in (keys in build_layout): kept while a filter changes
std::wstring upper(std::wstring w) {
    if (!w.empty()) CharUpperBuffW(w.data(), static_cast<DWORD>(w.size()));
    return w;
}

long long boxed_key(void* item, const char* prop, bool text) {
    void* b      = get_property(item, prop);
    long long v  = 0;
    if (text) {
        const std::wstring s = boxed_string(b);
        for (wchar_t c : s) v = v * 131 + c;
    } else {
        v = b ? *reinterpret_cast<long long*>(static_cast<char*>(b) + 0x28) : 0;
    }
    release(b);
    return v;
}

// The cars' keys, by record: a re-sort or a filter only reads cars not seen before. Cleared when the page opens.
std::unordered_map<void*, Car> g_cache;
std::vector<void*> g_recs;   // the records in the order the last layout was built for
std::unordered_map<void*, int> g_rec_index;   // ... and each one's index (the scroll panel's arrange)
int g_built_rows = 0;

// 1: read (cars filled), 0: the same records in the same order as last time (nothing to do), -1: failed.
// Price bands for the Value sort's tabs.
constexpr long long kBandTop[]           = {10000, 25000, 50000, 100000, 250000, 500000, 1000000};
const wchar_t* const kBandName[]         = {L"", L"10K - 25K", L"25K - 50K", L"50K - 100K", L"100K - 250K",
                                            L"250K - 500K", L"500K - 1M", L"1M +"};
long long price_band(long long price) {
    long long b = 0;
    while (b < 7 && price >= kBandTop[b]) ++b;
    return b;
}

int read_cars(void* grid, std::vector<Car>& cars) {
    void* items = items_of(grid);
    if (!items) return -1;
    const int n = item_count(items);
    if (n < 0 || n > 5000) return -1;
    using AtFn = void** (*)(void*, void**, int);
    auto at    = reinterpret_cast<AtFn>((*reinterpret_cast<void***>(items))[9]);   // ItemCollection::GetItemAt
    std::vector<void*> recs(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        void* rec = nullptr;
        at(items, &rec, i);
        if (!rec) return -1;
        recs[static_cast<size_t>(i)] = rec;
        release(rec);   // the collection keeps it alive; only its identity is kept here
    }
    if (recs == g_recs && g_built_rows == g_rows) return 0;
    cars.assign(static_cast<size_t>(n), Car{});
    for (int i = 0; i < n; ++i) {
        void* rec = recs[static_cast<size_t>(i)];
        auto hit  = g_cache.find(rec);
        if (hit != g_cache.end()) {
            cars[static_cast<size_t>(i)] = hit->second;
            continue;
        }
        Car& c  = cars[static_cast<size_t>(i)];
        void* r = get_property(rec, "IsRecommended");
        c.recommended = r && *reinterpret_cast<unsigned char*>(static_cast<char*>(r) + 0x28);
        {
            void* b   = get_property(rec, "IsCurrent");
            c.current = b && *reinterpret_cast<unsigned char*>(static_cast<char*>(b) + 0x28);
            release(b);
        }
        for (const char* f : {"IsBuyCarButton", "IsRentalCarsButton", "IsAllCarsButton"}) {
            void* b       = get_property(rec, f);
            const bool on = b && *reinterpret_cast<unsigned char*>(static_cast<char*>(b) + 0x28);
            c.special |= on;
            if (on && f[2] == 'A') c.all_cars = true;
            release(b);
        }
        release(r);
        c.make   = boxed_key(rec, "MakeID", false);
        c.cls    = boxed_key(rec, "ClassID", false);
        c.year   = boxed_key(rec, "Year", false);
        c.decade = c.year / 10;
        {
            void* b = get_property(rec, "CarCreditCost");   // a boxed int
            c.price = b ? *reinterpret_cast<int*>(static_cast<char*>(b) + 0x28) : 0;
            release(b);
            // A car's value (My Cars: the price plus its upgrades, what its Value sort uses); the Autoshow's cars
            // have it too, or not, and then the price stands for it.
            void* v = get_property(rec, "CarValue");
            c.value = v ? *reinterpret_cast<int*>(static_cast<char*>(v) + 0x28) : c.price;
            release(v);
        }
        c.bucket = boxed_key(rec, "CarBucket", true);
        for (auto [prop, out] : {std::pair<const char*, std::wstring*>{"MakeName", &c.make_name}, {"CarBucket", &c.bucket_name}}) {
            void* b = get_property(rec, prop);
            *out    = upper(boxed_string(b));
            release(b);
        }
        g_cache.emplace(rec, c);
    }
    g_recs.swap(recs);
    g_rec_index.clear();   // made again from these (the arrange): an old page's records can come back at the same addresses
    g_built_rows = g_rows;
    return 1;
}

int read_cars_safe(void* grid, std::vector<Car>& cars) {
    __try {
        return read_cars(grid, cars);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

void build_layout() {
    g_dirty = false;
    std::vector<Car> cars;
    const int got = read_cars_safe(g_grid, cars);
    if (got == 0) return;   // the same cars in the same order: the layout stands
    g_active = false;
    g_slot.clear();
    g_item_at_slot.clear();
    g_tight.clear();
    g_groups.clear();
    g_total_slots = 0;
    if (got < 0) {
        g_recs.clear(), g_rec_index.clear();
        if (g_log) g_log("couldn't read the cars; the grid is laid out without groups");
        return;
    }
    const int n = static_cast<int>(cars.size());
    g_count     = n;

    // The leading recommended cars, then the rest grouped by the key with the fewest runs.
    // The page's buttons first (buy a car, rental cars: a group of their own, as Forza Horizon 6 has it), then the
    // recommended cars (another), then the rest.
    int specials = 0;
    while (specials < n && cars[static_cast<size_t>(specials)].special) ++specials;
    int cur = specials;   // the current car (the sort puts it first, see gridcarmenu.cpp): a group of its own
    while (cur < n && cars[static_cast<size_t>(cur)].current) ++cur;
    int head = cur;
    while (head < n && cars[static_cast<size_t>(head)].recommended) ++head;
    if (head == n) head = cur;
    long long Car::* keys[] = {&Car::make, &Car::cls, &Car::decade, &Car::bucket, &Car::band};   // groups, by sort
    const char* names[]     = {"manufacturer", "class", "decade", "championship", "value"};
    int best = -1, best_runs = 0;
    const int rest = n - head;

    // Which sort the page uses isn't told to the list, so it's read off the cars: each sort puts them in order of its
    // own key (makes A to Z, classes, years, values; either way), and a filter keeps that order. The sort found last
    // time is kept while the cars are still in its order (a filter can leave cars that happen to be in order by other
    // keys too). A key that's the same for every car is what a filter picked; if it's the sort's, the cars are one group.
    auto in_order = [&](auto&& get) {
        bool up = true, down = true, varied = false;
        for (int i = head + 1; i < n; ++i) {
            const auto a = get(cars[static_cast<size_t>(i - 1)]), b = get(cars[static_cast<size_t>(i)]);
            up &= !(b < a), down &= !(a < b), varied |= a != b;
        }
        return std::pair<bool, bool>{up || down, varied};   // in order; not all the same
    };
    const auto by_make  = in_order([](const Car& c) { return c.make_name; });
    const auto by_class = in_order([](const Car& c) { return c.cls; });
    const auto by_year  = in_order([](const Car& c) { return c.year; });
    const auto by_champ = in_order([](const Car& c) { return c.bucket_name; });
    const auto by_val   = in_order([](const Car& c) { return c.value; });
    const auto by_price = in_order([](const Car& c) { return c.price; });
    const bool value_ok = (by_val.first && by_val.second) || (by_price.first && by_price.second);
    for (Car& c : cars) c.band = price_band(by_val.first && by_val.second ? c.value : c.price);
    const std::pair<bool, bool> order[5] = {by_make, by_class, by_year, by_champ, {value_ok, value_ok}};

    auto runs_of = [&](int k) {
        int runs = 0;
        for (int i = head; i < n; ++i)
            if (i == head || cars[static_cast<size_t>(i)].*keys[k] != cars[static_cast<size_t>(i - 1)].*keys[k]) ++runs;
        return runs;
    };
    // The page's own sort, when the cars are in its order: few cars can be in the order of other keys too (four cars
    // by manufacturer can also be in class order, which has fewer groups).
    const int told = g_page_sort ? g_page_sort() : -1;
    if (rest >= 1 && told >= 0 && order[told].first) {
        best = g_sort = told;
    } else if (rest >= 1 && g_sort >= 0 && order[g_sort].first) {
        best = g_sort;   // the same sort as before, still in its order (or one group of it)
    } else {
        // A new sort: the key the cars are in order of (and that varies), with the fewest groups.
        for (int k = 0; k < 5; ++k)
            if (order[k].first && order[k].second && rest >= 4) {
                const int r = runs_of(k);
                if (best < 0 || r < best_runs) best = k, best_runs = r;
            }
        // Nothing in order: the old guess, the varying key with the fewest groups, if they're groups at all.
        if (best < 0) {
            for (int k = 0; k < 4; ++k) {
                const int r = runs_of(k);
                if (r > 1 && (best < 0 || r < best_runs)) best = k, best_runs = r;
            }
            if (best >= 0 && best_runs * 3 > rest * 2) best = -1;
        }
        if (best >= 0) g_sort = best;
        // Too few cars to tell the sort by (a championship's race picker can have two or three): they're grouped by
        // the sort found last, or by manufacturer, so the page's button still gets its own group and the tabs show.
        if (best < 0 && rest >= 1 && rest < 4) best = g_sort >= 0 ? g_sort : 0;
    }
    if (best >= 0) best_runs = runs_of(best);
    if (best < 0 && rest >= 4 && g_on_unsorted) g_on_unsorted();   // the page sorts them; the groups come next time
    // Still no key: the buy button and the current car keep their groups, and the rest is one.
    const bool one_rest = best < 0 && rest >= 1 && head > 0;
    if ((best < 0 && !one_rest) || rest < 1) {
        if (g_log) g_log("%d cars, no grouping in this order", n);
        return;   // continuous, as the game lays it out
    }
    if (one_rest) best_runs = 1;

    g_slot.resize(static_cast<size_t>(n));
    std::vector<char> group_start;   // per column: a group starts in it
    int s = 0;
    for (int i = 0; i < n; ++i) {
        const bool starts = i == 0 || (i == specials && specials > 0) || (i == cur && cur > specials) ||
                            (i == head && head > cur) ||
                            (i > head && !one_rest && cars[static_cast<size_t>(i)].*keys[best] != cars[static_cast<size_t>(i - 1)].*keys[best]);
        if (starts && s % g_rows) s += g_rows - s % g_rows;
        if (starts) {
            const Car& c = cars[static_cast<size_t>(i)];
            static const wchar_t* const kClass[] = {L"D", L"C", L"B", L"A", L"S1", L"S2", L"X"};
            std::wstring name;
            int kind = kGroupCars;
            if (i < specials && c.all_cars) name = text(kTextAllCars);   // the paint shop's: not "Buy car"
            else if (i < specials) name = text(kTextBuyCar), kind = kGroupBuy;
            else if (i < cur) name = text(kTextCurrentCar), kind = kGroupCurrent;
            else if (i < head) name = text(kTextRecommended), kind = kGroupRecommended;
            else if (one_rest) name = text(kTextOtherCars);
            else if (best == 0) name = c.make_name;
            else if (best == 1) name = c.cls >= 0 && c.cls < 7 ? kClass[c.cls] : L"?";
            else if (best == 2) name = decade_text(c.decade * 10);
            else if (best == 4) name = c.band == 0 ? text(kTextUnder10K) : kBandName[c.band];
            else name = c.bucket_name;
            g_groups.push_back({i, name, kind});
        }
        if (s % g_rows == 0) group_start.push_back(starts ? 1 : 0);
        g_slot[static_cast<size_t>(i)] = s++;
    }
    g_total_slots = s;
    g_tight.assign(group_start.size(), 0);
    for (size_t c = 1; c < group_start.size(); ++c) g_tight[c] = g_tight[c - 1] + (group_start[c] ? 0 : 1);
    g_item_at_slot.assign(static_cast<size_t>(s), -1);
    for (int i = 0; i < n; ++i) g_item_at_slot[static_cast<size_t>(g_slot[static_cast<size_t>(i)])] = i;
    g_active = true;
    if (g_on_built) g_on_built();
    if (g_log) g_log("%d cars in %d groups by %s (%d buy, current or recommended first), %d columns", n, best_runs,
                     one_rest ? "none" : names[best], head, (s + g_rows - 1) / g_rows);
}

// Rows: as GetChildRect works them out, the arranged height over the child height (the panel's viewport height
// until it has been arranged).
int rows_for(void* panel, float height) {
    __try {
        const float ch = reinterpret_cast<FloatFn>(g_base + 0x1432BE0)(panel);   // ChildHeight
        if (ch > 0 && height >= ch) return std::max(1, static_cast<int>(height / ch));
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return g_rows;
}

void ensure_layout(void* panel) {
    if (!g_dirty) return;
    if (g_arranged_height <= 0) g_rows = rows_for(panel, *reinterpret_cast<float*>(static_cast<char*>(panel) + 0x270));
    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    build_layout();
    QueryPerformanceCounter(&t1);
    const double ms = 1000.0 * static_cast<double>(t1.QuadPart - t0.QuadPart) / static_cast<double>(f.QuadPart);
    if (ms > 2.0 && g_log) g_log("working out the groups took %.0f ms", ms);
}

int slot_of(int index) {
    if (!g_active || index < 0 || index >= static_cast<int>(g_slot.size())) return index;
    return g_slot[static_cast<size_t>(index)];
}

// ---- The hooks --------------------------------------------------------------------------------------------
float g_last_off = -1.0f;
void (*g_on_scrolled)() = nullptr;
void check_scrolled(void* panel) {
    const float off = *reinterpret_cast<float*>(static_cast<char*>(panel) + 0x274);
    if (off != g_last_off) {
        g_last_off = off;
        if (g_on_scrolled) g_on_scrolled();   // which tiles are cut by the edge has changed
    }
}

float* rect_detour(void* panel, float* out, int index, float* final_size) {
    if (is_our_panel(panel)) {
        check_scrolled(panel);
        if (final_size && final_size[1] > 0 && final_size[1] != g_arranged_height) {
            g_arranged_height = final_size[1];
            const int rows   = rows_for(panel, g_arranged_height);
            if (rows != g_rows) {
                g_rows  = rows;
                g_dirty = true;
                build_layout();   // the extent catches up at the next measure
            }
        }
        if (g_active) {
            const int slot = slot_of(index);
            float* r       = o_rect(panel, out, slot, final_size);
            const int col  = slot / g_rows;
            if (r && !g_tight.empty()) r[0] = col_x(col, r[2]);   // x, from the child width the panel used (r[2])
            return r;
        }
    }
    return o_rect(panel, out, index, final_size);
}

float* extent_detour(void* panel, float* out, float* available, int count) {
    if (is_our_panel(panel)) {
        if (count != g_count) g_dirty = true;
        ensure_layout(panel);
        if (g_active && count == g_count) {
            float* r = o_extent(panel, out, available, g_total_slots);
            const int cols = (g_total_slots + g_rows - 1) / g_rows;
            if (r && cols > 0 && !g_tight.empty()) r[0] -= static_cast<float>(g_tight.back()) * kTightenBy;   // ends at the last column
            if (r) r[0] += kEndRoom;   // room for the selected last tile, which is drawn a little bigger
            (void)cols;
            return r;
        }
    }
    return o_extent(panel, out, available, count);
}

// The items whose slots the viewport shows (whole columns). False if unknown.
bool on_screen_items(void* panel, int* first, int* last) {
    if (!g_active || g_slot.empty()) return false;
    float off = 0, vw = 0, cw = 1;
    __try {
        off = *reinterpret_cast<float*>(static_cast<char*>(panel) + 0x274);
        vw  = *reinterpret_cast<float*>(static_cast<char*>(panel) + 0x26C);
        cw  = reinterpret_cast<FloatFn>(g_base + 0x1432C70)(panel);   // ChildWidth
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (cw <= 0) return false;
    const int first_slot = std::max(0, col_at(off, cw)) * g_rows;
    const int last_slot  = (col_at(off + vw - 1.0f, cw) + 1) * g_rows - 1;
    const auto lo = std::lower_bound(g_slot.begin(), g_slot.end(), first_slot);
    const auto hi = std::upper_bound(g_slot.begin(), g_slot.end(), last_slot);
    const int n   = static_cast<int>(g_slot.size());
    *first        = std::min(static_cast<int>(lo - g_slot.begin()), n - 1);
    *last         = std::max(*first, static_cast<int>(hi - g_slot.begin()) - 1);
    return true;
}

// Making a tile costs the game 10-15 ms, so every tile is made ahead, one per frame while the menu is idle
// (layout_tick asks for the next pass), outwards from the screen, and kept: scrolling (the D-pad held, LB/RB) then
// finds its tiles made and never stops to make a column (2-3 frames lost mid-slide). g_lo..g_hi is the range the
// panel has; only what's on screen is ever made at once. kAheadColumns: how far it goes (all of them).
constexpr int kAheadColumns = 100000;
int g_lo = -1, g_hi = -1;
bool g_more = false;
void* g_panel = nullptr;
void (*g_poke)() = nullptr;   // asks for a layout_tick on the UI thread's next frame

int g_focus = -1;   // the selected car (gridcarmenu.cpp tells): its column is made first

// The items in the column of item `index` (items are in slot order, so they're next to each other).
void column_items(int index, int* first, int* last) {
    const int col = g_slot[static_cast<size_t>(index)] / g_rows;
    int a = index, b = index;
    while (a > 0 && g_slot[static_cast<size_t>(a - 1)] / g_rows == col) --a;
    while (b + 1 < static_cast<int>(g_slot.size()) && g_slot[static_cast<size_t>(b + 1)] / g_rows == col) ++b;
    *first = a, *last = b;
}

bool realized_range(void* panel, int* first, int* last) {
    int vlo, vhi;
    if (!on_screen_items(panel, &vlo, &vhi)) return false;
    const int n     = static_cast<int>(g_slot.size());
    const int ahead = kAheadColumns * g_rows;
    const int tlo = std::max(0, vlo - ahead), thi = std::min(n - 1, vhi + ahead);
    // The selected car's column (or the first on screen) at once: it takes the focus. Then one tile a frame: first
    // the rest of the screen, then ahead. After a jump (LB/RB held down) the screen fills over a few frames instead of
    // every tile being made in one.
    const int anchor = (g_focus >= vlo && g_focus <= vhi) ? g_focus : vlo;
    int clo, chi;
    column_items(anchor, &clo, &chi);
    int lo, hi;
    if (g_lo < 0 || g_hi < vlo - 1 || g_lo > vhi + 1) {
        lo = clo, hi = chi;   // a jump past what's made
    } else {
        lo = std::min(std::max(tlo, g_lo), clo);
        hi = std::max(std::min(thi, g_hi), chi);
    }
    if (hi < vhi) ++hi;
    else if (lo > vlo) --lo;
    else if (hi < thi && (lo <= tlo || hi - vhi <= vlo - lo)) ++hi;   // ahead, on the side that has fewer
    else if (lo > tlo) --lo;
    g_more = lo > tlo || hi < thi;
    g_lo = lo, g_hi = hi;
    *first = lo, *last = hi;
    return true;
}

void range_detour(void* panel, int* first, int* last) {
    o_range(panel, first, last);
    if (is_our_panel(panel) && realized_range(panel, first, last)) {
        g_panel = panel;
        check_scrolled(panel);
        if (g_more && g_poke) g_poke();
    }
}

// game+0x140E7C0: the range CleanUpItems (game+0x1409A00) keeps, worked out in item indexes around the focused
// one. In the grouped layout that drops tiles still on screen, which the next measure makes again: the same
// range as the realized one instead.
void keep_detour(void* panel, int* first, int* last) {
    o_keep(panel, first, last);
    if (is_our_panel(panel) && g_active && g_lo >= 0) *first = g_lo, *last = g_hi;
}


// ---- The grid on the game's VirtualizingScrollPanel (its carousel's panel, with its smooth slide) ----------------
// The panel lays its items out in one row: each at (index - FocusItemIndex) x ItemWidth (its arrange, game+0x1407720),
// the realized ones those around its scroll position (game+0x142CB60: +0x1F0 first, +0x1F4 last, from the position
// +0x218, the slot count +0x1F8, the extent +0x208 and the viewport +0x210), its extent count x ItemWidth
// (game+0x1408CD0), and it slides (an animation of its RenderTransform.X) to the selected item's position
// (game+0x140A0B0(panel, index)). For the grid, all of that goes by columns: a column is GridCarMenu's (the groups'
// layout, g_slot), and each car is placed in its row. Its owner (the list) is at +0x220.
constexpr float kSpW = 305.0f, kSpH = 232.0f;   // the XAML's ItemWidth and ItemHeight
bool g_placeholders = false;   // the "Placeholders" setting: the empty cells' frosted tiles
bool sp_ours(void* panel) {
    return panel && g_grid && *reinterpret_cast<void**>(static_cast<char*>(panel) + 0x220) == g_grid;
}
void sp_layout() {
    if (!g_dirty) return;
    g_rows = 3;
    g_arranged_height = 1;   // (rows_for is the tile panel's)
    build_layout();
}
int sp_cols(int count) { return g_active && g_rows > 0 ? (g_total_slots + g_rows - 1) / g_rows : count; }
int sp_col(int item) {
    if (item < 0) return item;
    return g_active && item < static_cast<int>(g_slot.size()) ? g_slot[static_cast<size_t>(item)] / g_rows : item;
}
int sp_row(int item) {
    return g_active && item >= 0 && item < static_cast<int>(g_slot.size()) ? g_slot[static_cast<size_t>(item)] % g_rows : 0;
}
int sp_first_of(int col) {   // the first car in a column (or the next column that has one)
    if (!g_active) return col;
    for (int t = col * g_rows; t < g_total_slots; ++t)
        if (g_item_at_slot[static_cast<size_t>(t)] >= 0) return g_item_at_slot[static_cast<size_t>(t)];
    return static_cast<int>(g_slot.size()) - 1;
}
int sp_last_of(int col) {    // the last car in a column (or the one before that has one)
    if (!g_active) return col;
    for (int t = std::min(g_total_slots - 1, col * g_rows + g_rows - 1); t >= 0; --t)
        if (g_item_at_slot[static_cast<size_t>(t)] >= 0) return g_item_at_slot[static_cast<size_t>(t)];
    return 0;
}

using SpExtentFn  = float (*)(void* panel, float* size, int count);
using SpRangeFn   = void (*)(void* panel);
using SpPosFn     = float (*)(void* panel, int index);
using SpArrangeFn = float* (*)(void* panel, float* out, float* size);
SpExtentFn o_sp_extent   = nullptr;
SpRangeFn o_sp_range     = nullptr;
SpPosFn o_sp_pos         = nullptr;
constexpr float kSpViewW = 1396.0f;
SpArrangeFn o_sp_arrange = nullptr;

bool sp_plain(void* panel);
int sp_plain_cols(void* panel);
float sp_prop(void* panel, const char* name);
constexpr float kPlainTallH = 348.0f;   // a two-row plain grid's row height (the photos: larger tiles)
int sp_plain_rows(void* panel);       // a plain grid's rows (below)
float sp_extent(void* panel, float* size, int count) {
    if (sp_plain(panel)) count = sp_plain_cols(panel);
    else if (sp_ours(panel)) {
        sp_layout();
        count = sp_cols(count);
    }
    return o_sp_extent(panel, size, count);
}

int sp_plain_count(void* panel);
extern std::unordered_map<void*, void*> g_plain_panel;
void sp_range(void* panel) {
    o_sp_range(panel);
    if (sp_plain(panel)) {
        char* p         = static_cast<char*>(panel);
        const float w   = sp_prop(panel, "ItemWidth");
        const float pos = *reinterpret_cast<float*>(p + 0x218);
        const int slots = *reinterpret_cast<int*>(p + 0x1F8);
        const float vw  = *reinterpret_cast<float*>(p + 0x210);
        const int n     = sp_plain_count(panel);
        if (g_plain_panel.size() > 64) g_plain_panel.clear();
        g_plain_panel[*reinterpret_cast<void**>(p + 0x220)] = panel;
        if (w <= 0 || n <= 0) return;
        const int rows = sp_plain_rows(panel);
        const int c0 = std::max(0, static_cast<int>((pos - static_cast<float>(slots) * w) / w));
        const int c1 = static_cast<int>((pos + vw + static_cast<float>(slots) * w) / w);
        *reinterpret_cast<int*>(p + 0x1F0) = std::min(n - 1, c0 * rows);
        *reinterpret_cast<int*>(p + 0x1F4) = std::min(n - 1, c1 * rows + rows - 1);
        return;
    }
    if (!sp_ours(panel) || !g_active) return;
    char* p         = static_cast<char*>(panel);
    // As the page opens, the panel scrolls to the selected car without asking sp_pos: with too few columns to fill the
    // grid (a race's car picker), that left the buy button's column under the info panel and the right edge empty.
    // The same limits as sp_pos: no further than the last column's right edge at the grid's, nor before the first.
    {
        const float lo  = o_sp_pos(panel, 0);
        const float end = o_sp_pos(panel, sp_cols(0)) - tighten(sp_cols(0)) - kSpViewW;
        const float top = std::max(lo, end);
        float& at       = *reinterpret_cast<float*>(p + 0x218);
        if (at > top + 0.5f) at = top;
    }
    const float pos = *reinterpret_cast<float*>(p + 0x218);
    const int slots = *reinterpret_cast<int*>(p + 0x1F8);
    const float ext = *reinterpret_cast<float*>(p + 0x208), vw = *reinterpret_cast<float*>(p + 0x210);
    const float a = std::max(0.0f, pos - static_cast<float>(slots) * kSpW);
    const float b = std::min(ext, pos + vw + static_cast<float>(slots) * kSpW);
    const int cols = sp_cols(0);
    const int c0 = std::min(cols - 1, static_cast<int>(a / kSpW));
    const int c1 = std::min(cols - 1, static_cast<int>(b / kSpW));
    *reinterpret_cast<int*>(p + 0x1F0) = sp_first_of(std::max(0, c0));
    *reinterpret_cast<int*>(p + 0x1F4) = sp_last_of(std::max(0, c1));
}

// The grid's panel by its item size (the XAML's 305 x 232: no panel of the game's has it).
float sp_prop(void* panel, const char* name) {
    void* b = get_property(panel, name);
    const float v = b ? *reinterpret_cast<float*>(static_cast<char*>(b) + 0x28) : 0.0f;
    release(b);
    return v;
}
bool sp_grid_size(void* panel) {
    __try {
        return sp_prop(panel, "ItemWidth") == kSpW && sp_prop(panel, "ItemHeight") == kSpH;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}


// ---- Plain grids: other lists on the game's carousel panel (Recommended Designs, the photo gallery) ----------------
// GridCarMenu's pages for them give an ItemsSelector the car grid's row height (232; columns their own width, 298 for
// tiles 9 px apart): three rows, item n in
// column n / 3, row n % 3 (or two rows of 348: the photos' larger tiles), in the list's own order (the panel keeps its tiles in that order).
std::unordered_map<void*, bool> g_plain_seen;   // panels asked about: a plain grid or not
bool sp_plain(void* panel) {
    if (!panel) return false;
    auto it = g_plain_seen.find(panel);
    if (it != g_plain_seen.end()) return it->second;
    bool yes = false;
    __try {
        // the car tiles' cell (305 x 232) in an ItemsSelector (the car grid's list is a CommonListBox)
        void* owner = *reinterpret_cast<void**>(static_cast<char*>(panel) + 0x220);
        const float h = owner ? sp_prop(panel, "ItemHeight") : 0.0f;
        yes = owner && (h == kSpH || h == kPlainTallH) && class_name(owner) == "ItemsSelector";
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        yes = false;
    }
    // a "no" is kept only for a list that isn't an ItemsSelector (asked before its style is applied, an ItemsSelector's
    // panel has the default item size yet)
    if (g_plain_seen.size() > 256) g_plain_seen.clear();
    if (yes) g_plain_seen[panel] = true;
    else {
        __try {
            void* owner = *reinterpret_cast<void**>(static_cast<char*>(panel) + 0x220);
            if (owner && class_name(owner) != "ItemsSelector") g_plain_seen[panel] = false;   // that won't change
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    return yes;
}
void* sp_items(void* panel) {   // the list's ItemCollection
    void* owner = *reinterpret_cast<void**>(static_cast<char*>(panel) + 0x220);
    return owner ? items_of(owner) : nullptr;
}
int sp_plain_count(void* panel) {
    void* items = sp_items(panel);
    return items ? item_count(items) : 0;
}
std::unordered_map<void*, void*> g_plain_panel;   // a plain grid's list -> its panel
// three rows of the car tiles' height, or two of the taller ones
int sp_plain_rows(void* panel) { return sp_prop(panel, "ItemHeight") == kPlainTallH ? 2 : 3; }
int sp_plain_cols(void* panel) {
    const int rows = sp_plain_rows(panel);
    return (sp_plain_count(panel) + rows - 1) / rows;
}

using SpSlotsFn = int (*)(void* panel);
SpSlotsFn o_sp_slots = nullptr;
int sp_slots(void* panel) {
    const int n = o_sp_slots(panel);
    // (asked as the page loads, before GridCarMenu knows the grid: told by the grid's own item size)
    // The panel makes this many tiles in all, cars too: three rows of the columns kept, and the empty cells' tiles (with
    // the placeholders off, those go unused, off screen).
    return sp_grid_size(panel) || sp_plain(panel) ? n * 8 + 36 : n;
}

// The grid's width (the list's Width in lists.xamlpart): it scrolls no further than its last column's right edge there.
float sp_pos(void* panel, int index) {
    if (sp_plain(panel)) {   // its column, no further than the last column's right edge at the list's
        const float vw  = *reinterpret_cast<float*>(static_cast<char*>(panel) + 0x210);
        const float to  = o_sp_pos(panel, index / sp_plain_rows(panel));
        const float lo  = o_sp_pos(panel, 0);
        const float end = o_sp_pos(panel, sp_plain_cols(panel)) - vw;
        return std::max(lo, std::min(to, end));
    }
    // As the page opens, the panel asks for the selected car's place before its first measure (where the groups are
    // worked out): it slid to the plain answer and stayed there. The groups first, then the answer.
    if (sp_ours(panel)) sp_layout();
    if (!sp_ours(panel) || !g_active) return o_sp_pos(panel, index);
    // (columns of one group closer together: tighten)
    const float to  = o_sp_pos(panel, sp_col(index)) - tighten(sp_col(index));
    const float lo  = o_sp_pos(panel, 0);
    // the last column's right edge at the grid's (the placeholder column after it shows in the part past the edge)
    const float end = o_sp_pos(panel, sp_cols(0)) - tighten(sp_cols(0)) - kSpViewW;
    return std::max(lo, std::min(to, end));
}

// The column at the list's right edge where the panel is scrolled to now (its position +0x218 and viewport +0x210, in
// px: column c starts at c * w), for the empty tiles to reach it when the items don't.
int sp_right_col(void* panel, float w) {
    const char* p   = static_cast<const char*>(panel);
    const float pos = *reinterpret_cast<const float*>(p + 0x218), vw = *reinterpret_cast<const float*>(p + 0x210);
    return w > 0 && vw > 0 ? static_cast<int>(std::ceil((std::max(0.0f, pos) + vw) / w)) - 1 : 0;
}

float* sp_arrange_ours(void* panel, float* out, float* size) {
    char* p     = static_cast<char*>(panel);
    char* items = static_cast<char*>(reinterpret_cast<void* (*)(void*)>(g_base + 0x14A8E60)(panel));
    const int n = (*reinterpret_cast<int (***)(void*)>(items + 0x30))[9](items + 0x30);
    void** kids = *reinterpret_cast<void***>(items + 0x70);
    const int focus = *reinterpret_cast<int*>(p + 0x21C);
    // Each car's place from its own record (the children aren't in the items' order): its DataContext, found among
    // the records the layout was built for. Anything else (the panel's empty end slots) goes left of the first column.
    if (g_rec_index.empty()) {
        g_rec_index.clear();
        for (size_t k = 0; k < g_recs.size(); ++k) g_rec_index[g_recs[k]] = static_cast<int>(k);
    }
    // The empty cells around the screen (the panel's empty tiles fill them): the columns realized, and those either side.
    const int cols = sp_cols(0);
    // on screen: from the focus slot's column (the selected car's, less FocusItemIndex) to the right edge, and one more
    // coming in; left of it is the info panel
    const int sel  = g_focus >= 0 ? g_focus : std::max(0, *reinterpret_cast<int*>(p + 0x1F0));
    // the first column shown (the scroll stops at the end: sp_pos), less the ones under the info panel and sliding in
    const int c0   = std::min(sp_col(sel), sp_cols(0) - static_cast<int>(kSpViewW / kSpW) - 1) - focus - 3;
    const int c1   = sp_col(sel) + 8;
    std::vector<std::pair<int, int>> holes;
    // one column after the last, or to the grid's right edge when the cars don't reach it; none if off
    const int last_hole = std::max({cols, static_cast<int>(std::ceil(kSpViewW / kSpW)) - 1, sp_right_col(panel, kSpW)});
    for (int c = c0; c <= std::min(c1, g_placeholders ? last_hole : -1000); ++c)
        for (int r = 0; r < g_rows; ++r) {
            const int t = c * g_rows + r;
            if (c < 0 || c >= cols || t >= g_total_slots || g_item_at_slot[static_cast<size_t>(t)] < 0) holes.emplace_back(c, r);
        }
    // the empty tiles go to the cells on screen first (there may be fewer tiles than cells: the ones left of the screen
    // took them, and the right edge stayed empty)
    {
        const float at = *reinterpret_cast<float*>(p + 0x218);
        const int first = static_cast<int>(std::floor(std::max(0.0f, at) / kSpW)) - 1, last = sp_right_col(panel, kSpW);
        std::stable_partition(holes.begin(), holes.end(), [&](const std::pair<int, int>& h) { return h.first >= first && h.first <= last; });
    }
    float rect[4] = {0, 0, kSpW, kSpH};
    size_t empty  = 0;
    for (int i = 0; i < n; ++i) {
        void* child = kids[i];
        void* rec   = get_property(child, "DataContext");
        auto it     = rec ? g_rec_index.find(rec) : g_rec_index.end();
        release(rec);
        if (it != g_rec_index.end()) {
            rect[0] = col_x(sp_col(it->second), kSpW) - static_cast<float>(focus) * kSpW;
            rect[1] = static_cast<float>(sp_row(it->second)) * kSpH;
        } else if (empty < holes.size()) {
            rect[0] = col_x(holes[empty].first, kSpW) - static_cast<float>(focus) * kSpW;
            rect[1] = static_cast<float>(holes[empty].second) * kSpH;
            ++empty;
        } else {
            float none[4] = {-100000.0f, 0, kSpW, kSpH};   // more empty tiles than empty cells: far off screen
            reinterpret_cast<void (*)(void*, float*)>(g_base + 0x152FE90)(child, none);
            continue;
        }
        reinterpret_cast<void (*)(void*, float*)>(g_base + 0x152FE90)(child, rect);
        rect[2] = kSpW, rect[3] = kSpH;
    }
    out[0] = size[0], out[1] = size[1];
    return out;
}
// A plain grid's tiles: each item in its column and row; the empty tiles in the cells after the last item (with the
// placeholders on: and the column after) and in the column before the first.
void sp_arrange_plain(void* panel) {
    char* p     = static_cast<char*>(panel);
    char* items = static_cast<char*>(reinterpret_cast<void* (*)(void*)>(g_base + 0x14A8E60)(panel));
    const int n = (*reinterpret_cast<int (***)(void*)>(items + 0x30))[9](items + 0x30);
    void** kids = *reinterpret_cast<void***>(items + 0x70);
    const int focus = *reinterpret_cast<int*>(p + 0x21C);
    const float w = sp_prop(panel, "ItemWidth"), h = sp_prop(panel, "ItemHeight");
    const int rows = sp_plain_rows(panel);
    const int count = sp_plain_count(panel), cols = sp_plain_cols(panel);
    std::vector<std::pair<int, int>> holes;
    if (g_placeholders) {
        const int c0 = *reinterpret_cast<int*>(p + 0x1F0) / rows - 4;
        // to the column after the last, or to the list's right edge when the items don't reach it (none at all: the
        // whole grid empty tiles)
        const int last = std::max(cols, sp_right_col(panel, w));
        for (int c = c0; c <= last; ++c)
            for (int r = 0; r < rows; ++r)
                if (c < 0 || c * rows + r >= count) holes.emplace_back(c, r);
    }
    size_t empty       = 0;
    const int first    = *reinterpret_cast<int*>(p + 0x1F0);
    int next_item      = 0;
    for (int i = 0; i < n; ++i) {
        void* child = kids[i];
        void* data  = get_property(child, "DataContext");
        // the panel keeps its tiles in item order from the first realized one; its empty slots have no item (a weak reference)
        const int k = data && class_name(data) != "WeakReferenceObject@AVUI" ? first + next_item++ : -1;
        release(data);
        float rect[4] = {-100000.0f, 0, w, h};
        if (k >= 0) {
            rect[0] = static_cast<float>(k / rows - focus) * w;
            rect[1] = static_cast<float>(k % rows) * h;
        } else if (empty < holes.size()) {
            rect[0] = static_cast<float>(holes[empty].first - focus) * w;
            rect[1] = static_cast<float>(holes[empty].second) * h;
            ++empty;
        }
        reinterpret_cast<void (*)(void*, float*)>(g_base + 0x152FE90)(child, rect);
    }
}

bool sp_arrange_safe(void* panel, float* out, float* size) {
    __try {
        if (sp_plain(panel)) {
            sp_arrange_plain(panel);
            out[0] = size[0], out[1] = size[1];
        } else {
            sp_arrange_ours(panel, out, size);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
float* sp_arrange(void* panel, float* out, float* size) {
    if (((sp_ours(panel) && g_active) || sp_plain(panel)) && sp_arrange_safe(panel, out, size)) return out;
    return o_sp_arrange(panel, out, size);
}

} // namespace

// The D-pad in a plain grid: its page gets navigation commands (0x17 left, 0x18 up, 0x19 right, 0x1A down) that the
// carousel would take as one item either way. Up / down go a row in the column, left / right a column. True if `list`
// is a plain grid's list (handled, whether it moved or not).
bool layout_plain_nav(void* list, int id, bool pressed) {
    __try {
        auto pit = g_plain_panel.find(list);   // the list's panel (sp_range notes it)
        if (pit == g_plain_panel.end() || !sp_plain(pit->second)) return false;
        if (!pressed) return true;   // its release: the press moved it
        void* panel = pit->second;
        const int n = sp_plain_count(panel);
        void* v     = nullptr;
        reinterpret_cast<void** (*)(void*, void**, void*)>(g_base + 0x15E0F10)(list, &v, *reinterpret_cast<void**>(g_base + 0x36D1DD8));
        const int i = v ? *reinterpret_cast<int*>(static_cast<char*>(v) + 0x28) : -1;
        release(v);
        if (i < 0 || i >= n) return true;
        const int rows = sp_plain_rows(panel);
        int t = i;
        if (id == 0x18 && i % rows) t = i - 1;
        if (id == 0x1A && i % rows != rows - 1 && i + 1 < n) t = i + 1;
        if (id == 0x17 && i >= rows) t = i - rows;
        if (id == 0x19 && (i / rows + 1) * rows < n) t = std::min(n - 1, i + rows);
        if (t != i) {
            void* boxed = nullptr;
            reinterpret_cast<void** (*)(void**, const int*)>(g_base + 0x336A10)(&boxed, &t);
            if (boxed) {
                reinterpret_cast<void (*)(void*, void*, void*)>(g_base + 0x15F8A70)(list, *reinterpret_cast<void**>(g_base + 0x36D1DD8), boxed);
                reinterpret_cast<void (*)(void*, int)>(g_base + 0x140CAF0)(list, t);
                release(boxed);
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool layout_install(const FH2ModApi* api, FH2Mod* mod, char* base, void (*log)(const char*, ...)) {
    g_log = log;
    FH2Hook* a = api->hook_function(mod, "VirtualizingTilePanel::GetChildRect", base + 0x140E930, reinterpret_cast<void*>(&rect_detour),
                                    reinterpret_cast<void**>(&o_rect));
    FH2Hook* b = api->hook_function(mod, "VirtualizingTilePanel::CalculateExtent", base + 0x1408DF0,
                                    reinterpret_cast<void*>(&extent_detour), reinterpret_cast<void**>(&o_extent));
    FH2Hook* c = api->hook_function(mod, "VirtualizingTilePanel::GetVisibleRange", base + 0x14107E0,
                                    reinterpret_cast<void*>(&range_detour), reinterpret_cast<void**>(&o_range));
    FH2Hook* d = api->hook_function(mod, "VirtualizingTilePanel::GetCleanupRange", base + 0x140E7C0,
                                    reinterpret_cast<void*>(&keep_detour), reinterpret_cast<void**>(&o_keep));
    FH2Hook* e = api->hook_function(mod, "VirtualizingScrollPanel: extent (the grid's columns)", base + 0x1408CD0,
                                    reinterpret_cast<void*>(&sp_extent), reinterpret_cast<void**>(&o_sp_extent));
    FH2Hook* f = api->hook_function(mod, "VirtualizingScrollPanel: realized range (the grid's columns)", base + 0x142CB60,
                                    reinterpret_cast<void*>(&sp_range), reinterpret_cast<void**>(&o_sp_range));
    FH2Hook* g = api->hook_function(mod, "VirtualizingScrollPanel: an item's place (its column)", base + 0x140A0B0,
                                    reinterpret_cast<void*>(&sp_pos), reinterpret_cast<void**>(&o_sp_pos));
    FH2Hook* h = api->hook_function(mod, "VirtualizingScrollPanel: arrange (the grid's rows)", base + 0x1407720,
                                    reinterpret_cast<void*>(&sp_arrange), reinterpret_cast<void**>(&o_sp_arrange));
    FH2Hook* k = api->hook_function(mod, "VirtualizingScrollPanel: slots (an empty tile for each cell)", base + 0x14090D0,
                                    reinterpret_cast<void*>(&sp_slots), reinterpret_cast<void**>(&o_sp_slots));
    if (!(e && f && g && h && k) && log) log("couldn't hook the scroll panel; the grid is one row");
    if (a && b && c && d) return true;
    if (log) log("couldn't hook the grid's panel; cars are laid out without groups");
    return false;
}

void layout_tick() {
    // game+0x154DF60 UIElement::InvalidateMeasure (flag 4 at +0x128, the measure queue): the panel's next measure, where
    // its tiles are made, makes the next one. (InvalidateArrange, game+0x15356A0, only lays out the ones it has.)
    if (!g_more || !g_panel) return;
    g_more = false;
    __try {
        reinterpret_cast<void (*)(void*)>(g_base + 0x154DF60)(g_panel);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

void layout_set_poke(void (*poke)()) { g_poke = poke; }
void layout_set_focus(int index) { g_focus = index; }
void layout_set_on_built(void (*fn)()) { g_on_built = fn; }
void layout_set_on_unsorted(void (*fn)()) { g_on_unsorted = fn; }
void layout_set_page_sort(int (*fn)()) { g_page_sort = fn; }


// ---- Scrolling ----------------------------------------------------------------------------------------------
// GridCarMenu's scrolls (the D-pad's reveal, LB/RB's group to the left edge) set the offset at once, so the game finds
// the tile it then focuses in view.
float shown_offset() { return *reinterpret_cast<float*>(static_cast<char*>(g_panel) + 0x274); }
// The panel's IScrollInfo (at +0x1F0), slot 23: SetHorizontalOffset(iface, float), which clamps it to the extent.
void set_offset(float x) {
    char* iface = static_cast<char*>(g_panel) + 0x1F0;
    using SetFn = void (*)(void*, float);
    (*reinterpret_cast<SetFn**>(iface))[23](iface, x);
}
float max_offset() {
    const float ext = *reinterpret_cast<float*>(static_cast<char*>(g_panel) + 0x264);
    const float vw  = *reinterpret_cast<float*>(static_cast<char*>(g_panel) + 0x26C);
    return ext > vw ? ext - vw : 0.0f;
}
void go_to(float x) { set_offset(std::max(0.0f, std::min(x, max_offset()))); }

// The width of the four whole columns the grid shows (of its 1396 px): the D-pad keeps the selected car in them, so
// the half column at the right edge is always the next one.
constexpr float kClearWidth = 1235.0f;

bool layout_reveal(int index) {
    if (!g_active || !g_panel || index < 0 || index >= static_cast<int>(g_slot.size()) || g_tight.empty()) return false;
    __try {
        const float cw  = reinterpret_cast<FloatFn>(g_base + 0x1432C70)(g_panel);   // ChildWidth
        const float off = shown_offset();
        if (cw <= 0) return false;
        const int col = g_slot[static_cast<size_t>(index)] / g_rows;
        const float x = col_x(col, cw);
        float to      = off;
        if (x < off - 0.5f) {
            to = x;   // left: its column becomes the first one
        } else if (x + cw > off + kClearWidth + 0.5f) {
            // right: the first column whose start leaves this one inside the clear area
            const int cols = static_cast<int>(g_tight.size());
            int c          = 0;
            while (c < cols && col_x(c, cw) < x + cw - kClearWidth - 0.5f) ++c;
            to = col_x(c, cw);
        } else {
            return false;
        }
        go_to(to);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool layout_scroll_to_column_of(int index) {
    if (!g_active || !g_panel || index < 0 || index >= static_cast<int>(g_slot.size())) return false;
    __try {
        const float cw = reinterpret_cast<FloatFn>(g_base + 0x1432C70)(g_panel);   // ChildWidth
        if (cw <= 0) return false;
        const int col = g_slot[static_cast<size_t>(index)] / g_rows;
        go_to(col_x(col, cw));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void layout_set_grid(void* grid) {
    g_lo = g_hi = -1;
    g_focus = -1;
    g_more = false;
    g_panel = nullptr;
    g_cache.clear();
    g_recs.clear(), g_rec_index.clear();
    g_last_off = -1.0f;
    g_grid   = grid;
    g_arranged_height = 0;
    g_dirty  = true;
    g_count  = -1;
    g_active = false;
}

void layout_invalidate() { g_dirty = true; }

bool layout_active() { return g_active; }

int layout_group_count() { return g_active ? static_cast<int>(g_groups.size()) : 0; }

int layout_group_of(int index) {
    if (!g_active || g_groups.empty() || index < 0) return -1;
    int lo = 0, hi = static_cast<int>(g_groups.size()) - 1;
    while (lo < hi) {
        const int mid = (lo + hi + 1) / 2;
        if (g_groups[static_cast<size_t>(mid)].first <= index) lo = mid; else hi = mid - 1;
    }
    return lo;
}

std::wstring layout_group_name(int group) {
    if (!g_active || group < 0 || group >= static_cast<int>(g_groups.size())) return L"";
    return g_groups[static_cast<size_t>(group)].name;
}

int layout_group_first(int group) {
    if (!g_active || group < 0 || group >= static_cast<int>(g_groups.size())) return -1;
    return g_groups[static_cast<size_t>(group)].first;
}

int layout_group_kind(int group) {
    if (!g_active || group < 0 || group >= static_cast<int>(g_groups.size())) return kGroupCars;
    return g_groups[static_cast<size_t>(group)].kind;
}

int layout_neighbour(int index, int dcol, int drow) {
    if (!g_active || index < 0 || index >= static_cast<int>(g_slot.size())) return -1;
    const int s   = g_slot[static_cast<size_t>(index)];
    const int row = s % g_rows, col = s / g_rows;
    const int cols = (g_total_slots + g_rows - 1) / g_rows;
    if (drow) {
        const int r = row + drow;
        if (r < 0 || r >= g_rows) return -1;
        const int t = col * g_rows + r;
        return t < g_total_slots ? g_item_at_slot[static_cast<size_t>(t)] : -1;
    }
    // Sideways: the same row in the next column that has a car there, or the column's last car above it.
    for (int c = col + dcol; c >= 0 && c < cols; c += dcol) {
        for (int r = row; r >= 0; --r) {
            const int t = c * g_rows + r;
            if (t < g_total_slots && g_item_at_slot[static_cast<size_t>(t)] >= 0) return g_item_at_slot[static_cast<size_t>(t)];
        }
    }
    return -1;
}

void layout_set_placeholders(bool on) { g_placeholders = on; }

} // namespace gcm
