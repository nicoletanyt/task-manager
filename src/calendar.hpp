#pragma once

#include "shared.hpp"
#include "textprompt.hpp"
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
                 Date &chosenDay, Mode &mode, const PanelID &activePanel)
        : _todos(todos), _today(today), chosenDay(chosenDay), _mode(mode),
          _activePanel(activePanel), _prompt(Make<TextPrompt>(mode)) {
        Add(_prompt);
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
    const PanelID &_activePanel;

    shared_ptr<TextPrompt> _prompt;

    // helper functions
    void goToDate();

    Element dayCell(const Date &day);
    Element grid();
};

Component CreateCalendarView(AppState &state);
