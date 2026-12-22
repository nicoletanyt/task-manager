#pragma once

#include "shared.hpp"
#include <ftxui/component/app.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/event.hpp>
using namespace ftxui;

enum SearchStatus { Valid, Invalid, Pending };

class CalendarView : public ftxui::ComponentBase {
  public:
    CalendarView(const tm &today, Mode &mode) : _today(today), _mode(mode) {
        month = _today.tm_mon;
        year = today.tm_year;

        _searchInput = Input(&search, "Enter date in DD/MM/YYYY",
                             {.multiline = false, .on_enter = [this]() {
                                  searchStatus = goToDate();
                              }});
        Add(_searchInput);
    };

    Element OnRender() override;
    bool OnEvent(Event event) override;

  private:
    int month, year;
    const tm _today;
    tm searchDay;
    Mode &_mode;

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

Component CreateCalendarView(const tm &today, Mode &mode);
