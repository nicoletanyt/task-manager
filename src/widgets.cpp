#include "widgets.hpp"
#include <ftxui/screen/screen.hpp>
#include <ftxui/screen/string.hpp>
using namespace std;
using namespace ftxui;

// Stops lines from joining up when they touch. Otherwise the boxes and rules in
// a panel connect to its frame, and to each other.
class SeparateLines : public Node {
  public:
    SeparateLines(Element child) : Node({child}) {}

    void ComputeRequirement() override {
        Node::ComputeRequirement();
        requirement_ = children_[0]->requirement();
    }

    void SetBox(Box box) override {
        Node::SetBox(box);
        children_[0]->SetBox(box);
    }

    void Render(Screen &screen) override {
        Node::Render(screen);
        Box visible = Box::Intersection(box_, screen.stencil);
        for (int y = visible.y_min; y <= visible.y_max; y++) {
            for (int x = visible.x_min; x <= visible.x_max; x++)
                screen.CellAt(x, y).automerge = false;
        }
    }
};

string truncate(const string &value, int width) {
    if (string_width(value) <= width)
        return value;
    string truncated;
    int used = 0;
    for (const string &glyph : Utf8ToGlyphs(value)) {
        used += string_width(glyph);
        if (used > width - 1)
            break;
        truncated += glyph;
    }
    return width > 0 ? truncated + "…" : "";
}

Element padded(Element content) {
    return hbox({text(" "), content | flex, text(" ")});
}

// the parts of the top border next to the title and the info
static const string TITLE_START = "─┐", TITLE_END = "┌";
static const string INFO_START = "┐", INFO_END = "┌─";

Element panel(const string &title, const string &info, Element content,
              Color frame) {
    return panel(text(title) | bold, info, content, frame);
}

Element panel(Element title, const string &info, Element content,
              Color frame) {
    Elements top = {text(TITLE_START), title, text(TITLE_END)};
    if (!info.empty()) {
        top.push_back(filler());
        top.push_back(text(INFO_START));
        top.push_back(text(info));
        top.push_back(text(INFO_END));
    }
    return make_shared<SeparateLines>(
        window(hbox(top), content | color(theme::TEXT), ROUNDED) |
        color(frame));
}

int panelTitleWidth(const string &title) {
    return 2 * PANEL_BORDER + string_width(TITLE_START + title + TITLE_END);
}

int panelInfoWidth(const string &title, int panelWidth) {
    return panelWidth - panelTitleWidth(title) -
           string_width(INFO_START + INFO_END);
}

Element viewPanel(const string &title, const string &info, Element content,
                  bool isActive) {
    return panel(title, info, padded(content),
                 isActive ? theme::ACCENT : theme::BORDER);
}

Element inputField(const string &label, Element input, const string &error) {
    bool isInvalid = !error.empty();
    Color accent = isInvalid ? theme::ERROR : theme::ACCENT;
    auto rule = [] { return separatorCharacter("─") | xflex; };

    Elements lines = {
        hbox({text("── "), text(label) | bold, text(" "), rule()}),
        hbox({text("❯ "),
              input | color(isInvalid ? theme::ERROR : theme::TEXT) | xflex}),
        rule(),
    };
    if (isInvalid)
        lines.push_back(hbox({text("  "), paragraph(error) | xflex}));
    return vbox(lines) | color(accent);
}

Element keyHint(const string &key, const string &action) {
    return hbox({text(key) | color(theme::KEY), text(" " + action)}) |
           color(theme::MUTED);
}

Element deleteConfirmation(const string &title, int subtaskCount) {
    Elements lines = {paragraph(title) | bold};
    if (subtaskCount > 0)
        lines.push_back(text("and its " + to_string(subtaskCount) +
                             (subtaskCount == 1 ? " subtask" : " subtasks")) |
                        color(theme::MUTED));
    lines.push_back(separatorEmpty());
    lines.push_back(hbox(
        {keyHint("y", "yes"), text("   "), keyHint("n", "no")}));

    return panel("delete task?", "", padded(vbox(lines)), theme::ERROR) |
           size(WIDTH, GREATER_THAN, 24) | size(WIDTH, LESS_THAN, 50) |
           clear_under;
}

Element emptyMessage(const string &message) {
    return text(" " + message) | color(theme::FAINT);
}

Color titleColor(bool isDone, bool isPriority) {
    if (isDone)
        return theme::FAINT;
    return isPriority ? theme::PRIORITY : theme::TEXT;
}

Element selectableList(const vector<ListItem> &items, int selectedIndex,
                       bool isActive) {
    // There is one blank line between items. The box around the selected one is
    // drawn on the lines above and below it, so that nothing moves.
    Elements elements;
    bool needsGap = true;
    for (int i = 0; i < (int)items.size(); i++) {
        const ListItem &item = items[i];
        if (item.above) {
            if (needsGap)
                elements.push_back(separatorEmpty());
            elements.push_back(item.above);
            needsGap = true;
        }
        // the edge takes the place of the padding, so that nothing moves
        Element edge = item.isPriority
                           ? separatorCharacter("▌") |
                                 color(titleColor(item.isDone, true))
                           : text(" ");
        Element row = hbox({edge, item.content | flex, text(" ")});
        if (item.isPriority && !item.isDone && item.canFill)
            row |= bgcolor(theme::PRIORITY_FILL);

        bool isSelected = i == selectedIndex;
        if (isSelected) {
            row |= borderStyled(DASHED, isActive ? theme::TEXT : theme::BORDER);
            row |= focus;
        } else {
            if (needsGap)
                elements.push_back(separatorEmpty());
            row = padded(row);
        }
        // the frame below is a row taller than the list, and the last item would
        // stretch into it, which cuts off its bottom border
        elements.push_back(row | notflex);
        needsGap = !isSelected;

        if (item.below) {
            if (needsGap)
                elements.push_back(separatorEmpty());
            elements.push_back(item.below);
            needsGap = true;
        }
    }
    if (needsGap)
        elements.push_back(separatorEmpty());
    return vbox(elements) | yframe | yflex_shrink;
}
