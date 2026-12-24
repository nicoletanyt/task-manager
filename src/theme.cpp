#include "theme.hpp"
#include <ftxui/screen/screen.hpp>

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

Element panel(const string &title, const string &info, Element content,
              Color frame) {
    Elements top = {text("─┐"), text(title) | bold, text("┌")};
    if (!info.empty()) {
        top.push_back(filler());
        top.push_back(text("┐"));
        top.push_back(text(info));
        top.push_back(text("┌─"));
    }
    return make_shared<SeparateLines>(
        window(hbox(top), content | color(theme::TEXT), ROUNDED) |
        color(frame));
}

InputOption inputOption(function<void()> onEnter) {
    InputOption option;
    option.multiline = false;
    option.on_enter = onEnter;
    option.transform = [](InputState state) {
        return state.is_placeholder ? state.element | color(theme::FAINT)
                                    : state.element;
    };
    return option;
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
