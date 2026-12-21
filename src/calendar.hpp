#pragma once

#include <ftxui/component/app.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/event.hpp>
using namespace ftxui;

class CalendarView : public ftxui::ComponentBase {
  public:
    CalendarView(const tm &today) : _today(today) {};

    Element OnRender() override;
    bool OnEvent(Event event) override;

  private:
    int _month = 11; // NOTE: for debug
    const tm _today;
    int _dayOffset = getWday(2026, _month);

    // helper functions
    int getMonthMax(int month);
    int convertToMon(int wday);
    int getWday(int year, int month);

    Element header();
    Element dayLabels();
    Element grid();
};

Component CreateCalendarView(const tm &today);
