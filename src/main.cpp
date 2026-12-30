#include "calendar.hpp"
#include "dump.hpp"
#include "file.hpp"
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
#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <mutex>
#include <optional>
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
        _changed.notify_one();
        _thread.join();
    }

    // also wakes it up at this time, once. Replaces the last one
    void wakeAt(chrono::steady_clock::time_point time) {
        {
            lock_guard<mutex> lock(_mutex);
            if (_wakeTime == time)
                return;
            _wakeTime = time;
        }
        _changed.notify_one();
    }

  private:
    void run(App &app) {
        unique_lock<mutex> lock(_mutex);
        while (true) {
            chrono::seconds untilNextMinute(60 - time(nullptr) % 60);
            auto next = chrono::steady_clock::now() + untilNextMinute;
            auto planned = _wakeTime;
            if (planned)
                next = min(next, *planned);
            bool isChanged = _changed.wait_until(lock, next, [&] {
                return _isStopped || _wakeTime != planned;
            });
            if (_isStopped)
                return;
            if (isChanged)
                continue;
            if (planned && *planned <= next)
                _wakeTime = nullopt;
            app.PostEvent(Event::Custom);
        }
    }

    mutex _mutex;
    condition_variable _changed;
    bool _isStopped = false;
    optional<chrono::steady_clock::time_point> _wakeTime;
    // last, since it uses the ones above
    thread _thread;
};

int main() {
    AppState state = {
        .todos = {},
        .mode = Mode::Normal,
    };
    updateClock(state);
    state.chosenDay = state.today;

    auto app = App::Fullscreen();

    string folder = dataFolder();
    Component calendar = CreateCalendarView(state);
    shared_ptr<TaskView> tasks = CreateTaskView(state, folder + "/todo.txt");
    shared_ptr<DumpView> dump = CreateDumpView(state, folder + "/dump.txt");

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

    GoogleSync googleSync(app, state, folder + "/google");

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

        // here, since not every key gets to the lists. Moving the mouse is also an
        // event, but not a key
        if (event != Event::g && !event.is_mouse())
            state.isAfterG = false;

        if (isSkippingPaste)
            return true;

        // the other keys do nothing behind the help
        if (state.isHelpOpen) {
            if (event == Event::Escape || event == Event::q ||
                event == Event::Character("?"))
                state.isHelpOpen = false;
            return true;
        }

        // only the tasks and the task dump ask for confirmation, and it has to be
        // answered first
        if (state.mode == Mode::Confirm) {
            if (state.activePanel == PanelID::Dump)
                dump->OnEvent(event);
            else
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

    ClockTicker ticker(app);

    // drawn on top, so that the layout below doesn't move
    component |= Renderer([&](Element content) {
        // to draw again without the message
        if (state.notification.isVisible())
            ticker.wakeAt(state.notification.expiresAt);
        // not while typing, since the inputs are at the bottom too
        Element message = state.mode == Mode::Insert ? emptyElement()
                                                     : notification->Render();
        Element help = state.isHelpOpen ? keyHelp(state) | center : emptyElement();
        return vbox({dbox({content, message, help}) | flex,
                     statusBar(state), separatorEmpty()}) |
               color(theme::TEXT);
    });

    app.Loop(component);

    return 0;
}
