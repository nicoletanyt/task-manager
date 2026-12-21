#include "calendar.hpp"
#include "shared.hpp"
#include "tasks.hpp"
#include <ctime>
#include <ftxui/component/app.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/dom/deprecated.hpp>
#include <vector>

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/terminal.hpp>

using namespace std;
using namespace ftxui;

struct AppState {
    vector<Todo> todos;
    tm &today;
    Mode mode;
};

int main() {
    time_t now;
    time(&now);
    AppState state = {
        // .todos = {{"game", false}, {"sleep", true}, {"do something", false}},
        .todos = {},
        .today = *localtime(&now),
        .mode = Mode::Normal,
    };

    auto app = App::Fullscreen();
    const float width = Terminal::Size().dimx;
    const float height = Terminal::Size().dimy;

    Component calendar = CreateCalendarView(state.today);
    Component tasks = CreateTaskView(state.todos, state.mode);

    // Element modeIndicator = text("Mode " + modeToString(state.mode)) | bold;
    // Component modeRenderer = Renderer([&] { return modeIndicator; });

    int selectedPanel = 0;
    Component component = ResizableSplit({
        .main = tasks,
        .back = calendar,
        .direction = Direction::Right,
        .main_size = 100,
        .separator_func = [] { return separatorDouble(); },
    });

    component |= CatchEvent([&](Event event) {
        switch (state.mode) {
        case Mode::Normal: {
            if (event == Event::q) {
                app.Exit();
                return true;
            }
            break;
        }
        case Mode::Insert: {
            if (event == Event::Escape) {
                state.mode = Mode::Normal;
            }
            break;
        }
        }
        return false;
    });

    app.Loop(component);

    return 0;
}
