#pragma once

#include "shared.hpp"
#include <ftxui/dom/elements.hpp>

// One line with the mode and the keys that are the most useful right now. Keys
// that don't fit are left out.
ftxui::Element statusBar(const AppState &state);

// A panel with every key, for either the tasks or the task dump
ftxui::Element keyHelp(const AppState &state);
