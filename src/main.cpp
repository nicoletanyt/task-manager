#include "calendar.hpp"
#include "tasks.hpp"
#include <ctime>
#include <ftxui/component/app.hpp>
#include <iostream>
#include <string>

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/terminal.hpp>
#include <vector>

using namespace std;
using namespace ftxui;

struct AppState {
    vector<Todo> todos;
    tm &today;
};

int main() {
    time_t now;
    tm today;
    time(&now);
    AppState state = {
        .todos =
            {

                {"game", false}, {"sleep", true}, {"do something", false}},
        .today = *localtime(&now),
    };

    auto app = App::Fullscreen();

    Component calendar = CreateCalendarView(state.today);
    Component tasks = CreateTaskView(state.todos);

    auto component = ResizableSplit({
        .main = tasks,
        .back = calendar,
        .direction = Direction::Right,
        .main_size = 100,
        .separator_func = [] { return separatorDouble(); },
    });

    component |= CatchEvent([&](Event event) {
        if (event == Event::q) {
            app.Exit();
            return true;
        }
        return (tasks->OnEvent(event) || calendar->OnEvent(event));
    });

    app.Loop(component);

    return 0;
}
