#include "calendar.hpp"
#include "notification.hpp"
#include "shared.hpp"
#include "statusbar.hpp"
#include "tasks.hpp"
#include "theme.hpp"
#include <cstdlib>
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
    // such as a file in a folder that is synced between computers
    const char *customFile = getenv("TASK_MANAGER_FILE");
    AppState state = {
        .todos = {},
        .today = *localtime(&now),
        .mode = Mode::Normal,
        .focusedInput = InputID::None,
        .filename = customFile && *customFile ? customFile : "../data/todo.txt",
    };

    auto app = App::Fullscreen();

    Component calendar = CreateCalendarView(state);
    shared_ptr<TaskView> tasks = CreateTaskView(state);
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

    // whether to quit once the prompt about a changed file is answered
    bool isQuitting = false;

    auto saveTodos = [&](bool quit) {
        Notification &notification = state.notification;
        switch (tasks->save()) {
        case SaveResult::Saved:
            if (quit)
                app.Exit();
            else
                notification.show(NotificationType::Success, "Todos saved");
            break;
        case SaveResult::ChangedOnDisk:
            // nothing to save here, so the newer file can stay as it is
            if (quit)
                app.Exit();
            else if (tasks->reload())
                notification.show(NotificationType::Success,
                                  "Loaded newer todos from the file");
            else
                notification.show(NotificationType::Error,
                                  "Could not load " + state.filename);
            break;
        case SaveResult::Conflict:
            notification.dismiss();
            isQuitting = quit;
            state.isFileChangedOpen = true;
            break;
        case SaveResult::Failed:
            // stay open, so that nothing is lost silently
            notification.show(NotificationType::Error,
                              quit ? "Could not save. Ctrl+C quits without "
                                     "saving"
                                   : "Could not save to " + state.filename);
            break;
        }
    };

    auto answerFileChanged = [&](bool overwrite) {
        state.isFileChangedOpen = false;
        if (!(overwrite ? tasks->overwrite() : tasks->reload()))
            state.notification.show(NotificationType::Error,
                                    overwrite ? "Could not overwrite the file"
                                              : "Could not reload the file");
        else if (isQuitting)
            app.Exit();
        else
            state.notification.show(NotificationType::Success,
                                    overwrite ? "Todos saved" : "Todos loaded");
    };

    // Every event is handled here. The ones that nothing uses stop here too, since
    // the containers would pass them to the panel that isn't active, or move the
    // focus away from the open input.
    component |= CatchEvent([&](Event event) {
        // quits
        if (event == Event::CtrlC)
            return false;

        // the other keys do nothing behind the prompt
        if (state.isFileChangedOpen) {
            if (event == Event::r)
                answerFileChanged(false);
            else if (event == Event::o)
                answerFileChanged(true);
            else if (event == Event::Escape)
                state.isFileChangedOpen = false;
            return true;
        }

        // nor behind the help
        if (state.isHelpOpen) {
            if (event == Event::Escape || event == Event::q ||
                event == Event::Character("?"))
                state.isHelpOpen = false;
            return true;
        }

        bool isCalendarActive = state.activePanel == PanelID::Calendar;
        Component active = isCalendarActive ? calendar : Component(tasks);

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
            saveTodos(true);
        } else if (event == Event::Character("?")) {
            state.isHelpOpen = true;
        } else if (event == Event::Tab) {
            state.activePanel =
                isCalendarActive ? PanelID::Tasks : PanelID::Calendar;
        } else if (event == Event::w) {
            // saving is the same from both panels
            saveTodos(false);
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
        Element prompt =
            state.isFileChangedOpen ? fileChangedPrompt() | center : emptyElement();
        return vbox({dbox({content, message, help, prompt}) | flex,
                     statusBar(state), separatorEmpty()}) |
               color(theme::TEXT);
    });

    app.Loop(component);

    return 0;
}
