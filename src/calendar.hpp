#pragma once

#include "shared.hpp"
#include "textprompt.hpp"
#include <ftxui/component/app.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
using namespace ftxui;

class CalendarView : public ftxui::ComponentBase {
  public:
    CalendarView(AppState &state);

    Element OnRender() override;
    bool OnEvent(Event event) override;

  private:
    // The month of the chosen day is the one that is shown
    AppState &_state;

    shared_ptr<TextPrompt> _prompt;

    // helper functions
    void goToDate();

    Element dayCell(const Date &day);
    Element grid();
};

Component CreateCalendarView(AppState &state);
