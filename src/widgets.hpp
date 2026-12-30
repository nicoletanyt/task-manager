#pragma once

#include "theme.hpp"
#include <ftxui/dom/elements.hpp>
#include <string>
#include <vector>

// The pieces that more than one panel is made of.

// how much of the width and height of a panel is around its content
const int PANEL_BORDER = 1;
const int PANEL_PADDING = 1;

// cuts off text that is too wide, and shows that it was
std::string truncate(const std::string &value, int width);

// a space on both sides
ftxui::Element padded(ftxui::Element content);

// A rounded frame with the title on the left of its top border, and optional
// info on the right. Doesn't add any padding around the content.
ftxui::Element panel(const std::string &title, const std::string &info,
                     ftxui::Element content,
                     ftxui::Color frame = theme::BORDER);
// the same, for a title that has a style of its own
ftxui::Element panel(ftxui::Element title, const std::string &info,
                     ftxui::Element content,
                     ftxui::Color frame = theme::BORDER);
// how wide a panel has to be for its title
int panelTitleWidth(const std::string &title);
// how wide the info can be without covering the title
int panelInfoWidth(const std::string &title, int panelWidth);
// one of the main panels, which stands out while it is active
ftxui::Element viewPanel(const std::string &title, const std::string &info,
                         ftxui::Element content, bool isActive);

// A labelled input between two rules. An error turns it red and is shown below.
ftxui::Element inputField(const std::string &label, ftxui::Element input,
                   const std::string &error = "");

// a key and what it does
ftxui::Element keyHint(const std::string &key, const std::string &action);

// asks before deleting something, since its subtasks are deleted too
ftxui::Element deleteConfirmation(const std::string &title, int subtaskCount);

// takes the place of a list without any items
ftxui::Element emptyMessage(const std::string &message);

// done items are always faint, whether they have priority or not
ftxui::Color titleColor(bool isDone, bool isPriority);

struct ListItem {
    ftxui::Element content;
    bool isDone = false;
    bool isPriority = false;
    // whether priority also fills the background, and not only marks the edge
    bool canFill = true;
    // drawn below it without being a part of the selection, if there is any
    ftxui::Element below = nullptr;
    // the same, for the heading of a group
    ftxui::Element above = nullptr;
};

// Items with a blank line between them, and a box around the selected one.
// Scrolls to keep that one visible when the list is too tall.
ftxui::Element selectableList(const std::vector<ListItem> &items,
                              int selectedIndex, bool isActive);
