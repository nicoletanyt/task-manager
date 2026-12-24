#include "calendar.hpp"
#include "shared.hpp"
#include <algorithm>
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/string.hpp>
#include <string>
using namespace std;

const string MONTH_NAMES[12] = {
    "January", "February", "March",     "April",   "May",      "June",
    "July",    "August",   "September", "October", "November", "December"};

// a todo with a date on some day, and which of its dates that is
struct DayEntry {
    const Todo *todo;
    DateField field;
};

// everything on that day that isn't done yet, including subtasks
static vector<DayEntry> getDayEntries(const vector<Todo> &todos,
                                      const Date &day) {
    vector<DayEntry> entries;
    for (const Todo &todo : todos) {
        for (DateField field : ALL_DATE_FIELDS) {
            vector<Date> dates = getDates(todo, field);
            if (todo.status != TaskStatus::Done &&
                find(dates.begin(), dates.end(), day) != dates.end())
                entries.push_back({&todo, field});
        }
        vector<DayEntry> sub = getDayEntries(todo.subtasks, day);
        entries.insert(entries.end(), sub.begin(), sub.end());
    }
    return entries;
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
    if (m < 0 || m > 11)
        return SearchStatus::Invalid;
    if (d < 1 || d > getDaysInMonth(m + 1, y + 1900))
        return SearchStatus::Invalid;

    searchDay = {.tm_mday = d, .tm_mon = m, .tm_year = y};
    agendaDay = toDate(searchDay);
    year = y;
    month = m;
    search = "";

    return SearchStatus::Valid;
};

Element CalendarView::OnRender() {
    Element searchElement = _searchInput->Render();

    if (searchStatus == SearchStatus::Invalid)
        searchElement |= bgcolor(Color::Red1);

    return vbox({header(), separatorEmpty(), dayLabels(), grid(), agenda(),
                 filler(), searchElement}) |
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
            agendaDay = toDate(_today);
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
    int monthMax = getDaysInMonth(month + 1, year + 1900);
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

        // a dot on the bottom border for each kind of date on this day
        vector<DayEntry> entries =
            getDayEntries(_todos, {i, month + 1, year + 1900});
        Elements dots;
        for (DateField field : ALL_DATE_FIELDS) {
            if (any_of(entries.begin(), entries.end(),
                       [&](const DayEntry &e) { return e.field == field; }))
                dots.push_back(text("●") | color(dateFieldColor(field)));
        }
        if (!dots.empty())
            item = dbox({item, vbox({filler(), hbox(dots) | center})});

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

// what is planned for the last searched day, or for today
Element CalendarView::agenda() {
    vector<DayEntry> entries = getDayEntries(_todos, agendaDay);
    if (entries.empty())
        return emptyElement();

    Date today = toDate(_today);
    Elements elements = {
        separatorEmpty(),
        text(agendaDay == today ? "Today" : formatShortDate(agendaDay, today)) |
            bold,
    };
    for (const DayEntry &entry : entries) {
        elements.push_back(hbox({text("● " + dateFieldLabel(entry.field) + " ") |
                                     color(dateFieldColor(entry.field)),
                                 text(entry.todo->title)}));
    }
    return vbox(elements) | yframe | yflex_shrink;
}

Component CreateCalendarView(AppState &state) {
    return Make<CalendarView>(state.todos, state.today, state.mode,
                              state.focusedInput);
};
