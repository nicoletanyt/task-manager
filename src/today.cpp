#include "today.hpp"
#include "listkeys.hpp"
#include "righttabs.hpp"
#include "taskstyle.hpp"
#include "widgets.hpp"
#include <algorithm>
#include <sstream>
using namespace std;
using namespace ftxui;

TodayView::TodayView(AppState &state, function<void(const Todo *)> onOpen)
    : _state(state), _onOpen(onOpen) {}

// also keeps the selection on the list, since it can change from anywhere else
vector<TodayRow> TodayView::getRows() {
    vector<TodayRow> rows = getTodayRows(_state.todos, _state.today);
    _selectedIndex = max(min(_selectedIndex, (int)rows.size() - 1), 0);
    return rows;
}

// the times, or else why it is for today
static Element rowDetails(const TodayRow &row, const Date &today) {
    Elements elements;
    for (const TimeRange &time : row.times)
        elements.push_back(text("  " + formatTimeRange(time)) |
                           color(dateFieldColor(DateField::Assigned)));
    if (!elements.empty())
        return vbox(elements);

    for (DateField field :
         {DateField::Due, DateField::Target, DateField::Assigned}) {
        if (isOnDay(*row.todo, field, today))
            elements.push_back(text("  " + dateFieldIcon(field) + " " +
                                    dateFieldLabel(field)) |
                               color(dateFieldColor(field)));
    }
    return hbox(elements);
}

Element TodayView::rowElement(const TodayRow &row, bool isSelected) {
    // one element per word, so that the parent wraps together with the title
    Elements words;
    auto addWords = [&](const string &value, Decorator style) {
        stringstream stream(value);
        string word;
        while (stream >> word)
            words.push_back(text(word) | style);
    };
    Decorator titleStyle = color(titleColor(false, row.todo->isPriority));
    if (isSelected && _state.activePanel == PanelID::Today)
        titleStyle = titleStyle | bold;
    addWords(row.todo->title, titleStyle);
    if (row.parent != nullptr)
        addWords("‹ " + row.parent->title, color(theme::MUTED));

    return hbox({statusIcon(row.todo->status),
                 flexbox(words, FlexboxConfig().SetGap(1, 0)) | flex,
                 rowDetails(row, _state.today)});
}

Element TodayView::OnRender() {
    vector<TodayRow> rows = getRows();
    vector<ListItem> items;
    for (int i = 0; i < (int)rows.size(); i++) {
        bool isScheduled = !rows[i].times.empty();
        // the scheduled ones are first
        bool isFirst = i == 0 || isScheduled != !rows[i - 1].times.empty();
        items.push_back(
            {.content = rowElement(rows[i], i == _selectedIndex),
             .isPriority = rows[i].todo->isPriority,
             .above = isFirst ? text(isScheduled ? " Scheduled" : " Any time") |
                                    bold
                              : nullptr});
    }
    return rightPanel(
        _state, to_string(rows.size()) + " left",
        vbox({rows.empty() ? emptyMessage("Nothing for today")
                           : selectableList(items, _selectedIndex,
                                            _state.activePanel ==
                                                PanelID::Today),
              filler()}));
}

bool TodayView::OnEvent(Event event) {
    vector<TodayRow> rows = getRows();
    if (rows.empty())
        return false;
    if (moveSelection(_state, event, rows.size(), _selectedIndex))
        return true;

    Todo &selected = *rows[_selectedIndex].todo;
    if (event == Event::Return) {
        _onOpen(&selected);
    } else if (event == Event::x) {
        cycleStatus(selected);
    } else if (event == Event::p) {
        selected.isPriority = !selected.isPriority;
    } else if (event == Event::y) {
        copyTitle(_state, selected.title);
    } else {
        return false;
    }
    return true;
}

void TodayView::cycleStatus(Todo &todo) {
    todo.status = nextStatus(todo.status);
    // say which one it was, since it is gone from the list
    if (todo.status == TaskStatus::Done)
        _state.notification.show(NotificationType::Success,
                                 "Done: " + truncate(todo.title, 30));
}

Component CreateTodayView(AppState &state,
                          function<void(const Todo *)> onOpen) {
    return Make<TodayView>(state, onOpen);
}
