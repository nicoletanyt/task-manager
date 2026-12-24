#pragma once

#include "shared.hpp"
#include <ftxui/component/app.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
using namespace ftxui;

enum SearchStatus { Valid, Invalid, Pending };

class CalendarView : public ftxui::ComponentBase {
  public:
    CalendarView(const vector<Todo> &todos, const tm &today, Mode &mode,
                 InputID &focusedInput)
        : _todos(todos), _today(today), agendaDay(toDate(today)), _mode(mode),
          _focusedInput(focusedInput) {
        month = _today.tm_mon;
        year = today.tm_year;

        InputOption searchInputStyle = {
            .multiline = false,
            .on_enter = [this]() { searchStatus = goToDate(); }};
        searchInputStyle.transform =
            inputFocusStyle(mode, focusedInput, InputID::CalendarSearch);
        _searchInput =
            Input(&search, "Enter date in DD/MM/YYYY", searchInputStyle);

        Add(_searchInput);
    };

    Element OnRender() override;
    bool OnEvent(Event event) override;

  private:
    const vector<Todo> &_todos;
    int month, year;
    const tm _today;
    tm searchDay = {};
    // the last day that was searched for, or today
    Date agendaDay;
    Mode &_mode;
    InputID &_focusedInput;

    Component _searchInput;
    string search;
    SearchStatus searchStatus = SearchStatus::Pending;

    // helper functions
    int convertToMon(int wday);
    int getWday();
    SearchStatus goToDate();

    Element header();
    Element dayLabels();
    Element grid();
    Element agenda();
};

Component CreateCalendarView(AppState &state);
