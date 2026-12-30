#include "listkeys.hpp"
#include "process.hpp"
#include <algorithm>
using namespace std;
using namespace ftxui;

bool moveSelection(AppState &state, const Event &event, int itemCount,
                   int &selectedIndex) {
    int index = selectedIndex;
    if (event == Event::j) {
        index++;
    } else if (event == Event::k) {
        index--;
    } else if (event == Event::G) {
        index = itemCount - 1;
    } else if (event == Event::g) {
        // only the second one moves
        if (state.isAfterG)
            index = 0;
        state.isAfterG = !state.isAfterG;
    } else {
        return false;
    }
    selectedIndex = max(min(index, itemCount - 1), 0);
    return true;
}

void copyTitle(AppState &state, const string &title) {
    if (copyToClipboard(title))
        state.notification.show(NotificationType::Success, "Title copied");
    else
        state.notification.show(
            NotificationType::Error,
            "Could not copy. This needs wl-copy, xclip or xsel");
}
