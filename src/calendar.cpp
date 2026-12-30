#include "calendar.hpp"
#include "taskstyle.hpp"
#include "widgets.hpp"
#include <algorithm>
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>
using namespace std;
using namespace ftxui;

const string MONTH_NAMES[12] = {
    "January", "February", "March",     "April",   "May",      "June",
    "July",    "August",   "September", "October", "November", "December"};

// Adds the todos of a month that aren't done yet, including subtasks, to their
// days. Only the first one is kept for each kind of date.
static void collectMarks(const vector<Todo> &todos, int month, int year,
                         vector<DayMarks> &marks) {
    for (const Todo &todo : todos) {
        if (todo.status != TaskStatus::Done) {
            for (DateField field : ALL_DATE_FIELDS) {
                for (const Date &date : getDates(todo, field)) {
                    if (date.month == month && date.year == year)
                        marks[date.day - 1].emplace(field, &todo);
                }
            }
        }
        collectMarks(todo.subtasks, month, year, marks);
    }
}

CalendarView::CalendarView(AppState &state)
    : _state(state), _prompt(Make<TextPrompt>(state.mode)) {
    Add(_prompt);
}

void CalendarView::goToDate() {
    vector<string> tokens = splitDates(_prompt->text());
    optional<Date> date =
        tokens.size() == 1 ? parseDateInput(tokens[0], _state.today) : nullopt;
    // keep the input open, so that it can be corrected
    if (!date) {
        _prompt->setError("Not a date. Try 30/12 or fri");
        return;
    }

    _state.chosenDay = *date;
    _prompt->close();
}

Element CalendarView::OnRender() {
    // the search is drawn on top, so that the grid doesn't move
    Element content = dbox({
        vbox({grid(), filler()}),
        vbox({filler(), _prompt->Render() | clear_under}),
    });
    return viewPanel("[1] calendar",
                     "◂ " + MONTH_NAMES[_state.chosenDay.month - 1] + " " +
                         to_string(_state.chosenDay.year) + " ▸",
                     content, _state.activePanel == PanelID::Calendar);
}

bool CalendarView::OnEvent(Event event) {
    switch (_state.mode) {
    case Mode::Normal: {
        if (event == Event::h) {
            _state.chosenDay = previousDay(_state.chosenDay);
            return true;
        } else if (event == Event::l) {
            _state.chosenDay = nextDay(_state.chosenDay);
            return true;
        } else if (event == Event::j) {
            for (int i = 0; i < 7; i++)
                _state.chosenDay = nextDay(_state.chosenDay);
            return true;
        } else if (event == Event::k) {
            for (int i = 0; i < 7; i++)
                _state.chosenDay = previousDay(_state.chosenDay);
            return true;
        } else if (event == Event::H) {
            _state.chosenDay = addMonths(_state.chosenDay, -1);
            return true;
        } else if (event == Event::L) {
            _state.chosenDay = addMonths(_state.chosenDay, 1);
            return true;
        } else if (event == Event::t) {
            _state.chosenDay = _state.today;
            return true;
        } else if (event == Event::g) {
            _prompt->open({.label = "go to date",
                           .placeholder = "DD/MM/YYYY, DD/MM or weekday",
                           .onSubmit = [this] { goToDate(); }});
            return true;
        }
        break;
    }
    case Mode::Insert:
        return _prompt->OnEvent(event);
    // answered by the tasks or the task dump
    case Mode::Confirm:
        break;
    }
    return false;
}

// the number in a box, with a dot on its bottom border for each kind of date
Element CalendarView::dayCell(const Date &day, const DayMarks &marks) {
    string number = (day.day < 10 ? "0" : "") + to_string(day.day);
    // the fill is set on the inside of the box, not on its border
    Element inside = text(number) | center;
    if (day == _state.today)
        inside |= bgcolor(theme::ACCENT) | color(theme::ON_ACCENT) | bold;
    else if (day == _state.chosenDay)
        inside |= bgcolor(theme::SELECTION);
    // the outline shows where the keys move from, even on top of today's fill
    bool isCursor =
        day == _state.chosenDay && _state.activePanel == PanelID::Calendar;
    Element cell =
        inside |
        borderStyled(LIGHT, isCursor ? theme::ACCENT : theme::BORDER);

    Elements dots;
    // in the order of ALL_DATE_FIELDS
    for (const auto &[field, todo] : marks)
        dots.push_back(text("●") | color(dateColor(*todo, field, _state.today)));
    if (!dots.empty())
        cell = dbox({cell, vbox({filler(), hbox(dots) | center})});
    return cell;
}

Element CalendarView::grid() {
    int month = _state.chosenDay.month, year = _state.chosenDay.year;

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
    vector<DayMarks> marks(getDaysInMonth(month, year));
    collectMarks(_state.todos, month, year, marks);
    for (int i = 1; i <= (int)marks.size(); i++)
        cells.push_back(dayCell({i, month, year}, marks[i - 1]));
    // add the rest to make it multiple of 7
    while (cells.size() % 7 != 0)
        cells.push_back(emptyCell());

    vector<Elements> rows;
    for (size_t i = 0; i < cells.size(); i += 7)
        rows.push_back(Elements(cells.begin() + i, cells.begin() + i + 7) |
                       xflex);

    // scroll to the chosen week when the month is too tall, below the weekdays
    int middleOfWeek = (daysBefore + _state.chosenDay.day - 1) / 7 * 3 + 1;
    return vbox({gridbox({labels}) | xflex,
                 gridbox(rows) | xflex | focusPosition(0, middleOfWeek) |
                     yframe | yflex_shrink}) |
           yflex_shrink;
}

Component CreateCalendarView(AppState &state) {
    return Make<CalendarView>(state);
};
