#include "calendar.hpp"
#include "shared.hpp"
#include <algorithm>
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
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

void CalendarView::goToDate() {
    vector<string> tokens = splitDates(search);
    optional<Date> date =
        tokens.size() == 1 ? parseDateInput(tokens[0], _today) : nullopt;
    // keep the input open, so that it can be corrected
    if (!date) {
        searchError = "Not a date. Try 30/12 or fri";
        return;
    }

    chosenDay = *date;
    search = "";
    _mode = Mode::Normal;
}

Element CalendarView::OnRender() {
    bool isSearching =
        _mode == Mode::Insert && _focusedInput == InputID::CalendarSearch;
    Element searchElement =
        isSearching
            ? inputField("go to date", _searchInput->Render(), searchError)
            : emptyElement();

    // the search is drawn on top, so that the grid doesn't move
    Element content = dbox({
        vbox({grid(), filler()}),
        vbox({filler(), searchElement | clear_under}),
    });
    return panel("[1] calendar",
                 "◂ " + MONTH_NAMES[chosenDay.month - 1] + " " +
                     to_string(chosenDay.year) + " ▸",
                 hbox({text(" "), content | flex, text(" ")}),
                 _activePanel == PanelID::Calendar ? theme::ACCENT
                                                   : theme::BORDER);
}

bool CalendarView::OnEvent(Event event) {
    switch (_mode) {
    case Mode::Normal: {
        if (event == Event::h) {
            chosenDay = previousDay(chosenDay);
            return true;
        } else if (event == Event::l) {
            chosenDay = nextDay(chosenDay);
            return true;
        } else if (event == Event::j) {
            for (int i = 0; i < 7; i++)
                chosenDay = nextDay(chosenDay);
            return true;
        } else if (event == Event::k) {
            for (int i = 0; i < 7; i++)
                chosenDay = previousDay(chosenDay);
            return true;
        } else if (event == Event::H) {
            chosenDay = addMonths(chosenDay, -1);
            return true;
        } else if (event == Event::L) {
            chosenDay = addMonths(chosenDay, 1);
            return true;
        } else if (event == Event::t) {
            chosenDay = _today;
            return true;
        } else if (event == Event::g) {
            _searchInput->TakeFocus();
            search = "";
            searchError = "";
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

// the number in a box, with a dot on its bottom border for each kind of date
Element CalendarView::dayCell(const Date &day) {
    string number = (day.day < 10 ? "0" : "") + to_string(day.day);
    // the fill is set on the inside of the box, not on its border
    Element inside = text(number) | center;
    if (day == _today)
        inside |= bgcolor(theme::ACCENT) | color(theme::ON_ACCENT) | bold;
    else if (day == chosenDay)
        inside |= bgcolor(theme::SELECTION);
    // the outline shows where the keys move from, even on top of today's fill
    bool isCursor = day == chosenDay && _activePanel == PanelID::Calendar;
    Element cell =
        inside |
        borderStyled(LIGHT, isCursor ? theme::ACCENT : theme::BORDER);

    vector<DayEntry> entries = getDayEntries(_todos, day);
    Elements dots;
    for (DateField field : ALL_DATE_FIELDS) {
        auto entry = find_if(entries.begin(), entries.end(),
                             [&](const DayEntry &e) { return e.field == field; });
        if (entry != entries.end())
            dots.push_back(text("●") |
                           color(dateColor(*entry->todo, field, _today)));
    }
    if (!dots.empty())
        cell = dbox({cell, vbox({filler(), hbox(dots) | center})});
    return cell;
}

Element CalendarView::grid() {
    int month = chosenDay.month, year = chosenDay.year;

    // as wide as a box, so that the columns line up with the days
    Elements labels;
    for (const string &label : DAY_LABELS)
        labels.push_back(text(label) | color(theme::MUTED) | hcenter |
                         size(WIDTH, GREATER_THAN, 4) | xflex);

    auto emptyCell = [] {
        return text("") | center | borderStyled(LIGHT, theme::BORDER);
    };
    int daysBefore = getWeekday({1, month, year});
    Elements cells;
    for (int i = 0; i < daysBefore; i++)
        cells.push_back(emptyCell());
    for (int i = 1; i <= getDaysInMonth(month, year); i++)
        cells.push_back(dayCell({i, month, year}));
    // add the rest to make it multiple of 7
    while (cells.size() % 7 != 0)
        cells.push_back(emptyCell());

    vector<Elements> rows;
    for (size_t i = 0; i < cells.size(); i += 7)
        rows.push_back(Elements(cells.begin() + i, cells.begin() + i + 7) |
                       xflex);

    // scroll to the chosen week when the month is too tall, below the weekdays
    int middleOfWeek = (daysBefore + chosenDay.day - 1) / 7 * 3 + 1;
    return vbox({gridbox({labels}) | xflex,
                 gridbox(rows) | xflex | focusPosition(0, middleOfWeek) |
                     yframe | yflex_shrink}) |
           yflex_shrink;
}

Component CreateCalendarView(AppState &state) {
    return Make<CalendarView>(state.todos, state.today, state.chosenDay,
                              state.mode,
                              state.focusedInput, state.activePanel);
};
