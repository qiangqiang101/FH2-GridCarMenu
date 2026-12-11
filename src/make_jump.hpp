// Jump to manufacturer: View (Tab on a keyboard) on a car page opens a pop-up of the page's groups (the tabs), and Y
// (Tab) in Rim Style one of the rim makers, as a grid of name tiles (Extra Options' Forza Horizon 3 look); picking one
// goes to it. With Extra Options installed, its own Jump to manufacturer can be used instead, on both (the "Jump to
// manufacturer" setting).
#pragma once

#include "fh2mod.h"

namespace gcm {

struct MakeJumpHost {
    void* (*car_page)();    // the car page that's open, or null
    void (*arm_jump)();     // the next selection change puts its group in the first column
    void (*log)(const char*, ...);
};

// From fh2mod_init, after the page is set: the setting (with Extra Options), the pop-up's page and page text.
// `azimuth_dir` is the Azimuth folder; `ini` GridCarMenu.ini.
void make_jump_init(const FH2ModApi* api, FH2Mod* mod, const wchar_t* azimuth_dir, const wchar_t* ini,
                    const MakeJumpHost& host);

// From the hook thread: the hooks (none if Extra Options' Jump to manufacturer is the one in use).
bool make_jump_install(char* base);

// From the car page's update (gridcarmenu.cpp), once a frame while the car page is open.
void make_jump_car_update(void* page);

} // namespace gcm
