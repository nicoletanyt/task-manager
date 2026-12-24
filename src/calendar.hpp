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
    CalendarView(const tm &today, Mode &mode, InputID &focusedInput)
        : _today(today), _mode(mode), _focusedInput(focusedInput) {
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
    int month, year;
    const tm _today;
    tm searchDay;
    Mode &_mode;
    InputID &_focusedInput;

    Component _searchInput;
    string search;
    SearchStatus searchStatus = SearchStatus::Pending;

    // helper functions
    int getMonthMax(int month);
    int convertToMon(int wday);
    int getWday();
    SearchStatus goToDate();

    Element header();
    Element dayLabels();
    Element grid();
};

Component CreateCalendarView(AppState &state);
