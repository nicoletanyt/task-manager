#include "statusbar.hpp"
#include "theme.hpp"
#include <ftxui/screen/string.hpp>
#include <ftxui/screen/terminal.hpp>

struct KeyHint {
    string key;
    string action;
    // only shown in the help, to explain what the icon means
    string icon = "";
    Color iconColor = theme::MUTED;
};

static Element drawHint(const KeyHint &hint) {
    return hbox({text(hint.key) | color(theme::KEY), text(" " + hint.action),
                 text("  ")}) |
           color(theme::MUTED);
}

static int hintWidth(const KeyHint &hint) {
    return string_width(hint.key) + string_width(hint.action) + 3;
}

Element statusBar(const AppState &state) {
    bool isTyping = state.mode == Mode::Insert;
    bool isCalendar = state.activePanel == PanelID::Calendar;

    // the most important ones first
    vector<KeyHint> hints, fixedHints;
    if (state.isFileChangedOpen) {
        hints = {{"r", "reload"}, {"o", "overwrite"}, {"esc", "cancel"}};
    } else if (isTyping) {
        hints = {{"enter", isCalendar ? "go" : "save"}, {"esc", "cancel"}};
    } else if (isCalendar) {
        hints = {{"h/l", "day"},
                 {"j/k", "week"},
                 {"H/L", "month"},
                 {"t", "today"},
                 {"g", "go to date"}};
    } else {
        hints = {{"a", "add"}, {"i", "subtask"}, {"e", "edit"}};
        hints.push_back(state.isDetailOpen ? KeyHint{"[", "back"}
                                           : KeyHint{"]", "open"});
        hints.insert(hints.end(), {{"x", "status"},
                                   {"n", "note"},
                                   {"A/T/D", "dates"},
                                   {"d", "delete"},
                                   {"enter", "fold"}});
    }
    if (!isTyping && !state.isFileChangedOpen) {
        fixedHints = {{"tab", isCalendar ? "tasks" : "calendar"},
                      {"?", "keys"},
                      {"q", "quit"}};
    }

    string mode = " " + modeToString(state.mode) + " ";
    int available = Terminal::Size().dimx - string_width(mode) - 2;
    for (const KeyHint &hint : fixedHints)
        available -= hintWidth(hint);

    Elements elements = {
        text(mode) | bold |
            (isTyping ? bgcolor(theme::ACCENT) | color(theme::ON_ACCENT)
                      : color(theme::ACCENT)),
        text("  "),
    };
    for (const KeyHint &hint : hints) {
        available -= hintWidth(hint);
        if (available < 0)
            break;
        elements.push_back(drawHint(hint));
    }
    elements.push_back(filler());
    for (const KeyHint &hint : fixedHints)
        elements.push_back(drawHint(hint));
    return hbox(elements);
}

static Element keyGroup(const string &title, const vector<KeyHint> &hints) {
    Elements lines = {text(title) | bold};
    for (const KeyHint &hint : hints) {
        lines.push_back(hbox(
            {text(hint.key) | color(theme::KEY) | size(WIDTH, EQUAL, 7),
             text(hint.action) | color(theme::MUTED),
             // after the text, so that the text lines up
             text(hint.icon.empty() ? "" : " " + hint.icon) |
                 color(hint.iconColor)}));
    }
    return vbox(lines);
}

Element keyHelp() {
    Element tasks = keyGroup("Tasks", {{"j/k", "move down or up"},
                                       {"a", "add a task"},
                                       {"i", "add a subtask"},
                                       {"e", "edit the title"},
                                       {"n", "edit the note", icons::NOTE},
                                       {"x", "change the status"},
                                       {"d", "delete"},
                                       {"enter", "fold or unfold"},
                                       {"]", "open the details"},
                                       {"[", "go back"}});
    Element rest = vbox({
        keyGroup("Dates",
                 {{"A", "assigned dates", icons::ASSIGNED, theme::ASSIGNED},
                  {"T", "target date", icons::TARGET, theme::TARGET},
                  {"D", "due date", icons::DUE, theme::DUE}}),
        separatorEmpty(),
        keyGroup("Calendar", {{"h/l", "change day"},
                              {"j/k", "change week"},
                              {"H/L", "change month"},
                              {"t", "go to today"},
                              {"g", "go to a date"}}),
        separatorEmpty(),
        keyGroup("App", {{"tab", "change panel"},
                         {"w", "save"},
                         {"q", "save and quit"},
                         {"?", "close this"}}),
    });
    return panel("keys", "esc to close",
                 hbox({text("  "), tasks, text("    "), rest, text("  ")}),
                 theme::ACCENT) |
           clear_under;
}

Element fileChangedPrompt() {
    Element content = vbox({
        text("The todo file was changed by something else,"),
        text("and you have unsaved changes here."),
        separatorEmpty(),
        keyGroup("Which one to keep?",
                 {{"r", "reload the file, dropping your changes"},
                  {"o", "overwrite the file with your changes"},
                  {"esc", "decide later"}}),
        separatorEmpty(),
        text("The other one is kept in todo.backup.txt") | color(theme::MUTED),
    });
    return panel("file changed", "",
                 hbox({text("  "), content, text("  ")}), theme::ACCENT) |
           clear_under;
}
