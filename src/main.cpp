#include "calendar.hpp"
#include "notification.hpp"
#include "shared.hpp"
#include "tasks.hpp"
#include <ctime>
#include <ftxui/component/app.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/dom/deprecated.hpp>

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/terminal.hpp>

using namespace std;
using namespace ftxui;

int main() {
    time_t now;
    time(&now);
    AppState state = {
        .todos = {},
        .today = *localtime(&now),
        .mode = Mode::Normal,
        .focusedInput = InputID::None,
        .filename = "../data/todo.txt",
    };

    auto app = App::Fullscreen();
    const float width = Terminal::Size().dimx;
    const float height = Terminal::Size().dimy;

    Component calendar = CreateCalendarView(state);
    Component tasks = CreateTaskView(state);
    Component notification = CreateNotificationView(state);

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
                // stay open if saving fails, so that nothing is lost silently
                if (writeToFile(state.filename, state.todos))
                    app.Exit();
                else
                    state.notification.show(
                        NotificationType::Error,
                        "Could not save. Ctrl+C quits without saving");
                return true;
            }
            if (event == Event::Escape)
                state.notification.dismiss();
            break;
        }
        case Mode::Insert: {
            if (event == Event::Escape) {
                state.mode = Mode::Normal;
            }
            break;
            return true;
        }
        }
        return calendar->OnEvent(event) || tasks->OnEvent(event);
    });

    // drawn on top, so that the layout below doesn't move
    component |= Renderer([&](Element content) {
        return dbox({content, notification->Render()});
    });

    app.Loop(component);

    return 0;
}
