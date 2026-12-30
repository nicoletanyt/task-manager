#pragma once

#include "shared.hpp"
#include <ftxui/dom/elements.hpp>
#include <string>

// The frame of the tasks, today's tasks and the task dump. They share the right
// half of the screen, and the tabs in its border always show all three. Without
// enough room, it leaves out the info, moves the tabs closer, and then leaves out
// the counts.
ftxui::Element rightPanel(AppState &state, const std::string &info,
                          ftxui::Element content);
