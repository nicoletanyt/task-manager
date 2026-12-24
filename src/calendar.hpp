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
    CalendarView(const vector<Todo> &todos, const Date &today,
                 Date &chosenDay, Mode &mode,
                 InputID &focusedInput, const PanelID &activePanel)
        : _todos(todos), _today(today), chosenDay(chosenDay), _mode(mode),
          _focusedInput(focusedInput), _activePanel(activePanel) {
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
    const Date &_today;
    // the selected day, which the timeline shows too. Its month is the one that
    // is shown
    Date &chosenDay;
    Mode &_mode;
    InputID &_focusedInput;
    const PanelID &_activePanel;

    Component _searchInput;
    string search;
    // why the search isn't valid, or empty
    string searchError;

    // helper functions
    void goToDate();

    Element dayCell(const Date &day);
    Element grid();
};

Component CreateCalendarView(AppState &state);
