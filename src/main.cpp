#include "calendar.hpp"
#include "googlesync.hpp"
#include "notification.hpp"
#include "shared.hpp"
#include "statusbar.hpp"
#include "tasks.hpp"
#include "theme.hpp"
#include "timeline.hpp"
#include <chrono>
#include <condition_variable>
#include <ftxui/component/app.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/dom/deprecated.hpp>

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <mutex>
#include <thread>

using namespace std;
using namespace ftxui;

// Wakes the app up at the start of every minute, so that the current time moves
// without any input. The thread stops when this goes out of scope.
class ClockTicker {
  public:
    ClockTicker(App &app) : _thread([this, &app] { run(app); }) {}

    ~ClockTicker() {
        {
            lock_guard<mutex> lock(_mutex);
            _isStopped = true;
        }
        _stop.notify_one();
        _thread.join();
    }

  private:
    void run(App &app) {
        unique_lock<mutex> lock(_mutex);
        while (true) {
            chrono::seconds untilNextMinute(60 - time(nullptr) % 60);
            if (_stop.wait_for(lock, untilNextMinute,
                               [this] { return _isStopped; }))
                return;
            app.PostEvent(Event::Custom);
        }
    }

    mutex _mutex;
    condition_variable _stop;
    bool _isStopped = false;
    // last, since it uses the ones above
    thread _thread;
};

int main() {
    AppState state = {
        .todos = {},
        .mode = Mode::Normal,
        .focusedInput = InputID::None,
        .filename = "../data/todo.txt",
    };
    updateClock(state);
    state.chosenDay = state.today;

    auto app = App::Fullscreen();

    Component calendar = CreateCalendarView(state);
    shared_ptr<TaskView> tasks = CreateTaskView(state);
    Component timeline = CreateTimelineView(state, [&](const Todo *todo) {
        tasks->openTask(todo);
        state.activePanel = PanelID::Tasks;
    });
    Component notification = CreateNotificationView(state);

    // two columns of the same width, with two panels of the same height on the
    // left, whatever the size of the terminal
    Component component = Renderer(
        Container::Horizontal(
            {Container::Vertical({calendar, timeline}), tasks}),
        [&] {
            return hbox({
                vbox({
                    calendar->Render() | size(HEIGHT, EQUAL, calendarHeight()),
                    timeline->Render() |
                        size(HEIGHT, EQUAL, contentHeight() - calendarHeight()),
                }) | size(WIDTH, EQUAL, leftPanelWidth()),
                tasks->Render() | flex,
            });
        });

    GoogleSync googleSync(app, state, "../data/google");

    // Every event is handled here. The ones that nothing uses stop here too, since
    // the containers would pass them to the panel that isn't active, or move the
    // focus away from the open input.
    component |= CatchEvent([&](Event event) {
        // quits
        if (event == Event::CtrlC)
            return false;

        // the time has changed. This also redraws the screen
        if (event == Event::Custom) {
            updateClock(state);
            return true;
        }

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

        // in the order that tab goes through them, and of their number keys
        const vector<pair<PanelID, Component>> panels = {
            {PanelID::Calendar, calendar},
            {PanelID::Timeline, timeline},
            {PanelID::Tasks, tasks}};
        size_t activeIndex = 0;
        while (panels[activeIndex].first != state.activePanel)
            activeIndex++;
        Component active = panels[activeIndex].second;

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
            state.activePanel = panels[(activeIndex + 1) % panels.size()].first;
        } else if (event == Event::TabReverse) {
            state.activePanel =
                panels[(activeIndex + panels.size() - 1) % panels.size()].first;
        } else if (event == Event::Character("1") ||
                   event == Event::Character("2") ||
                   event == Event::Character("3")) {
            state.activePanel = panels[event.character()[0] - '1'].first;
        } else if (event == Event::w) {
            // saving is the same from every panel
            tasks->OnEvent(event);
        } else if (event == Event::r) {
            googleSync.refresh();
        } else {
            active->OnEvent(event);
        }
        // the calendar and the timeline can both change the month
        googleSync.update();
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

    ClockTicker ticker(app);
    app.Loop(component);

    return 0;
}
