#pragma once

#include "shared.hpp"
#include <ftxui/component/event.hpp>
#include <string>

// The keys that work the same in every list of tasks.

// Moves the selection with j, k, gg and G, and keeps it on the list. Returns
// whether it was one of these keys.
bool moveSelection(AppState &state, const ftxui::Event &event, int itemCount,
                   int &selectedIndex);

// copies it to the clipboard, and shows whether it worked
void copyTitle(AppState &state, const std::string &title);
