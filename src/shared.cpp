#include "shared.hpp"
#include <ctime>
#include <ftxui/screen/terminal.hpp>
#include <string>
using namespace std;
using namespace ftxui;

string modeToString(Mode mode) {
    switch (mode) {
    case Mode::Normal:
        return "NORMAL";
    case Mode::Insert:
        return "INSERT";
    case Mode::Confirm:
        return "CONFIRM";
    }
    return "";
}

void updateClock(AppState &state) {
    time_t now = time(nullptr);
    tm local = {};
    localtime_r(&now, &local);
    state.today = toDate(local);
    state.currentMinute = local.tm_hour * 60 + local.tm_min;
}

// without the status bar and the empty line below it
int contentHeight() { return Terminal::Size().dimy - 2; }

int leftPanelWidth() { return Terminal::Size().dimx / 2; }

int rightPanelWidth() { return Terminal::Size().dimx - leftPanelWidth(); }

// the timeline gets the extra row when the height is odd
int calendarHeight() { return contentHeight() / 2; }
