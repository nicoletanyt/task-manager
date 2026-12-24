#include "calendar.hpp"
#include "notification.hpp"
#include "shared.hpp"
#include "statusbar.hpp"
#include "tasks.hpp"
#include "theme.hpp"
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

    Component calendar = CreateCalendarView(state);
    Component tasks = CreateTaskView(state);
    Component notification = CreateNotificationView(state);

    // two columns of the same width, whatever the size of the terminal
    Component component =
        Renderer(Container::Horizontal({calendar, tasks}), [&] {
            return hbox({
                calendar->Render() |
                    size(WIDTH, EQUAL, Terminal::Size().dimx / 2),
                tasks->Render() | flex,
            });
        });

    component |= CatchEvent([&](Event event) {
        // the other keys do nothing behind the help, except for quitting
        if (state.isHelpOpen && event != Event::CtrlC) {
            if (event == Event::Escape || event == Event::q ||
                event == Event::Character("?"))
                state.isHelpOpen = false;
            return true;
        }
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
            if (event == Event::Character("?")) {
                state.isHelpOpen = true;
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
        // not while typing, since the inputs are at the bottom too
        Element message = state.mode == Mode::Insert ? emptyElement()
                                                     : notification->Render();
        Element help = state.isHelpOpen ? keyHelp() | center : emptyElement();
        return vbox({dbox({content, message, help}) | flex,
                     statusBar(state), separatorEmpty()}) |
               color(theme::TEXT);
    });

    app.Loop(component);

    return 0;
}
