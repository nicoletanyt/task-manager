#include "righttabs.hpp"
#include "widgets.hpp"
#include <ftxui/screen/string.hpp>
using namespace std;
using namespace ftxui;

struct Tab {
    PanelID panel;
    string label;
};

const string TAB_GAP = "   ";
const string NARROW_TAB_GAP = "  ";

// the counts are of what is left to do
static vector<Tab> createTabs(AppState &state, bool hasCounts) {
    auto count = [&](size_t left) {
        return hasCounts && left > 0 ? " " + to_string(left) : "";
    };
    // the list of tasks has its count in the info
    return {{PanelID::Tasks, "[3] tasks"},
            {PanelID::Today,
             "[4] today" + count(getTodayRows(state.todos, state.today).size())},
            {PanelID::Dump, "[5] dump" + count(state.dumpItemsLeft)}};
}

static string joinLabels(const vector<Tab> &tabs, const string &gap) {
    string joined;
    for (const Tab &tab : tabs)
        joined += (joined.empty() ? "" : gap) + tab.label;
    return joined;
}

Element rightPanel(AppState &state, const string &info, Element content) {
    int width = rightPanelWidth();
    vector<Tab> tabs = createTabs(state, true);
    string gap = TAB_GAP;
    bool hasInfo =
        string_width(info) <= panelInfoWidth(joinLabels(tabs, gap), width);
    if (panelTitleWidth(joinLabels(tabs, gap)) > width)
        gap = NARROW_TAB_GAP;
    if (panelTitleWidth(joinLabels(tabs, gap)) > width)
        tabs = createTabs(state, false);

    bool isFocused = state.activePanel == state.rightPanel;
    Elements title;
    for (const Tab &tab : tabs) {
        if (!title.empty())
            title.push_back(text(gap));
        if (tab.panel == state.rightPanel)
            title.push_back(text(tab.label) | bold |
                            color(isFocused ? theme::ACCENT : theme::TEXT));
        else
            title.push_back(text(tab.label) | color(theme::MUTED));
    }
    return panel(hbox(title), hasInfo ? info : "", padded(content),
                 isFocused ? theme::ACCENT : theme::BORDER);
}
