// Favorite cars: "Add as favorite" in My Cars' action menu (A on a car), a heart on their tiles, and the filters
// "Favorites" (My Cars) and "Unowned" (Autoshow). The favorites are kept in GridCarMenu.ini by each car's garage Id.
#pragma once

#include "fh2mod.h"

#include <string>

namespace gcm {

// From fh2mod_init: the favorites from the ini and the tiles' heart (page text GridCarMenu_Fav). `ini` is GridCarMenu.ini.
// `car_page`: the car page that's open (CarSelect), or null.
void favorites_init(const FH2ModApi* api, FH2Mod* mod, const wchar_t* ini, void (*log)(const char*, ...),
                    void* (*car_page)());

// From the hook thread once the game's code is there: the hooks. Returns false if any couldn't be made.
bool favorites_install(char* base);

// A display string (IDisplayString) of `text`, for the game's menus: a CUserString with one reference. And its release.
void* user_string(const std::wstring& text);
void loc_release(void* s);

} // namespace gcm
