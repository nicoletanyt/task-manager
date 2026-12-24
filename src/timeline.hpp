#pragma once

#include "shared.hpp"
#include "theme.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <functional>
using namespace ftxui;

// a session with a time on the chosen day
struct TimeBlock {
    Todo *todo;
    TimeRange time;
    // the rows it covers, where the end is the row after the last one
    int firstRow, endRow;
    // its column among the sessions that it overlaps with
    int lane = 0;
    // drawn in another shade, to tell it apart from the one right above it
    bool isAlternate = false;
};

// blocks that overlap, directly or through each other
struct BlockGroup {
    vector<int> blocks; // indices, in order
    int firstRow, endRow;
    int lanes = 0;
};

class TimelineView : public ftxui::ComponentBase {
  public:
    // onOpen is called with the todo of a block, to show it
    TimelineView(AppState &state, function<void(const Todo *)> onOpen);

    Element OnRender() override;
    bool OnEvent(Event event) override;

  private:
    AppState &_state;
    function<void(const Todo *)> _onOpen;

    int selectedIndex = 0;
    // the day that the selection is for, since the calendar can change the day
    optional<Date> _selectedDay;

    Component _sessionInput;
    string editedSession = "";
    int _sessionCursor = 0;
    // why the edited session can't be saved, or empty
    string _sessionError = "";

    vector<TimeBlock> getBlocks();
    void updateSelection(const vector<TimeBlock> &blocks);
    void startEditingSession(const TimeBlock &block);
    void saveSession();
    void removeSession(const TimeBlock &block);

    bool isToday() const;
    int currentRow() const;
    int scrollRow(const vector<TimeBlock> &blocks) const;
    string summary(const vector<TimeBlock> &blocks) const;
    Element hourLabels();
    Element emptyRows(int firstRow, int endRow, int width);
    Element blockElement(const TimeBlock &block, bool isSelected, int width);
    Element groupElement(const BlockGroup &group,
                         const vector<TimeBlock> &blocks, int width);
};

Component CreateTimelineView(AppState &state,
                             function<void(const Todo *)> onOpen);
