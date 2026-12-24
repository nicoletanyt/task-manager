#pragma once

#include "shared.hpp"
#include "theme.hpp"
#include <ftxui/component/app.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
using namespace ftxui;

class CalendarView : public ftxui::ComponentBase {
  public:
    CalendarView(const vector<Todo> &todos, const tm &today, Mode &mode,
                 InputID &focusedInput)
        : _todos(todos), _today(toDate(today)), chosenDay(_today), _mode(mode),
          _focusedInput(focusedInput) {
        month = _today.month;
        year = _today.year;

        InputOption searchOption = inputOption([this]() { goToDate(); });
        searchOption.on_change = [this]() { searchError = ""; };
        _searchInput =
            Input(&search, "DD/MM/YYYY, DD/MM or weekday", searchOption);

        Add(_searchInput);
    };

    Element OnRender() override;
    bool OnEvent(Event event) override;

  private:
    const vector<Todo> &_todos;
    // the month that is shown, from 1 to 12, and the full year
    int month, year;
    const Date _today;
    // the last day that was searched for, or today. The agenda is for this day
    Date chosenDay;
    Mode &_mode;
    InputID &_focusedInput;

    Component _searchInput;
    string search;
    // why the search isn't valid, or empty
    string searchError;

    // helper functions
    void goToDate();

    Element dayCell(const Date &day);
    Element grid();
    Element agenda();
};

Component CreateCalendarView(AppState &state);
