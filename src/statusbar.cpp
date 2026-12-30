#include "statusbar.hpp"
#include "widgets.hpp"
#include <ftxui/screen/string.hpp>
#include <ftxui/screen/terminal.hpp>
using namespace std;
using namespace ftxui;

struct KeyHint {
    string key;
    string action;
    // only shown in the help, to explain what the icon means
    string icon = "";
    Color iconColor = theme::MUTED;
};

static Element drawHint(const KeyHint &hint) {
    return hbox({keyHint(hint.key, hint.action), text("  ")});
}

static int hintWidth(const KeyHint &hint) {
    return string_width(hint.key) + string_width(hint.action) + 3;
}

Element statusBar(const AppState &state) {
    bool isTyping = state.mode == Mode::Insert;
    bool isConfirming = state.mode == Mode::Confirm;
    bool isCalendar = state.activePanel == PanelID::Calendar;
    bool isTimeline = state.activePanel == PanelID::Timeline;
    bool isDump = state.activePanel == PanelID::Dump;
    bool isToday = state.activePanel == PanelID::Today;

    // the most important ones first
    vector<KeyHint> hints, fixedHints;
    if (isConfirming) {
        hints = {{"y", "delete"}, {"n", "cancel"}};
    } else if (isTyping) {
        hints = {{"enter", isCalendar ? "go" : "save"}, {"esc", "cancel"}};
    } else if (isCalendar) {
        hints = {{"h/l", "day"},
                 {"j/k", "week"},
                 {"H/L", "month"},
                 {"t", "today"},
                 {"g", "go to date"}};
    } else if (isTimeline) {
        hints = {{"j/k", "session"}, {"↑/↓", "scroll"}, {"h/l", "day"},
                 {"t", "today"},     {"enter", "open"}, {"e", "edit"},
                 {"d", "remove"}};
    } else if (isDump) {
        hints = {{"a", "add"},
                 {"e", "edit"},
                 {"x", "check"},
                 {"p", "priority"},
                 {"d", "delete"},
                 {"m/M", "nest/unnest"},
                 {"j/k", "move"},
                 {"gg/G", "first/last"},
                 {"y", "copy"}};
    } else if (isToday) {
        hints = {{"x", "status"},     {"enter", "open"},
                 {"p", "priority"},   {"j/k", "move"},
                 {"gg/G", "first/last"}, {"y", "copy"}};
    } else {
        hints = {{"a", "add"}, {"i", "subtask"}, {"e", "edit"}};
        hints.push_back(state.isDetailOpen ? KeyHint{"[", "back"}
                                           : KeyHint{"]", "open"});
        hints.insert(hints.end(), {{"x", "status"},
                                   {"p", "priority"},
                                   {"n", "note"},
                                   {"A/T/D", "dates"},
                                   {"d", "delete"},
                                   {"m/M", "nest/unnest"},
                                   {"enter", "fold"},
                                   {"gg/G", "first/last"},
                                   {"y", "copy"}});
    }
    if (state.mode == Mode::Normal) {
        string shownPanel = state.rightPanel == PanelID::Today  ? "today"
                            : state.rightPanel == PanelID::Dump ? "dump"
                                                                : "tasks";
        fixedHints = {{"tab", isCalendar   ? "timeline"
                              : isTimeline ? shownPanel
                                           : "calendar"},
                      {"?", "keys"},
                      {"q", "quit"}};
    }

    string mode = " " + modeToString(state.mode) + " ";
    int available = Terminal::Size().dimx - string_width(mode) - 2;
    for (const KeyHint &hint : fixedHints)
        available -= hintWidth(hint);
    string syncStatus =
        state.syncStatus.empty() ? "" : "↻ " + state.syncStatus + "  ";
    available -= string_width(syncStatus);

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
    elements.push_back(text(syncStatus) | color(theme::EVENT));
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

Element keyHelp(const AppState &state) {
    // as many lines as fit in a terminal with 24 rows
    Element tasks = keyGroup("Tasks", {{"j/k", "move down or up"},
                                       {"gg/G", "go to the first or last"},
                                       {"a/i", "add a task or subtask"},
                                       {"e/n", "edit the title or note", icons::NOTE},
                                       {"m/M", "nest under above, or unnest"},
                                       {"y", "copy the title"},
                                       {"x", "change the status"},
                                       {"p", "toggle priority", "▌", theme::PRIORITY},
                                       {"d", "delete"},
                                       {"enter", "fold or unfold"},
                                       {"]/[", "open details, go back"}});
    // in the same place as the tasks, like the panel itself
    if (state.rightPanel == PanelID::Today)
        tasks = keyGroup("Today", {{"j/k", "move down or up"},
                                   {"gg/G", "go to the first or last"},
                                   {"x", "change the status"},
                                   {"enter", "open the task"},
                                   {"y", "copy the title"},
                                   {"p", "toggle priority", "▌", theme::PRIORITY}});
    else if (state.rightPanel == PanelID::Dump)
        tasks = keyGroup("Task dump", {{"j/k", "move down or up"},
                                       {"gg/G", "go to the first or last"},
                                       {"a", "add items"},
                                       {"e", "edit"},
                                       {"m/M", "nest under above, or unnest"},
                                       {"y", "copy the title"},
                                       {"x", "check or uncheck"},
                                       {"p", "toggle priority", "▌", theme::PRIORITY},
                                       {"d", "delete"}});
    Element timeline = keyGroup("Timeline", {{"j/k", "change session"},
                                             {"↑/↓", "scroll"},
                                             {"h/l", "change day"},
                                             {"t", "go to today"},
                                             {"enter", "open the task or event"},
                                             {"e/d", "edit or remove the session"}});
    Element rest = vbox({
        keyGroup("Dates",
                 {{"A", "assigned dates and times", icons::ASSIGNED, theme::ASSIGNED},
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
                         {"1-5", "go to a panel"},
                         {"w", "save"},
                         {"r", "sync Google Calendar"},
                         {"q", "save and quit"},
                         {"?", "close this"}}),
    });
    return panel("keys", "esc to close",
                 hbox({text("  "), vbox({tasks, separatorEmpty(), timeline}), text("    "), rest, text("  ")}),
                 theme::ACCENT) |
           clear_under;
}
