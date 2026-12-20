#include "calendar.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>
using namespace std;

const string MONTH_NAMES[12] = {
    "January", "February", "March",     "April",   "May",      "June",
    "July",    "August",   "September", "October", "November", "December"};

const string DAY_LABELS[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

// TODO: leap year
int CalendarView::getMonthMax(int month) {
    // with 31 days: January, March, May, July, August, October, and December
    if (month == 1)
        return 28;
    return month == 0 || month == 2 || month == 4 || month == 6 || month == 7 ||
                   month == 9 || month == 11
               ? 31
               : 30;
}

int CalendarView::convertToMon(int wday) {
    if (wday == 0)
        return 6;
    return wday - 1;
}

int CalendarView::getWday(int year, int month) {
    tm tm = {};
    tm.tm_year = year - 1900;
    tm.tm_mon = month;
    tm.tm_mday = 1;

    mktime(&tm);
    return convertToMon(tm.tm_wday);
}

Element CalendarView::OnRender() {
    return vbox({
               header(),
               separatorEmpty(),
               dayLabels(),
               grid(),
           }) |
           borderEmpty;
}

bool CalendarView::OnEvent(Event event) {
    // TODO:
    if (event == Event::ArrowRight) {
        return true;
    }
    return false;
}

Element CalendarView::header() {
    return text(MONTH_NAMES[_month]) | bold | center;
}
Element CalendarView::dayLabels() {
    Elements elements;
    for (string day : DAY_LABELS)
        elements.push_back(text(day));
    return flexbox(elements, FlexboxConfig().Set(
                                 FlexboxConfig::JustifyContent::SpaceAround));
}
Element CalendarView::grid() {
    vector<Elements> gridContent;
    Elements cells;
    auto cell = [](string n) {
        return text(n == "" ? "" : n) | center | border;
    };
    int monthMax = getMonthMax(_month);

    for (int i = 0; i < _dayOffset; i++)
        cells.push_back(cell(""));
    for (int i = 1; i <= monthMax; i++) {
        string n = to_string(i);
        if (i < 10)
            n = "0" + n;

        if (_today.tm_mday == i && _today.tm_mon == _month)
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

Component CreateCalendarView(const tm &today) {
    return Make<CalendarView>(today);
};
