#include "timeline.hpp"
#include "process.hpp"
#include <algorithm>
#include <ftxui/screen/string.hpp>

const int MINUTES_PER_ROW = 30;
const int ROWS = MINUTES_IN_DAY / MINUTES_PER_ROW;
// an hour at a time
const int ROWS_PER_SCROLL = 60 / MINUTES_PER_ROW;
// the time, and the marker for the current one
const int LABEL_WIDTH = 6;
// narrower blocks can't show a useful part of the title
const int MIN_LANE_WIDTH = 13;
// for the number of blocks that don't fit
const int HIDDEN_COUNT_WIDTH = 4;

static string repeat(const string &value, int count) {
    string repeated;
    for (int i = 0; i < count; i++)
        repeated += value;
    return repeated;
}

// cuts off text that is too wide, and shows that it was
static string truncate(const string &value, int width) {
    if (string_width(value) <= width)
        return value;
    string truncated;
    int used = 0;
    for (const string &glyph : Utf8ToGlyphs(value)) {
        used += string_width(glyph);
        if (used > width - 1)
            break;
        truncated += glyph;
    }
    return width > 0 ? truncated + "…" : "";
}

static TimeBlock createBlock(Todo *todo, const CalendarEvent *event,
                             const TimeRange &time) {
    int firstRow = time.start / MINUTES_PER_ROW;
    // short ones still take a row
    int endRow = max((time.end - 1) / MINUTES_PER_ROW, firstRow) + 1;
    return {todo, event, time, firstRow, endRow};
}

static void collectBlocks(vector<Todo> &todos, const Date &day,
                          vector<TimeBlock> &blocks) {
    for (Todo &todo : todos) {
        for (const Session &session : todo.sessions) {
            if (!(session.date == day) || !session.time)
                continue;
            blocks.push_back(createBlock(&todo, nullptr, *session.time));
        }
        collectBlocks(todo.subtasks, day, blocks);
    }
}

// Whether a block is out of the way of one that starts later. When it ends in
// the middle of the row that the other one starts in, it gives up that row, so
// that sessions that follow each other don't look like they overlap.
static bool makeRoom(TimeBlock &earlier, const TimeBlock &later) {
    if (earlier.endRow <= later.firstRow)
        return true;
    if (earlier.time.end > later.time.start ||
        earlier.firstRow >= later.firstRow)
        return false;
    earlier.endRow = later.firstRow;
    return true;
}

// puts blocks that overlap in different lanes
static vector<BlockGroup> groupBlocks(vector<TimeBlock> &blocks) {
    vector<BlockGroup> groups;
    for (int i = 0; i < (int)blocks.size(); i++) {
        TimeBlock &block = blocks[i];
        // the last block of each lane in the current group
        vector<int> last;
        bool isSeparate = true;
        if (!groups.empty()) {
            last.resize(groups.back().lanes);
            for (int other : groups.back().blocks)
                last[blocks[other].lane] = other;
            for (int other : last)
                isSeparate = makeRoom(blocks[other], block) && isSeparate;
        }
        if (isSeparate) {
            groups.push_back({{i}, block.firstRow, block.endRow, 1});
            continue;
        }

        BlockGroup &group = groups.back();
        while (block.lane < group.lanes &&
               blocks[last[block.lane]].endRow > block.firstRow)
            block.lane++;
        group.lanes = max(group.lanes, block.lane + 1);
        group.blocks.push_back(i);
    }
    // only now, since blocks can get shorter to make room
    for (BlockGroup &group : groups) {
        group.endRow = group.firstRow;
        for (int i : group.blocks)
            group.endRow = max(group.endRow, blocks[i].endRow);
    }
    for (size_t i = 0; i < blocks.size(); i++) {
        for (size_t j = 0; j < i; j++) {
            if (blocks[j].endRow == blocks[i].firstRow &&
                !blocks[j].isAlternate)
                blocks[i].isAlternate = true;
        }
    }
    return groups;
}

TimelineView::TimelineView(AppState &state,
                           function<void(const Todo *)> onOpen)
    : _state(state), _onOpen(onOpen) {
    InputOption option = inputOption([this]() { saveSession(); });
    option.cursor_position = &_sessionCursor;
    option.on_change = [this]() { _sessionError = ""; };
    _sessionInput = Input(&editedSession, "30/12 14:00-15:30", option);
    Add(_sessionInput);
}

vector<TimeBlock> TimelineView::getBlocks() {
    vector<TimeBlock> blocks;
    collectBlocks(_state.todos, _state.chosenDay, blocks);
    auto month =
        _state.events.find({_state.chosenDay.month, _state.chosenDay.year});
    if (month != _state.events.end()) {
        for (const CalendarEvent &event : month->second) {
            if (event.date == _state.chosenDay)
                blocks.push_back(createBlock(nullptr, &event, event.time));
        }
    }
    // the longest ones first when they start together
    stable_sort(blocks.begin(), blocks.end(),
                [](const TimeBlock &a, const TimeBlock &b) {
                    return a.time.start != b.time.start
                               ? a.time.start < b.time.start
                               : a.time.end > b.time.end;
                });
    return blocks;
}

bool TimelineView::isToday() const { return _state.chosenDay == _state.today; }

int TimelineView::currentRow() const {
    return isToday() ? _state.currentMinute / MINUTES_PER_ROW : -1;
}

void TimelineView::select(const vector<TimeBlock> &blocks, int index) {
    selectedIndex = max(min(index, (int)blocks.size() - 1), 0);
    _selection = Selection{_state.chosenDay, nullptr, "", {}};
    if (blocks.empty())
        return;
    const TimeBlock &block = blocks[selectedIndex];
    _selection->todo = block.todo;
    _selection->eventId = block.event ? block.event->id : "";
    _selection->time = block.time;
}

void TimelineView::updateSelection(const vector<TimeBlock> &blocks) {
    if (!_selection || !(_selection->day == _state.chosenDay)) {
        // start from what is happening now, or what is next
        int index = 0;
        while (isToday() && index + 1 < (int)blocks.size() &&
               blocks[index].time.end <= _state.currentMinute)
            index++;
        select(blocks, index);
        _scrolledRow = nullopt;
        return;
    }
    for (size_t i = 0; i < blocks.size(); i++) {
        const TimeBlock &block = blocks[i];
        if (block.todo == _selection->todo && block.time == _selection->time &&
            (!block.event || block.event->id == _selection->eventId)) {
            selectedIndex = i;
            return;
        }
    }
    // it is gone, so take the one that is in its place
    select(blocks, selectedIndex);
}

bool TimelineView::OnEvent(Event event) {
    // escape is handled outside, by leaving the insert mode
    if (_state.mode == Mode::Insert)
        return _sessionInput->OnEvent(event);

    if (event == Event::h) {
        _state.chosenDay = previousDay(_state.chosenDay);
        return true;
    } else if (event == Event::l) {
        _state.chosenDay = nextDay(_state.chosenDay);
        return true;
    } else if (event == Event::t) {
        _state.chosenDay = _state.today;
        _scrolledRow = nullopt;
        return true;
    }

    vector<TimeBlock> blocks = getBlocks();
    updateSelection(blocks);
    if (event == Event::ArrowDown) {
        scroll(blocks, ROWS_PER_SCROLL);
        return true;
    } else if (event == Event::ArrowUp) {
        scroll(blocks, -ROWS_PER_SCROLL);
        return true;
    }

    // the rest needs a block
    if (blocks.empty())
        return false;
    const TimeBlock &selected = blocks[selectedIndex];

    if (event == Event::j) {
        select(blocks, selectedIndex + 1);
        _scrolledRow = nullopt;
        return true;
    } else if (event == Event::k) {
        select(blocks, selectedIndex - 1);
        _scrolledRow = nullopt;
        return true;
    } else if (selected.event && event == Event::Return) {
        if (!openInBrowser(selected.event->link))
            _state.notification.show(NotificationType::Error,
                                     "Could not open the event");
        return true;
    } else if (selected.event && (event == Event::e || event == Event::d)) {
        _state.notification.show(NotificationType::Error,
                                 "Google events can only be changed in Google");
        return true;
    } else if (event == Event::Return) {
        _onOpen(selected.todo);
        return true;
    } else if (event == Event::e) {
        startEditingSession(selected);
        return true;
    } else if (event == Event::d) {
        removeSession(selected);
        return true;
    }
    return false;
}

void TimelineView::startEditingSession(const TimeBlock &block) {
    editedSession = formatSession({_state.chosenDay, block.time});
    _sessionCursor = editedSession.size();
    _sessionError = "";
    // show what is being edited
    _scrolledRow = nullopt;
    _state.mode = Mode::Insert;
    _state.focusedInput = InputID::TimelineSession;
    _sessionInput->TakeFocus();
}

void TimelineView::saveSession() {
    vector<TimeBlock> blocks = getBlocks();
    updateSelection(blocks);
    if (blocks.empty() || !blocks[selectedIndex].todo) {
        _state.mode = Mode::Normal;
        return;
    }

    // keep the input open when it isn't valid, so that it can be corrected
    optional<vector<Session>> parsed = parseSessions(
        editedSession,
        [&](const string &day) { return parseDateInput(day, _state.today); },
        _state.chosenDay, _sessionError);
    if (!parsed)
        return;
    if (parsed->size() != 1 || !parsed->front().time) {
        _sessionError = "Needs one date and time, such as fri 14:00-15:30";
        return;
    }
    _state.mode = Mode::Normal;

    const TimeBlock &block = blocks[selectedIndex];
    Session before = {_state.chosenDay, block.time}, after = parsed->front();
    vector<Session> sessions = block.todo->sessions;
    replace(sessions.begin(), sessions.end(), before, after);
    setSessions(*block.todo, DateField::Assigned, sessions);

    if (!(after.date == before.date)) {
        _state.notification.show(
            NotificationType::Success,
            "Moved to " + formatShortDate(after.date, _state.today) + " " +
                formatTimeRange(*after.time));
        return;
    }
    // stay on the same block when the order changes
    vector<TimeBlock> updated = getBlocks();
    for (size_t i = 0; i < updated.size(); i++) {
        if (updated[i].todo == block.todo && updated[i].time == *after.time)
            select(updated, i);
    }
}

void TimelineView::removeSession(const TimeBlock &block) {
    vector<Session> sessions = block.todo->sessions;
    Session removed = {_state.chosenDay, block.time};
    sessions.erase(remove(sessions.begin(), sessions.end(), removed),
                   sessions.end());
    setSessions(*block.todo, DateField::Assigned, sessions);
    _state.notification.show(NotificationType::Success,
                             "Removed " + formatTimeRange(block.time) +
                                 " from " + truncate(block.todo->title, 30));
}

void TimelineView::scroll(const vector<TimeBlock> &blocks, int rows) {
    // The view stops at both ends of the day, and so does the middle row.
    // Otherwise, scrolling back would do nothing at first.
    int height = min(contentHeight() - calendarHeight() - 2, ROWS);
    int first = (height - 1) / 2;
    int last = ROWS - height + first;
    int current = max(first, min(scrollRow(blocks), last));
    _scrolledRow = max(first, min(current + rows, last));
}

// the row in the middle, except near the ends of the day
int TimelineView::scrollRow(const vector<TimeBlock> &blocks) const {
    if (_scrolledRow)
        return *_scrolledRow;
    bool isActive = _state.activePanel == PanelID::Timeline;
    if (!blocks.empty() && (isActive || !isToday())) {
        const TimeBlock &block = blocks[selectedIndex];
        // the start matters the most when all of it doesn't fit
        return min((block.firstRow + block.endRow) / 2, block.firstRow + 3);
    }
    // the start of a working day, below the top of the panel
    return isToday() ? currentRow() : 10 * 60 / MINUTES_PER_ROW;
}

string TimelineView::summary(const vector<TimeBlock> &blocks) const {
    string day = isToday() ? "Today"
                           : formatShortDate(_state.chosenDay, _state.today);
    // events don't count as work that was scheduled
    int minutes = 0, events = 0;
    for (const TimeBlock &block : blocks) {
        if (block.event)
            events++;
        else
            minutes += block.time.end - block.time.start;
    }
    // leave out the details when they would cover the title of the panel
    int available = leftPanelWidth() - string_width("╭─┐[2] timeline┌┐┌─╮");
    for (const string &details :
         {minutes > 0  ? formatDuration(minutes) + " scheduled"
          : events > 0 ? to_string(events) + (events == 1 ? " event" : " events")
                       : string("nothing scheduled"),
          minutes > 0  ? formatDuration(minutes)
          : events > 0 ? to_string(events)
                       : string("empty")}) {
        string info = day + " · " + details;
        if (string_width(info) <= available)
            return info;
    }
    return day;
}

// the current time replaces the label of its row
Element TimelineView::hourLabels() {
    Elements labels;
    for (int row = 0; row < ROWS; row++) {
        int minutes = row * MINUTES_PER_ROW;
        if (row == currentRow())
            labels.push_back(text(formatTime(_state.currentMinute) + "▶") |
                             color(theme::ACCENT) | bold);
        else
            labels.push_back(text(minutes % 60 == 0 ? formatTime(minutes) : "") |
                             color(theme::FAINT));
    }
    return vbox(labels) | size(WIDTH, EQUAL, LABEL_WIDTH);
}

// a line at each hour, and at the current time
Element TimelineView::emptyRows(int firstRow, int endRow, int width) {
    Elements rows;
    for (int row = firstRow; row < endRow; row++) {
        if (row == currentRow())
            rows.push_back(text(repeat("─", width)) | color(theme::ACCENT));
        else if (row * MINUTES_PER_ROW % 60 == 0)
            rows.push_back(text(repeat("┈", width)) | color(theme::BORDER));
        else
            rows.push_back(text(string(width, ' ')));
    }
    return vbox(rows);
}

// as much about the session as there is room for, the most important first
Element TimelineView::blockElement(const TimeBlock &block, bool isSelected,
                                   int width) {
    bool isDone = block.todo && block.todo->status == TaskStatus::Done;
    string name = block.event ? block.event->title : block.todo->title;
    // a line below the time, with an icon
    string extra;
    if (block.event && !block.event->location.empty())
        extra = icons::LOCATION + " " + block.event->location;
    else if (block.todo && !isDone && !block.todo->statusNote.empty())
        extra = icons::NOTE + " " + block.todo->statusNote;
    int height = block.endRow - block.firstRow;
    // without the bar, the status of a task and some space at the end
    int titleWidth = width - (block.event ? 2 : 4);
    string time = formatTimeRange(block.time);
    string duration = formatDuration(block.time.end - block.time.start);

    Element title;
    Elements lines;
    if (height == 1 && titleWidth >= (int)time.size() + 8) {
        titleWidth -= time.size() + 1;
        title = hbox({text(truncate(name, titleWidth)) | bold, filler(),
                      text(" " + time + " ") | color(theme::MUTED)}) |
                flex;
    } else {
        title = text(truncate(name, titleWidth)) | bold;
    }
    lines.push_back(block.event
                        ? title
                        : hbox({statusIcon(block.todo->status), title}));
    // the color of an event is the one of its calendar
    Color barColor = isDone ? theme::FAINT : theme::ASSIGNED;
    string calendarName;
    if (block.event) {
        barColor = theme::EVENT;
        for (const CalendarSource &calendar : _state.calendars) {
            if (calendar.id != block.event->calendar)
                continue;
            calendarName = calendar.name;
            barColor = theme::parseColor(calendar.colour).value_or(barColor);
        }
    }
    if (height > 1) {
        // leave out what doesn't fit, where the name matters more than the
        // duration
        string suffix = calendarName.empty() ? "" : " · " + calendarName;
        string details = time + " · " + duration;
        int available = width - 2;
        if (string_width(details + suffix) > available && !suffix.empty())
            details = time;
        if (string_width(details + suffix) > available) {
            suffix = "";
            details = time + " · " + duration;
        }
        if (string_width(details) > available)
            details = time;
        lines.push_back(hbox({text(details) | color(theme::MUTED),
                              text(suffix) | color(barColor)}));
    }
    if (height > 2 && !extra.empty())
        lines.push_back(text(truncate(extra, width - 2)) | color(theme::MUTED));

    Elements bar;
    for (int i = 0; i < height; i++)
        bar.push_back(text("▌"));
    return hbox({vbox(bar) | color(barColor),
                 vbox(lines) | flex}) |
           color(isDone ? theme::FAINT : theme::TEXT) |
           bgcolor(isSelected          ? theme::SELECTION
                   : block.isAlternate ? theme::BLOCK_ALTERNATE
                                       : theme::BLOCK) |
           size(WIDTH, EQUAL, width) | size(HEIGHT, EQUAL, height);
}

// overlapping blocks side by side, all with the same width
Element TimelineView::groupElement(const BlockGroup &group,
                                   const vector<TimeBlock> &blocks, int width) {
    int visible = group.lanes, firstLane = 0;
    if (visible > 1 && width / visible < MIN_LANE_WIDTH) {
        width -= HIDDEN_COUNT_WIDTH;
        visible = max(width / MIN_LANE_WIDTH, 1);
        // move sideways to keep the selected one visible
        for (int i : group.blocks) {
            if (i == selectedIndex)
                firstLane = max(blocks[i].lane - visible + 1, 0);
        }
    }

    Elements lanes;
    int hidden = group.blocks.size();
    for (int lane = firstLane; lane < firstLane + visible; lane++) {
        // the first lanes get what is left over
        int laneWidth =
            width / visible + (lane - firstLane < width % visible ? 1 : 0);
        Elements column;
        int row = group.firstRow;
        for (int i : group.blocks) {
            const TimeBlock &block = blocks[i];
            if (block.lane != lane)
                continue;
            column.push_back(emptyRows(row, block.firstRow, laneWidth));
            bool isSelected = i == selectedIndex &&
                              _state.activePanel == PanelID::Timeline;
            // a gap separates it from the next lane
            bool isLast = lane == group.lanes - 1;
            column.push_back(
                hbox({blockElement(block, isSelected,
                                   isLast ? laneWidth : laneWidth - 1),
                      text(isLast ? "" : " ")}));
            row = block.endRow;
            hidden--;
        }
        column.push_back(emptyRows(row, group.endRow, laneWidth));
        lanes.push_back(vbox(column));
    }
    if (visible < group.lanes)
        lanes.push_back(text(" +" + to_string(hidden)) | bold |
                        color(theme::KEY));
    return hbox(lanes);
}

Element TimelineView::OnRender() {
    vector<TimeBlock> blocks = getBlocks();
    updateSelection(blocks);

    // without the border and the space beside it
    int width = max(leftPanelWidth() - 4 - LABEL_WIDTH, 1);
    Elements day;
    int row = 0;
    for (const BlockGroup &group : groupBlocks(blocks)) {
        day.push_back(emptyRows(row, group.firstRow, width));
        day.push_back(groupElement(group, blocks, width));
        row = group.endRow;
    }
    day.push_back(emptyRows(row, ROWS, width));

    bool isEditing = _state.mode == Mode::Insert &&
                     _state.focusedInput == InputID::TimelineSession;
    Element content = vbox({
        hbox({hourLabels(), vbox(day)}) |
            focusPosition(0, scrollRow(blocks)) | yframe | flex,
        isEditing
            ? inputField("session", _sessionInput->Render(), _sessionError)
            : emptyElement(),
    });
    return panel("[2] timeline", summary(blocks),
                 hbox({text(" "), content | flex, text(" ")}),
                 _state.activePanel == PanelID::Timeline ? theme::ACCENT
                                                         : theme::BORDER);
}

Component CreateTimelineView(AppState &state,
                             function<void(const Todo *)> onOpen) {
    return Make<TimelineView>(state, onOpen);
}
