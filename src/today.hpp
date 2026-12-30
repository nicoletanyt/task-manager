#pragma once

#include "shared.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <functional>
#include <vector>

// The tasks that are left for today, wherever they are nested. These are the
// same todos as in the tasks, where the rest about them can be changed.
class TodayView : public ftxui::ComponentBase {
  public:
    // onOpen is called with the selected todo, to show it
    TodayView(AppState &state, std::function<void(const Todo *)> onOpen);

    ftxui::Element OnRender() override;
    bool OnEvent(ftxui::Event event) override;

  private:
    AppState &_state;
    std::function<void(const Todo *)> _onOpen;
    int _selectedIndex = 0;

    std::vector<TodayRow> getRows();
    void cycleStatus(Todo &todo);
    ftxui::Element rowElement(const TodayRow &row, bool isSelected);
};

ftxui::Component CreateTodayView(AppState &state,
                                 std::function<void(const Todo *)> onOpen);
