#pragma once

#include "shared.hpp"
#include "textprompt.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <functional>

// a session with a time on the chosen day, or an event from Google Calendar
struct TimeBlock {
    // only one of these is set
    Todo *todo;
    const CalendarEvent *event;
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
    std::vector<int> blocks; // indices, in order
    int firstRow, endRow;
    int lanes = 0;
};

class TimelineView : public ftxui::ComponentBase {
  public:
    // onOpen is called with the todo of a block, to show it
    TimelineView(AppState &state, std::function<void(const Todo *)> onOpen);

    ftxui::Element OnRender() override;
    bool OnEvent(ftxui::Event event) override;

  private:
    AppState &_state;
    std::function<void(const Todo *)> _onOpen;

    int _selectedIndex = 0;
    // What is selected, to find it again when the blocks change. Events can
    // arrive at any time. The todo is only for comparing, since it can be gone.
    struct Selection {
        Date day;
        const Todo *todo;
        std::string eventId;
        TimeRange time;
    };
    std::optional<Selection> _selection;
    // the row in the middle after scrolling by hand, until something is selected
    std::optional<int> _scrolledRow;

    // for editing a session
    std::shared_ptr<TextPrompt> _prompt;

    std::vector<TimeBlock> getBlocks();
    void select(const std::vector<TimeBlock> &blocks, int index);
    void updateSelection(const std::vector<TimeBlock> &blocks);
    void startEditingSession(const TimeBlock &block);
    void saveSession();
    void removeSession(const TimeBlock &block);

    bool isToday() const;
    int currentRow() const;
    int scrollRow(const std::vector<TimeBlock> &blocks) const;
    void scroll(const std::vector<TimeBlock> &blocks, int rows);
    std::string summary(const std::vector<TimeBlock> &blocks) const;
    ftxui::Element hourLabels();
    ftxui::Element emptyRows(int firstRow, int endRow, int width);
    ftxui::Element blockElement(const TimeBlock &block, bool isSelected,
                                int width);
    ftxui::Element groupElement(const BlockGroup &group,
                                const std::vector<TimeBlock> &blocks,
                                int width);
};

ftxui::Component CreateTimelineView(AppState &state,
                                    std::function<void(const Todo *)> onOpen);
