#include "calendar.hpp"
#include "shared.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/string.hpp>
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

int CalendarView::getWday() {
    tm tm = {.tm_mday = 1, .tm_mon = month, .tm_year = year};

    mktime(&tm);
    return convertToMon(tm.tm_wday);
}

SearchStatus CalendarView::goToDate() {
    // parse search
    stringstream ss(search);
    string token;
    vector<int> results;

    while (getline(ss, token, '/')) {
        try {
            results.push_back(stoi(token));
        } catch (const exception &e) {
            return SearchStatus::Invalid;
        }
    }
    if (results.size() > 3 || results.size() == 0)
        return SearchStatus::Invalid;

    // TODO:
    int d = _today.tm_mday, m = _today.tm_mon, y = _today.tm_year;
    if (results.size() >= 1)
        d = results[0];
    if (results.size() >= 2)
        m = results[1] - 1;
    if (results.size() == 3)
        y = results[2] - 1900;

    // validation
    if (d < 1 || d > getMonthMax(m))
        return SearchStatus::Invalid;
    if (m < 0 || m > 11)
        return SearchStatus::Invalid;

    searchDay = {.tm_mday = d, .tm_mon = m, .tm_year = y};
    year = y;
    month = m;
    search = "";

    return SearchStatus::Valid;
};

Element CalendarView::OnRender() {
    Element searchElement = _searchInput->Render();

    if (searchStatus == SearchStatus::Invalid)
        searchElement |= bgcolor(Color::Red1);

    return vbox({header(), separatorEmpty(), dayLabels(), grid(), filler(),
                 searchElement}) |
           borderEmpty;
}

bool CalendarView::OnEvent(Event event) {
    switch (_mode) {
    case Mode::Normal: {
        if (event == Event::h) {
            month--;
            if (month < 0) {
                month = 11;
                year--;
            }
            return true;
        } else if (event == Event::l) {
            month++;
            if (month == 12) {
                month = 0;
                year++;
            }
            return true;
        } else if (event == Event::t) {
            month = _today.tm_mon;
            year = _today.tm_year;
            return true;
        } else if (event == Event::g) {
            _searchInput->TakeFocus();
            _focusedInput = InputID::CalendarSearch;
            _mode = Mode::Insert;
            return true;
        }
        break;
    }
    case Mode::Insert: {
        if (_searchInput->Focused()) {
            return _searchInput->OnEvent(event);
        }
    }
    }
    return false;
}

Element CalendarView::header() {
    return text(MONTH_NAMES[month] + " - " + to_string(year + 1900)) | bold |
           center;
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
    int monthMax = getMonthMax(month);
    int dayOffset = getWday();

    for (int i = 0; i < dayOffset; i++)
        cells.push_back(cell(""));
    for (int i = 1; i <= monthMax; i++) {
        string n = to_string(i);
        if (i < 10)
            n = "0" + n;

        auto item = cell(n);
        if (searchDay.tm_mday == i && searchDay.tm_mon == month &&
            searchDay.tm_year == year)
            item |= color(Color::DodgerBlue2);

        if (_today.tm_mday == i && _today.tm_mon == month &&
            _today.tm_year == year)
            item |= color(Color::Red);

        cells.push_back(item);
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

Component CreateCalendarView(AppState &state) {
    return Make<CalendarView>(state.today, state.mode, state.focusedInput);
};
