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

    // Every event is handled here. The ones that nothing uses stop here too, since
    // the containers would pass them to the panel that isn't active, or move the
    // focus away from the open input.
    component |= CatchEvent([&](Event event) {
        // quits
        if (event == Event::CtrlC)
            return false;

        // the other keys do nothing behind the help
        if (state.isHelpOpen) {
            if (event == Event::Escape || event == Event::q ||
                event == Event::Character("?"))
                state.isHelpOpen = false;
            return true;
        }

        // only tasks ask for confirmation, and it has to be answered first
        if (state.mode == Mode::Confirm) {
            tasks->OnEvent(event);
            return true;
        }

        bool isCalendarActive = state.activePanel == PanelID::Calendar;
        Component active = isCalendarActive ? calendar : tasks;

        if (event == Event::Escape) {
            // also closes the open input, if any
            if (state.mode == Mode::Insert)
                state.mode = Mode::Normal;
            else
                state.notification.dismiss();
            tasks->OnEvent(event);
        } else if (state.mode == Mode::Insert) {
            active->OnEvent(event);
        } else if (event == Event::q) {
            // stay open if saving fails, so that nothing is lost silently
            if (writeToFile(state.filename, state.todos))
                app.Exit();
            else
                state.notification.show(
                    NotificationType::Error,
                    "Could not save. Ctrl+C quits without saving");
        } else if (event == Event::Character("?")) {
            state.isHelpOpen = true;
        } else if (event == Event::Tab) {
            state.activePanel =
                isCalendarActive ? PanelID::Tasks : PanelID::Calendar;
        } else if (event == Event::w) {
            // saving is the same from both panels
            tasks->OnEvent(event);
        } else {
            active->OnEvent(event);
        }
        return true;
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
