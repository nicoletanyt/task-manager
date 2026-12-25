#pragma once

#include "shared.hpp"
#include "textprompt.hpp"
#include <ftxui/component/app.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <map>
#include <memory>
#include <vector>

// a todo for each kind of date that is on some day
using DayMarks = std::map<DateField, const Todo *>;

class CalendarView : public ftxui::ComponentBase {
  public:
    CalendarView(AppState &state);

    ftxui::Element OnRender() override;
    bool OnEvent(ftxui::Event event) override;

  private:
    // The month of the chosen day is the one that is shown
    AppState &_state;

    std::shared_ptr<TextPrompt> _prompt;

    // helper functions
    void goToDate();

    ftxui::Element dayCell(const Date &day, const DayMarks &marks);
    ftxui::Element grid();
};

ftxui::Component CreateCalendarView(AppState &state);
