#pragma once

#include "theme.hpp"
#include <ftxui/dom/elements.hpp>
#include <string>
#include <vector>
using namespace ftxui;
using namespace std;

// The pieces that more than one panel is made of.

// how much of the width and height of a panel is around its content
const int PANEL_BORDER = 1;
const int PANEL_PADDING = 1;

// a space on both sides
Element padded(Element content);

// A rounded frame with the title on the left of its top border, and optional
// info on the right. Doesn't add any padding around the content.
Element panel(const string &title, const string &info, Element content,
              Color frame = theme::BORDER);
// how wide the info can be without covering the title
int panelInfoWidth(const string &title, int panelWidth);
// one of the main panels, which stands out while it is active
Element viewPanel(const string &title, const string &info, Element content,
                  bool isActive);

// A labelled input between two rules. An error turns it red and is shown below.
Element inputField(const string &label, Element input,
                   const string &error = "");

// a key and what it does
Element keyHint(const string &key, const string &action);

// takes the place of a list without any items
Element emptyMessage(const string &message);

// done items are always faint, whether they have priority or not
Color titleColor(bool isDone, bool isPriority);

struct ListItem {
    Element content;
    bool isDone = false;
    bool isPriority = false;
    // whether priority also fills the background, and not only marks the edge
    bool canFill = true;
    // drawn below it without being a part of the selection, if there is any
    Element below = nullptr;
};

// Items with a blank line between them, and a box around the selected one.
// Scrolls to keep that one visible when the list is too tall.
Element selectableList(const vector<ListItem> &items, int selectedIndex,
                       bool isActive);
