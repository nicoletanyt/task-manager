#include <algorithm>
#include <ctime>
#include <ftxui/component/app.hpp>
#include <ftxui/dom/deprecated.hpp>
#include <ftxui/dom/flexbox_config.hpp>
#include <iostream>
#include <string>
#include <utility>

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/terminal.hpp>

using namespace std;
using namespace ftxui;

const string monthNames[12] = {"January",   "Feburary", "March",    "April",
                               "May",       "June",     "July",     "August",
                               "September", "October",  "November", "December"};
const char *weekday[] = {"Monday", "Tuesday",  "Wednesday", "Thursday",
                         "Friday", "Saturday", "Sunday"};
pair<int, int> monthStartEnd[12] = {};

int getMonthMax(int month) {
    // with 31 days: January, March, May, July, August, October, and December
    if (month == 1)
        return 28;
    return month == 0 || month == 2 || month == 4 || month == 6 || month == 7 ||
                   month == 9 || month == 11
               ? 31
               : 30;
}

void printToday(tm date) {
    char todayFormatted[50];
    strftime(todayFormatted, 50, "Today: %B %e, %Y", &date);
    cout << todayFormatted << "\n";
}

void printWeek(int weekStart, int weekEnd, const tm today, int month) {
    for (int i = weekStart; i < weekEnd; i++) {
        string day = i < 10 ? "0" + to_string(i) : to_string(i);

        if (today.tm_mday == i && today.tm_mon == month)
            cout << "\033[31m" << day << "\033[0m\t";
        else
            cout << day << "\t";
    }
    cout << "\n";
}

void printMonth(int wday, int month, const tm today) {
    cout << monthNames[month] << "\n\n";
    cout << " M\tT\tW\tT\tF\tS\tS \n\n";

    // print first week
    for (int i = 0; i < wday; i++)
        cout << "  \t";

    printWeek(1, 7 - wday + 1, today, month);

    // print the rest
    int monthMax = getMonthMax(month);
    for (int i = 7 - wday + 1; i <= monthMax; i += 7) {
        printWeek(i, min(i + 7, monthMax + 1), today, month);
    }
}

int convertToMon(int wday) {
    if (wday == 0)
        return 6;
    return wday - 1;
}

void printCalendar(tm today) {
    // TODO: move this into the window
    for (int i = 0; i < 12; i++) {
        tm *timeInfo;
        time_t rawtime;

        time(&rawtime);
        timeInfo = localtime(&rawtime);
        timeInfo->tm_year = 2026 - 1900;
        timeInfo->tm_mon = i;
        timeInfo->tm_mday = 1;

        mktime(timeInfo);

        // cout << weekday[convertToMon(timeInfo->tm_wday)] << "\n";
        printMonth(convertToMon(timeInfo->tm_wday), i, today);
        cout << "\n";
    }
}

Component TaskWindow() {
    class Impl : public ComponentBase {
      private:
      public:
        Impl() {
            Add(Container::Vertical(
                {Renderer([&] { return vbox({text("Todo 1")}); })}));
        }
    };
    return Make<Impl>();
}

Component CalendarMonthWindow(const tm today) {
    class Impl : public ComponentBase {
      private:
        int month = 11;
        const tm today;
        int wday = getWday();

        int getWday() {
            tm *timeInfo;
            time_t rawtime;

            time(&rawtime);
            timeInfo = localtime(&rawtime);
            timeInfo->tm_year = 2026 - 1900;
            timeInfo->tm_mon = month;
            timeInfo->tm_mday = 1;

            mktime(timeInfo);
            return convertToMon(timeInfo->tm_wday);
        }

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

        Elements weekView(int weekStart, int weekEnd) {
            Elements items = {};
            auto cell = [](string t) { return text(t) | center | border; };

            for (int i = weekStart; i < weekEnd; i++) {
                if (i < wday) {
                    items.push_back(emptyElement());
                } else {
                    Element label =
                        (today.tm_mday == i && today.tm_mon == month)
                            ? cell(to_string(i)) | color(Color::Red)
                            : cell(to_string(i));
                    items.push_back(label);
                }
            }
            return items | flex;
        }

        Element monthView() {
            Elements monthItems = {};

            vector<Elements> gridContent;

            int monthMax = getMonthMax(month);
            for (int i = 0; i <= monthMax; i += 7) {
                gridContent.push_back(weekView(i, min(i + 7, monthMax + 1)));
            }
            auto grid = gridbox(gridContent) | flex;
            return grid;
        }

      public:
        Impl(const tm t) : today(t) {
            Add(Container::Vertical({Renderer([&] {
                return vbox({monthHeader(), separatorEmpty(),
                             emptyElement() | size(HEIGHT, EQUAL, 2),
                             weekLabels(), monthView()});
            })}));
        }
    };
    return Make<Impl>(today);
}

int main() {
    time_t now;
    tm today;

    time(&now);
    today = *localtime(&now);

    // printCalendar(today);
    // printToday(today);

    auto app = App::Fullscreen();

    auto taskWindow = Window({
        .inner = TaskWindow(),
        .title = "Task Window",
        .width = Terminal::Size().dimx,
        .height = Terminal::Size().dimy,
    });
    auto monthWindow = Window({
        .inner = CalendarMonthWindow(today),
        .title = "Calendar",
        .width = Terminal::Size().dimx,
        .height = Terminal::Size().dimy,
    });

    auto mainComponent = Container::Horizontal({monthWindow, taskWindow});

    mainComponent |= CatchEvent([&](Event event) {
        if (event == Event::q) {
            app.Exit();
            return true;
        }
        return false;
    });

    app.Loop(mainComponent);

    return 0;
}
