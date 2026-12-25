#include "tasks.hpp"
#include "file.hpp"
#include "ftxui/dom/elements.hpp"
#include "shared.hpp"
#include "theme.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/dom/elements.hpp>
#include <sstream>
#include <string>
#include <vector>

static const TaskStatus ALL_STATUSES[] = {TaskStatus::Todo, TaskStatus::Doing,
                                          TaskStatus::Done};

// checkbox before the title in the file
static string statusPrefix(TaskStatus status) {
    switch (status) {
    case TaskStatus::Doing:
        return "[~] ";
    case TaskStatus::Done:
        return "[x] ";
    default:
        return "[ ] ";
    }
}

Element statusIcon(TaskStatus status) {
    switch (status) {
    case TaskStatus::Doing:
        return text("◐ ") | color(theme::DOING);
    case TaskStatus::Done:
        return text("✓ ") | color(theme::SUCCESS);
    default:
        return text("○ ") | color(theme::MUTED);
    }
}

static bool isBlank(const string &value) {
    return value.find_first_not_of(" \t") == string::npos;
}

// counts the todos and all of their subtasks
static void countTodos(const vector<Todo> &todos, int &done, int &total) {
    for (const Todo &todo : todos) {
        total++;
        if (todo.status == TaskStatus::Done)
            done++;
        countTodos(todo.subtasks, done, total);
    }
}

// only counts the direct subtasks
static string subtaskProgress(const Todo &todo) {
    int done = count_if(
        todo.subtasks.begin(), todo.subtasks.end(),
        [](const Todo &sub) { return sub.status == TaskStatus::Done; });
    return to_string(done) + "/" + to_string(todo.subtasks.size());
}

string dateFieldLabel(DateField field) {
    switch (field) {
    case DateField::Assigned:
        return "assigned";
    case DateField::Target:
        return "target";
    default:
        return "due";
    }
}

Color dateFieldColor(DateField field) {
    switch (field) {
    case DateField::Assigned:
        return theme::ASSIGNED;
    case DateField::Target:
        return theme::TARGET;
    default:
        return theme::DUE;
    }
}

string dateFieldIcon(DateField field) {
    switch (field) {
    case DateField::Assigned:
        return icons::ASSIGNED;
    case DateField::Target:
        return icons::TARGET;
    default:
        return icons::DUE;
    }
}

vector<Session> getSessions(const Todo &todo, DateField field) {
    if (field == DateField::Assigned)
        return todo.sessions;
    const optional<Date> &date =
        field == DateField::Target ? todo.targetDate : todo.dueDate;
    return date ? vector<Session>{{*date}} : vector<Session>{};
}

vector<Date> getDates(const Todo &todo, DateField field) {
    vector<Date> dates;
    for (const Session &session : getSessions(todo, field))
        dates.push_back(session.date);
    // the sessions are in order already
    dates.erase(unique(dates.begin(), dates.end()), dates.end());
    return dates;
}

bool setSessions(Todo &todo, DateField field, vector<Session> sessions) {
    sort(sessions.begin(), sessions.end());
    sessions.erase(unique(sessions.begin(), sessions.end()), sessions.end());

    if (field == DateField::Assigned) {
        todo.sessions = sessions;
        return true;
    }
    if (sessions.size() > 1 || (!sessions.empty() && sessions[0].time))
        return false;
    optional<Date> &date =
        field == DateField::Target ? todo.targetDate : todo.dueDate;
    date = sessions.empty() ? nullopt : optional<Date>(sessions[0].date);
    return true;
}

// on its own line in the file, below a todo with priority
static const string PRIORITY_LINE = "@priority";

// shown before the dates of a field in the file
static string datePrefix(DateField field) {
    return "@" + dateFieldLabel(field) + " ";
}

TaskView::TaskView(std::vector<Todo> &todos, Mode &mode,
                   const PanelID &activePanel, bool &isDetailOpen,
                   string filename, Notification &notification,
                   const Date &today, const Date &chosenDay)
    : _todos(todos), _mode(mode), _activePanel(activePanel),
      _isDetailOpen(isDetailOpen), filename(filename),
      _notification(notification), _today(today), _chosenDay(chosenDay),
      _prompt(Make<TextPrompt>(mode)) {
    Add(_prompt);

    // load todos
    if (loadFromFile())
        _notification.show(NotificationType::Success, "Todos loaded");
    else
        _notification.show(NotificationType::Error,
                           "Could not load " + this->filename);
};

// asks before deleting, since the subtasks are deleted too
Element TaskView::deleteConfirmation(const Todo &todo) {
    int done = 0, total = 0;
    countTodos(todo.subtasks, done, total);

    Elements lines = {paragraph(todo.title) | bold};
    if (total > 0)
        lines.push_back(text("and its " + to_string(total) +
                             (total == 1 ? " subtask" : " subtasks")) |
                        color(theme::MUTED));
    lines.push_back(separatorEmpty());
    lines.push_back(hbox({text("y") | color(theme::KEY), text(" yes   "),
                          text("n") | color(theme::KEY), text(" no")}) |
                    color(theme::MUTED));

    return panel("delete task?", "",
                 hbox({text(" "), vbox(lines) | flex, text(" ")}),
                 theme::ERROR) |
           size(WIDTH, GREATER_THAN, 24) | size(WIDTH, LESS_THAN, 50) |
           clear_under;
}

Element TaskView::OnRender() {
    bool isDetailView = !_detailViews.empty();

    Element content = vbox({
        isDetailView ? breadcrumbs() : emptyElement(),
        taskList(getRows()),
        filler(),
        // always below the list, where the selected todo shows what it is for
        _prompt->isOpen() ? vbox({separatorEmpty(), _prompt->Render()})
                          : emptyElement(),
    });

    int done = 0, total = 0;
    countTodos(_todos, done, total);
    Element view = panel(
        isDetailView ? "[3] task details" : "[3] tasks",
        to_string(done) + "/" + to_string(total) + " done",
        hbox({text(" "), content | flex, text(" ")}),
        _activePanel == PanelID::Tasks ? theme::ACCENT : theme::BORDER);

    Todo *todo = selectedTodo();
    if (_mode != Mode::Confirm || todo == nullptr)
        return view;
    return dbox({view, deleteConfirmation(*todo) | center});
}

bool TaskView::OnEvent(Event event) {
    switch (_mode) {
    case Mode::Normal: {
        if (event == Event::a) {
            startAddingTodo();
            return true;
        } else if (event == Event::j) {
            selectedIndex = min(selectedIndex + 1,
                                max((int)getRows().size() - 1, 0));
            selectedTodo();
            return true;
        } else if (event == Event::k) {
            selectedIndex = max(selectedIndex - 1, 0);
            selectedTodo();
            return true;
        } else if (event == Event::i) {
            startAddingSubtask();
            return true;
        } else if (event == Event::Return) {
            toggleOpen();
            return true;
        } else if (event == Event::Character("]")) {
            openDetails();
            return true;
        } else if (event == Event::Character("[")) {
            closeDetails();
            return true;
        } else if (event == Event::x) {
            cycleStatus();
            return true;
        } else if (event == Event::p) {
            togglePriority();
            return true;
        } else if (event == Event::n) {
            startEditingNote();
            return true;
        } else if (event == Event::e) {
            startEditingTitle();
            return true;
        } else if (event == Event::d) {
            if (selectedTodo() != nullptr)
                _mode = Mode::Confirm;
            return true;
        } else if (event == Event::A) {
            startEditingDates(DateField::Assigned);
            return true;
        } else if (event == Event::T) {
            startEditingDates(DateField::Target);
            return true;
        } else if (event == Event::D) {
            startEditingDates(DateField::Due);
            return true;
        } else if (event == Event::w) {
            save();
            return true;
        }
        return false;
    }
    case Mode::Confirm: {
        if (event == Event::y) {
            deleteTodo();
            _mode = Mode::Normal;
        } else if (event == Event::n || event == Event::Escape) {
            _mode = Mode::Normal;
        }
        // the other keys do nothing until it is answered
        return true;
    }
    case Mode::Insert:
        return _prompt->OnEvent(event);
    }
    return false;
}

void TaskView::startAddingSubtask() {
    if (selectedTodo() == nullptr)
        return;
    _prompt->open({.label = "new subtask",
                   .placeholder = "What needs doing?",
                   .onSubmit = [this] { createNewSubtask(); }});
}

void TaskView::createNewSubtask() {
    Todo *todo = selectedTodo();
    if (todo != nullptr && !isBlank(_prompt->text())) {
        todo->subtasks.push_back({.title = _prompt->text()});
        // so that the new one is visible
        todo->opened = true;
    }
    _prompt->close();
}

void TaskView::startAddingTodo() {
    _prompt->open({.label = "new task",
                   .placeholder = "What needs doing?",
                   .onSubmit = [this] { createNewTodo(); }});
}

void TaskView::createNewTodo() {
    // goes in the list that is shown, which is the subtasks in the detail view
    vector<Todo> &todos = openTodo() ? openTodo()->subtasks : _todos;
    if (!isBlank(_prompt->text()))
        todos.push_back({.title = _prompt->text(), .opened = true});
    _prompt->close();
}

void TaskView::toggleOpen() {
    // the subtasks of the open todo are always shown
    if (selectedTodo() == nullptr || selectedTodo() == openTodo())
        return;
    if (selectedTodo()->subtasks.size() > 0)
        selectedTodo()->opened = !selectedTodo()->opened;
}

void TaskView::cycleStatus() {
    Todo *todo = selectedTodo();
    if (todo == nullptr)
        return;
    switch (todo->status) {
    case TaskStatus::Todo:
        todo->status = TaskStatus::Doing;
        break;
    case TaskStatus::Doing:
        todo->status = TaskStatus::Done;
        break;
    case TaskStatus::Done:
        todo->status = TaskStatus::Todo;
        break;
    }
}

void TaskView::togglePriority() {
    Todo *todo = selectedTodo();
    if (todo != nullptr)
        todo->isPriority = !todo->isPriority;
}

void TaskView::startEditingNote() {
    Todo *todo = selectedTodo();
    if (todo == nullptr || todo->status == TaskStatus::Done)
        return;
    _prompt->open({.label = "note",
                   .placeholder = "How is it going?",
                   .text = todo->statusNote,
                   .onSubmit = [this] { saveNote(); }});
}

void TaskView::saveNote() {
    Todo *todo = selectedTodo();
    if (todo != nullptr)
        todo->statusNote = _prompt->text();
    _prompt->close();
}

void TaskView::startEditingTitle() {
    Todo *todo = selectedTodo();
    if (todo == nullptr)
        return;
    _prompt->open({.label = "title",
                   .placeholder = "What needs doing?",
                   .text = todo->title,
                   .onSubmit = [this] { saveTitle(); }});
}

void TaskView::saveTitle() {
    Todo *todo = selectedTodo();
    // an empty title keeps the old one, since "d" is for deleting
    if (todo != nullptr && !isBlank(_prompt->text()))
        todo->title = _prompt->text();
    _prompt->close();
}

// removes the target and its subtasks, wherever it is nested
static bool removeTodo(vector<Todo> &todos, const Todo *target) {
    for (size_t i = 0; i < todos.size(); i++) {
        if (&todos[i] == target) {
            todos.erase(todos.begin() + i);
            return true;
        }
        if (removeTodo(todos[i].subtasks, target))
            return true;
    }
    return false;
}

void TaskView::deleteTodo() {
    Todo *todo = selectedTodo();
    if (todo == nullptr)
        return;
    if (todo == openTodo())
        closeDetails();
    removeTodo(_todos, todo);

    // the last row may be gone, so keep the selection on the list
    int lastIndex = (int)getRows().size() - 1;
    selectedIndex = max(min(selectedIndex, lastIndex), 0);
}

void TaskView::startEditingDates(DateField field) {
    Todo *todo = selectedTodo();
    if (todo == nullptr)
        return;
    _prompt->open({.label = dateFieldLabel(field),
                   .placeholder = field == DateField::Assigned
                                      ? "30/12 14:00-15:30, fri 9-10, 02/01"
                                      : "DD/MM/YYYY, DD/MM or weekday",
                   .text = joinSessions(getSessions(*todo, field)),
                   .onSubmit = [this, field] { saveDates(field); }});
}

void TaskView::saveDates(DateField field) {
    if (Todo *todo = selectedTodo()) {
        string error;
        optional<vector<Session>> sessions = parseSessions(
            _prompt->text(),
            [&](const string &day) { return parseDateInput(day, _today); },
            _chosenDay, error);
        if (sessions && !setSessions(*todo, field, *sessions))
            error = "Only one " + dateFieldLabel(field) +
                    " date is allowed, without a time";
        // keep it open, so that it can be corrected
        if (!error.empty()) {
            _prompt->setError(error);
            return;
        }
    }
    _prompt->close();
}

// finds the index at each level of nesting that leads to the target
static bool findPath(const vector<Todo> &todos, const Todo *target,
                     vector<int> &path) {
    for (size_t i = 0; i < todos.size(); i++) {
        path.push_back(i);
        if (&todos[i] == target || findPath(todos[i].subtasks, target, path))
            return true;
        path.pop_back();
    }
    return false;
}

void TaskView::openDetails() {
    Todo *todo = selectedTodo();
    if (todo == nullptr || todo == openTodo())
        return;
    vector<int> path;
    findPath(_todos, todo, path);
    _detailViews.push_back({path, selectedIndex});
    _isDetailOpen = true;
    selectedIndex = 0;
}

void TaskView::openTask(const Todo *todo) {
    vector<int> path;
    if (!findPath(_todos, todo, path))
        return;
    _detailViews = {{path, 0}};
    _isDetailOpen = true;
    selectedIndex = 0;

    // going back selects it in the list, or the parent that it is folded in
    vector<Todo *> chain = openTodoChain();
    vector<Row> rows = getVisibleRows(_todos, 1);
    for (size_t i = 0; i < rows.size(); i++) {
        if (find(chain.begin(), chain.end(), rows[i].todo) != chain.end())
            _detailViews.back().previousIndex = i;
    }
}

void TaskView::closeDetails() {
    if (_detailViews.empty())
        return;
    selectedIndex = _detailViews.back().previousIndex;
    _detailViews.pop_back();
    _isDetailOpen = !_detailViews.empty();
}

// the open todo, after all of its parents from the top level down
vector<Todo *> TaskView::openTodoChain() {
    vector<Todo *> chain;
    if (_detailViews.empty())
        return chain;
    vector<Todo> *todos = &_todos;
    for (int index : _detailViews.back().path) {
        chain.push_back(&(*todos)[index]);
        todos = &chain.back()->subtasks;
    }
    return chain;
}

Todo *TaskView::openTodo() {
    vector<Todo *> chain = openTodoChain();
    return chain.empty() ? nullptr : chain.back();
}

// the rows that can be selected. In the detail view, these are the open todo
// and then its subtasks.
vector<Row> TaskView::getRows() {
    Todo *open = openTodo();
    if (open == nullptr)
        return getVisibleRows(_todos, 1);

    vector<Row> rows = {{open, 0}};
    vector<Row> sub = getVisibleRows(open->subtasks, 1);
    rows.insert(rows.end(), sub.begin(), sub.end());
    return rows;
}

Todo *TaskView::selectedTodo() {
    vector<Row> rows = getRows();
    if (selectedIndex < 0 || selectedIndex >= (int)rows.size())
        return nullptr;
    return rows[selectedIndex].todo;
}

vector<Row> getVisibleRows(vector<Todo> &todos, int depth) {
    vector<Row> rows;
    for (Todo &todo : todos) {
        rows.push_back({&todo, depth});
        if (todo.opened && todo.subtasks.size() > 0) {
            vector<Row> sub = getVisibleRows(todo.subtasks, depth + 1);
            rows.insert(rows.end(), sub.begin(), sub.end());
        }
    }
    return rows;
}

bool isOverdue(const Todo &todo, DateField field, const Date &today) {
    return field == DateField::Due && todo.dueDate && *todo.dueDate < today &&
           todo.status != TaskStatus::Done;
}

string dateLabel(const Todo &todo, DateField field, const Date &today) {
    return isOverdue(todo, field, today) ? "overdue" : dateFieldLabel(field);
}

Color dateColor(const Todo &todo, DateField field, const Date &today) {
    return isOverdue(todo, field, today) ? theme::ERROR : dateFieldColor(field);
}

string dateIcon(const Todo &todo, DateField field, const Date &today) {
    return isOverdue(todo, field, today) ? icons::OVERDUE
                                         : dateFieldIcon(field);
}

// one element per date and per time, so that they can wrap
Elements TaskView::dateElements(const Todo &todo, DateField field) {
    Elements elements;
    vector<Session> sessions = getSessions(todo, field);
    for (size_t i = 0; i < sessions.size(); i++) {
        Color dateTextColor = dateColor(todo, field, _today);
        string last = formatShortDate(sessions[i].date, _today);
        if (sessions[i].time) {
            elements.push_back(text(last + " ") | color(dateTextColor));
            last = formatTimeRange(*sessions[i].time);
        }
        string end = i + 1 < sessions.size() ? ", " : "  ";
        elements.push_back(text(last + end) | color(dateTextColor));
    }
    return elements;
}

// shown at the end of a row: the progress of its subtasks, and only its most
// important date, with an icon to save space. The detail view has all of them,
// and says what each one is.
Element TaskView::taskSummary(const Todo &todo) {
    Elements elements;
    if (!todo.subtasks.empty())
        elements.push_back(text("  " + subtaskProgress(todo)) |
                           color(theme::MUTED));

    if (todo.status == TaskStatus::Done)
        return hbox(elements);

    for (DateField field :
         {DateField::Due, DateField::Target, DateField::Assigned}) {
        vector<Session> sessions = getSessions(todo, field);
        if (sessions.empty())
            continue;
        // the next day it is assigned to, or the last one when all have passed
        auto next = find_if(
            sessions.begin(), sessions.end(),
            [&](const Session &session) { return !(session.date < _today); });
        const Session &shown =
            next == sessions.end() ? sessions.back() : *next;
        string date = formatShortDate(shown.date, _today);
        // leave out the weekday to make room for the title
        if (Terminal::Size().dimx < 110)
            date = date.substr(date.find(' ') + 1);
        else if (shown.time)
            date += " " + formatTime(shown.time->start);
        elements.push_back(
            text("  " + dateIcon(todo, field, _today) + " " + date) |
            color(dateColor(todo, field, _today)));
        break;
    }
    return hbox(elements);
}

// the parents of the open todo, from the top level down
Element TaskView::breadcrumbs() {
    vector<Todo *> chain = openTodoChain();
    Elements elements = {text("Tasks")};
    for (size_t i = 0; i + 1 < chain.size(); i++)
        elements.push_back(text(" › " + chain[i]->title));
    return hbox({text(" "), hflow(elements) | color(theme::MUTED) | flex});
}

// done todos are always faint, whether they have priority or not
static Color titleColor(const Todo &todo) {
    if (todo.status == TaskStatus::Done)
        return theme::FAINT;
    return todo.isPriority ? theme::PRIORITY : theme::TEXT;
}

// everything about the open todo, except for its subtasks
Element TaskView::taskDetails(const Todo &todo) {
    auto detail = [](const string &icon, const string &label, Element value,
                     Color iconColor, Color labelColor = theme::MUTED) {
        return hbox({text(icon + " ") | color(iconColor),
                     text(label) | color(labelColor) | size(WIDTH, EQUAL, 10),
                     value | flex});
    };
    // a new element each time, since one can only be drawn in one place
    auto none = [] { return text("none") | color(theme::FAINT); };
    bool isDone = todo.status == TaskStatus::Done;

    Elements elements = {
        hbox({statusIcon(todo.status),
              paragraph(todo.title) | bold |
                  color(titleColor(todo)) | flex}),
        separatorEmpty(),
    };

    for (DateField field : ALL_DATE_FIELDS) {
        Elements dates = dateElements(todo, field);
        elements.push_back(detail(dateIcon(todo, field, _today),
                                  dateLabel(todo, field, _today),
                                  dates.empty() ? none() : hflow(dates),
                                  dateColor(todo, field, _today),
                                  isOverdue(todo, field, _today)
                                      ? theme::ERROR
                                      : theme::MUTED));
    }

    if (!isDone) {
        // same as in the list, the note is hidden while the todo is done
        elements.push_back(detail(icons::NOTE, "note",
                                  todo.statusNote.empty()
                                      ? none()
                                      : paragraph(todo.statusNote),
                                  theme::MUTED));
    }
    return vbox(elements);
}

Element TaskView::subtasksHeader(const Todo &todo) {
    if (todo.subtasks.empty())
        return text(" No subtasks yet. Press a to add one") |
               color(theme::FAINT);

    return hbox({text(" Subtasks ") | bold, filler(),
                 text(subtaskProgress(todo) + " done ") | color(theme::MUTED)});
}

// a todo in the list, with its note below
Element TaskView::taskItem(const Row &row, bool isSelected) {
    const Todo &todo = *row.todo;
    bool isDone = todo.status == TaskStatus::Done;
    string indentation = string((row.depth - 1) * 2, ' ');
    string arrow = todo.subtasks.empty() ? "  " : todo.opened ? "▾ " : "▸ ";
    Element title =
        paragraph(todo.title) | color(titleColor(todo));
    if (isSelected && _activePanel == PanelID::Tasks)
        title |= bold;

    Elements lines = {hbox({text(indentation + arrow) | color(theme::MUTED),
                            statusIcon(todo.status), title | flex,
                            taskSummary(todo)})};
    if (!isDone && !todo.statusNote.empty()) {
        // lines up with the title, past the arrow and the status
        lines.push_back(
            hbox({text(indentation + string(4, ' ') + icons::NOTE + " "),
                  paragraph(todo.statusNote) | flex}) |
            color(theme::MUTED));
    }
    return vbox(lines);
}

Element TaskView::taskList(const vector<Row> &rows) {
    if (rows.empty())
        return text(" No tasks yet. Press a to add one") | color(theme::FAINT);

    // There is one blank line between todos. The box around the selected one is
    // drawn on the lines above and below it, so that nothing moves.
    Elements elements;
    bool needsGap = true;
    for (int i = 0; i < (int)rows.size(); i++) {
        const Todo &todo = *rows[i].todo;
        bool isOpenTodo = &todo == openTodo();
        bool isSelected = selectedIndex == i;
        Element item = isOpenTodo ? taskDetails(todo)
                                  : taskItem(rows[i], isSelected);
        // the edge takes the place of the padding, so that nothing moves
        Element edge = todo.isPriority
                           ? separatorCharacter("▌") | color(titleColor(todo))
                           : text(" ");
        item = hbox({edge, item | flex, text(" ")});
        if (todo.isPriority && todo.status != TaskStatus::Done && !isOpenTodo)
            item |= bgcolor(theme::PRIORITY_FILL);
        if (isSelected) {
            item |= borderStyled(DASHED, _activePanel == PanelID::Tasks
                                             ? theme::TEXT
                                             : theme::BORDER);
            item |= focus;
        } else {
            if (needsGap)
                elements.push_back(separatorEmpty());
            item = hbox({text(" "), item | flex, text(" ")});
        }
        // the frame below is a row taller than the list, and the last todo would
        // stretch into it, which cuts off its bottom border
        elements.push_back(item | notflex);
        needsGap = !isSelected;

        if (isOpenTodo) {
            if (needsGap)
                elements.push_back(separatorEmpty());
            elements.push_back(subtasksHeader(todo));
            needsGap = true;
        }
    }
    if (needsGap)
        elements.push_back(separatorEmpty());

    // scroll to keep the selected todo visible when the list is too tall
    return vbox(elements) | yframe | yflex_shrink;
}

// reads a line of dates into the todo. Returns false if it isn't a valid one.
static bool loadDates(Todo &todo, const string &line) {
    for (DateField field : ALL_DATE_FIELDS) {
        string prefix = datePrefix(field);
        if (line.rfind(prefix, 0) != 0)
            continue;

        string error;
        optional<vector<Session>> sessions = parseSessions(
            line.substr(prefix.size()), parseDate, nullopt, error);
        return sessions && !sessions->empty() &&
               setSessions(todo, field, *sessions);
    }
    return false;
}

bool TaskView::loadFromFile() {
    ifstream file(filename);
    string line;
    Todo *lastTodo = nullptr;

    if (!file.is_open()) {
        // there is nothing to lose when there is no file yet
        error_code error;
        _canSave = !filesystem::exists(filename, error) && !error;
        return false;
    }

    while (getline(file, line)) {
        if (line == "\n")
            continue;
        int depth = 0;
        for (int i = 0; i < (int)line.size(); i++) {
            if (line[i] != '\t') {
                depth = i + 1;
                break;
            }
        }
        if (depth == 0)
            continue;

        line = line.substr(depth - 1, line.size());

        // a note belongs to the todo above it
        if (lastTodo != nullptr && line.rfind("> ", 0) == 0) {
            lastTodo->statusNote = line.substr(2);
            continue;
        }

        if (lastTodo != nullptr && line == PRIORITY_LINE) {
            lastTodo->isPriority = true;
            continue;
        }

        // so do its dates. Invalid ones load as a plain title below, so that
        // they are visible and don't get lost on the next save
        if (lastTodo != nullptr && loadDates(*lastTodo, line))
            continue;

        // lines without a checkbox are plain titles that are still to do
        Todo todo = {.title = line};
        for (TaskStatus status : ALL_STATUSES) {
            string prefix = statusPrefix(status);
            if (line.rfind(prefix, 0) == 0) {
                todo.status = status;
                todo.title = line.substr(prefix.size());
                break;
            }
        }

        // walk down the last todo of each level to find the parent
        vector<Todo> *siblings = &_todos;
        for (int i = 0; i < depth - 1 && !siblings->empty(); i++) {
            siblings = &siblings->back().subtasks;
        }
        siblings->push_back(todo);
        lastTodo = &siblings->back();
    }

    _canSave = !file.bad();
    return _canSave;
}

// one line per todo, with a leading tab for each level of nesting. A status
// note goes on its own line below, one level deeper and starting with "> ",
// followed by one for its priority and a line for each kind of date that is set, such as "@due "
static void writeTodos(ostream &out, const vector<Todo> &todos, int depth) {
    for (const Todo &todo : todos) {
        out << string(depth, '\t') << statusPrefix(todo.status) << todo.title
            << "\n";
        if (!todo.statusNote.empty())
            out << string(depth + 1, '\t') << "> " << todo.statusNote << "\n";
        if (todo.isPriority)
            out << string(depth + 1, '\t') << PRIORITY_LINE << "\n";
        for (DateField field : ALL_DATE_FIELDS) {
            vector<Session> sessions = getSessions(todo, field);
            if (!sessions.empty())
                out << string(depth + 1, '\t') << datePrefix(field)
                    << joinSessions(sessions) << "\n";
        }
        writeTodos(out, todo.subtasks, depth + 1);
    }
}

bool TaskView::save() {
    if (!_canSave) {
        _notification.show(NotificationType::Error,
                           "Not saved, since " + filename +
                               " could not be loaded");
        return false;
    }

    ostringstream content;
    writeTodos(content, _todos, 0);
    bool isWritten = writeFileAtomically(filename, content.str());
    if (isWritten)
        _notification.show(NotificationType::Success, "Todos saved");
    else
        _notification.show(NotificationType::Error,
                           "Could not save to " + filename);
    return isWritten;
}

shared_ptr<TaskView> CreateTaskView(AppState &state) {
    return Make<TaskView>(state.todos, state.mode, state.activePanel,
                          state.isDetailOpen, state.filename,
                          state.notification, state.today, state.chosenDay);
}
