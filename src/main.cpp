#include "calendar.hpp"
#include "dump.hpp"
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
        .filename = "../data/todo.txt",
    };
    updateClock(state);
    state.chosenDay = state.today;

    auto app = App::Fullscreen();

    Component calendar = CreateCalendarView(state);
    shared_ptr<TaskView> tasks = CreateTaskView(state);
    shared_ptr<DumpView> dump = CreateDumpView(state, "../data/dump.txt");

    // the tasks and the task dump share the same place, so going to one of them
    // also shows it
    auto goToPanel = [&](PanelID panel) {
        state.activePanel = panel;
        if (panel == PanelID::Tasks || panel == PanelID::Dump)
            state.isDumpShown = panel == PanelID::Dump;
    };

    Component timeline = CreateTimelineView(state, [&](const Todo *todo) {
        tasks->openTask(todo);
        goToPanel(PanelID::Tasks);
    });
    Component notification = CreateNotificationView(state);

    // two columns of the same width, with two panels of the same height on the
    // left, whatever the size of the terminal
    Component component = Renderer(
        Container::Horizontal(
            {Container::Vertical({calendar, timeline}), tasks, dump}),
        [&] {
            return hbox({
                vbox({
                    calendar->Render() | size(HEIGHT, EQUAL, calendarHeight()),
                    timeline->Render() |
                        size(HEIGHT, EQUAL, contentHeight() - calendarHeight()),
                }) | size(WIDTH, EQUAL, leftPanelWidth()),
                (state.isDumpShown ? dump->Render() : tasks->Render()) | flex,
            });
        });

    GoogleSync googleSync(app, state, "../data/google");

    // whether to leave out the rest of a pasted text
    bool isSkippingPaste = false;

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

        if (isSkippingPaste)
            return true;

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
            state.isDumpShown ? pair<PanelID, Component>{PanelID::Dump, dump}
                              : pair<PanelID, Component>{PanelID::Tasks, tasks}};
        size_t activeIndex = 0;
        while (panels[activeIndex].first != state.activePanel)
            activeIndex++;
        Component active = panels[activeIndex].second;

        if (state.mode == Mode::Insert) {
            active->OnEvent(event);
            // The lines after the first one of a pasted text aren't keys to
            // press. This runs after the events that are already waiting.
            if (event == Event::Return && state.mode != Mode::Insert) {
                isSkippingPaste = true;
                app.Post([&] { isSkippingPaste = false; });
            }
        } else if (event == Event::Escape) {
            state.notification.dismiss();
        } else if (event == Event::q) {
            // stay open if saving fails, so that nothing is lost silently
            bool areTodosSaved = tasks->save();
            if (dump->save() && areTodosSaved)
                app.Exit();
            else
                state.notification.show(
                    NotificationType::Error,
                    "Could not save. Ctrl+C quits without saving");
        } else if (event == Event::Character("?")) {
            state.isHelpOpen = true;
        } else if (event == Event::Tab) {
            goToPanel(panels[(activeIndex + 1) % panels.size()].first);
        } else if (event == Event::TabReverse) {
            goToPanel(
                panels[(activeIndex + panels.size() - 1) % panels.size()].first);
        } else if (event == Event::Character("1") ||
                   event == Event::Character("2")) {
            goToPanel(panels[event.character()[0] - '1'].first);
        } else if (event == Event::Character("3")) {
            goToPanel(PanelID::Tasks);
        } else if (event == Event::Character("4")) {
            goToPanel(state.isDumpShown ? PanelID::Tasks : PanelID::Dump);
        } else if (event == Event::w) {
            // saving is the same from every panel. The dump is saved already,
            // unless that failed
            tasks->OnEvent(event);
            dump->save();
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
        Element help = state.isHelpOpen ? keyHelp(state) | center : emptyElement();
        return vbox({dbox({content, message, help}) | flex,
                     statusBar(state), separatorEmpty()}) |
               color(theme::TEXT);
    });

    ClockTicker ticker(app);
    app.Loop(component);

    return 0;
}
