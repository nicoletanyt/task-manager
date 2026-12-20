#include <ftxui/component/app.hpp>
#include <iostream>
#include <string>

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/terminal.hpp>

using namespace std;
using namespace ftxui;

const string monthNames[12] = {"January",   "February", "March",    "April",
                               "May",       "June",     "July",     "August",
                               "September", "October",  "November", "December"};

struct Todo {
    string title;
    bool completed;
};

int getMonthMax(int month) {
    // with 31 days: January, March, May, July, August, October, and December
    if (month == 1)
        return 28;
    return month == 0 || month == 2 || month == 4 || month == 6 || month == 7 ||
                   month == 9 || month == 11
               ? 31
               : 30;
}

int convertToMon(int wday) {
    if (wday == 0)
        return 6;
    return wday - 1;
}

int getWday(int year, int month) {
    tm tm = {};
    tm.tm_year = year - 1900;
    tm.tm_mon = month;
    tm.tm_mday = 1;

    mktime(&tm);
    return convertToMon(tm.tm_wday);
}

// TODO: add some update() and render() functions
Component TaskWindow(vector<Todo> todos) {
    Elements todoElements;

    for (Todo &todo : todos) {
        todoElements.push_back(text(todo.title));
    }
    Element t = vflow(todoElements);

    return Renderer(
        [=] { return vbox({text("Todo 1") | bold, t}) | borderEmpty; });
}

Component CalendarMonthWindow(const tm today) {
    class Impl : public ComponentBase {
      private:
        int month = 11;
        const tm today;
        int dayOffset = getWday(2026, month);

        Element weekLabels() {
            return flexbox(
                {
                    text("Mon"),
                    text("Tue"),
                    text("Wed"),
                    text("Thu"),
                    text("Fri"),
                    text("Sat"),
                    text("Sun"),
                },
                FlexboxConfig().Set(
                    FlexboxConfig::JustifyContent::SpaceAround));
        }
        Element monthHeader() {
            return text(monthNames[month]) | bold | center;
        }

        Element monthView() {
            vector<Elements> gridContent;
            Elements cells;
            auto cell = [](string n) {
                return text(n == "" ? "" : n) | center | border;
            };
            int monthMax = getMonthMax(month);

            for (int i = 0; i < dayOffset; i++)
                cells.push_back(cell(""));
            for (int i = 1; i <= monthMax; i++) {
                string n = to_string(i);
                if (i < 10)
                    n = "0" + n;

                if (today.tm_mday == i && today.tm_mon == month)
                    cells.push_back(cell(n) | color(Color::Red));
                else
                    cells.push_back(cell(n));
            }
            // add the rest to make it multiple of 7
            int count = cells.size() % 7 == 0 ? 0 : 7 - (cells.size() % 7);
            for (int i = 0; i < count; i++)
                cells.push_back(cell(""));

            for (int i = 0; i < cells.size() / 7; i++) {
                Elements row;
                for (int j = 0; j < 7; j++) {
                    row.push_back(cells[i * 7 + j]);
                }
                gridContent.push_back(row | xflex);
            }

            auto grid = gridbox(gridContent) | xflex;
            return grid;
        }

      public:
        Impl(const tm t) : today(t) {
            Add(Container::Vertical({Renderer([&] {
                return vbox({
                    monthHeader(),
                    separatorEmpty(),
                    weekLabels(),
                    monthView(),
                });
            })}));
        }
    };
    return Make<Impl>(today);
}

// TODO:
void createNewTodo() {}

int main() {
    time_t now;
    tm today;

    time(&now);
    today = *localtime(&now);

    auto app = App::Fullscreen();

    vector<Todo> todos = {
        {"game", false}, {"sleep", true}, {"do something", false}};

    int mainSize = 100;
    auto component = ResizableSplit({
        .main = TaskWindow(todos),
        .back = CalendarMonthWindow(today),
        .direction = Direction::Right,
        .main_size = &mainSize,
        .separator_func = [] { return separatorDouble(); },
    });

    component |= CatchEvent([&](Event event) {
        if (event == Event::q) {
            app.Exit();
            return true;
        }
        if (event == Event::a) {
            // create new todo
            createNewTodo();
            return true;
        }
        return false;
    });

    app.Loop(component);

    return 0;
}
