#include "tasks.hpp"
#include "file.hpp"
#include "taskfile.hpp"
#include "taskstyle.hpp"
#include "widgets.hpp"
#include <algorithm>
#include <filesystem>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>
#include <vector>
using namespace std;
using namespace ftxui;

// only counts the direct subtasks
static string subtaskProgress(const Todo &todo) {
    int done = count_if(
        todo.subtasks.begin(), todo.subtasks.end(),
        [](const Todo &sub) { return sub.status == TaskStatus::Done; });
    return to_string(done) + "/" + to_string(todo.subtasks.size());
}

TaskView::TaskView(AppState &state, string filename)
    : _state(state), _filename(filename),
      _prompt(Make<TextPrompt>(state.mode)) {
    Add(_prompt);

    load();
}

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
    lines.push_back(hbox(
        {keyHint("y", "yes"), text("   "), keyHint("n", "no")}));

    return panel("delete task?", "", padded(vbox(lines)), theme::ERROR) |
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
    countTodos(_state.todos, done, total);
    Element view =
        viewPanel(isDetailView ? "[3] task details" : "[3] tasks",
                  to_string(done) + "/" + to_string(total) + " done", content,
                  _state.activePanel == PanelID::Tasks);

    Todo *todo = selectedTodo();
    if (_state.mode != Mode::Confirm || todo == nullptr)
        return view;
    return dbox({view, deleteConfirmation(*todo) | center});
}

bool TaskView::OnEvent(Event event) {
    switch (_state.mode) {
    case Mode::Normal: {
        if (event == Event::a) {
            startAddingTodo();
            return true;
        } else if (event == Event::j) {
            _selectedIndex = min(_selectedIndex + 1,
                                max((int)getRows().size() - 1, 0));
            return true;
        } else if (event == Event::k) {
            _selectedIndex = max(_selectedIndex - 1, 0);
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
                _state.mode = Mode::Confirm;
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
            _state.mode = Mode::Normal;
        } else if (event == Event::n || event == Event::Escape) {
            _state.mode = Mode::Normal;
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
    vector<Todo> &todos = openTodo() ? openTodo()->subtasks : _state.todos;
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

void TaskView::deleteTodo() {
    Todo *todo = selectedTodo();
    if (todo == nullptr)
        return;
    if (todo == openTodo())
        closeDetails();
    removeTodo(_state.todos, todo);

    // the last row may be gone, so keep the selection on the list
    int lastIndex = (int)getRows().size() - 1;
    _selectedIndex = max(min(_selectedIndex, lastIndex), 0);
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
            [&](const string &day) { return parseDateInput(day, _state.today); },
            _state.chosenDay, error);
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

void TaskView::openDetails() {
    Todo *todo = selectedTodo();
    if (todo == nullptr || todo == openTodo())
        return;
    vector<int> path;
    findPath(_state.todos, todo, path);
    _detailViews.push_back({path, _selectedIndex});
    _state.isDetailOpen = true;
    _selectedIndex = 0;
}

void TaskView::openTask(const Todo *todo) {
    vector<int> path;
    if (!findPath(_state.todos, todo, path))
        return;
    _detailViews = {{path, 0}};
    _state.isDetailOpen = true;
    _selectedIndex = 0;

    // going back selects it in the list, or the parent that it is folded in
    vector<Todo *> chain = openTodoChain();
    vector<Row> rows = getVisibleRows(_state.todos, 1);
    for (size_t i = 0; i < rows.size(); i++) {
        if (find(chain.begin(), chain.end(), rows[i].todo) != chain.end())
            _detailViews.back().previousIndex = i;
    }
}

void TaskView::closeDetails() {
    if (_detailViews.empty())
        return;
    _selectedIndex = _detailViews.back().previousIndex;
    _detailViews.pop_back();
    _state.isDetailOpen = !_detailViews.empty();
}

// the open todo, after all of its parents from the top level down
vector<Todo *> TaskView::openTodoChain() {
    vector<Todo *> chain;
    if (_detailViews.empty())
        return chain;
    vector<Todo> *todos = &_state.todos;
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
        return getVisibleRows(_state.todos, 1);

    vector<Row> rows = {{open, 0}};
    vector<Row> sub = getVisibleRows(open->subtasks, 1);
    rows.insert(rows.end(), sub.begin(), sub.end());
    return rows;
}

Todo *TaskView::selectedTodo() {
    vector<Row> rows = getRows();
    if (_selectedIndex < 0 || _selectedIndex >= (int)rows.size())
        return nullptr;
    return rows[_selectedIndex].todo;
}

// one element per date and per time, so that they can wrap
Elements TaskView::dateElements(const Todo &todo, DateField field) {
    Elements elements;
    vector<Session> sessions = getSessions(todo, field);
    for (size_t i = 0; i < sessions.size(); i++) {
        Color dateTextColor = dateColor(todo, field, _state.today);
        string last = formatShortDate(sessions[i].date, _state.today);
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
            [&](const Session &session) { return !(session.date < _state.today); });
        const Session &shown =
            next == sessions.end() ? sessions.back() : *next;
        string date = formatShortDate(shown.date, _state.today);
        // leave out the weekday to make room for the title
        if (Terminal::Size().dimx < 110)
            date = date.substr(date.find(' ') + 1);
        else if (shown.time)
            date += " " + formatTime(shown.time->start);
        elements.push_back(
            text("  " + dateIcon(todo, field, _state.today) + " " + date) |
            color(dateColor(todo, field, _state.today)));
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

static Color titleColor(const Todo &todo) {
    return titleColor(todo.status == TaskStatus::Done, todo.isPriority);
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
        elements.push_back(detail(dateIcon(todo, field, _state.today),
                                  dateLabel(todo, field, _state.today),
                                  dates.empty() ? none() : hflow(dates),
                                  dateColor(todo, field, _state.today),
                                  isOverdue(todo, field, _state.today)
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
        return emptyMessage("No subtasks yet. Press a to add one");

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
    if (isSelected && _state.activePanel == PanelID::Tasks)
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
        return emptyMessage("No tasks yet. Press a to add one");

    vector<ListItem> items;
    for (int i = 0; i < (int)rows.size(); i++) {
        const Todo &todo = *rows[i].todo;
        bool isOpenTodo = &todo == openTodo();
        items.push_back(
            {.content = isOpenTodo ? taskDetails(todo)
                                   : taskItem(rows[i], i == _selectedIndex),
             .isDone = todo.status == TaskStatus::Done,
             .isPriority = todo.isPriority,
             .canFill = !isOpenTodo,
             .below = isOpenTodo ? subtasksHeader(todo) : nullptr});
    }
    return selectableList(items, _selectedIndex,
                          _state.activePanel == PanelID::Tasks);
}

void TaskView::load() {
    optional<string> content = loadFile(_filename);
    _canSave = content.has_value();
    if (!content) {
        _state.notification.show(NotificationType::Error,
                           "Could not load " + fileName(_filename));
        return;
    }
    // Without a file there are no todos yet, but without its folder they can't
    // be saved either
    error_code error;
    filesystem::path folder = filesystem::path(_filename).parent_path();
    if (!filesystem::is_directory(folder, error)) {
        _state.notification.show(NotificationType::Error,
                           "There is no folder " + folder.string());
        return;
    }
    _state.todos = parseTodos(*content);
    _state.notification.show(NotificationType::Success, "Todos loaded");
}

bool TaskView::save() {
    if (!_canSave) {
        _state.notification.show(NotificationType::Error,
                           "Not saved, since " + fileName(_filename) +
                               " could not be loaded");
        return false;
    }

    bool isWritten = writeFileAtomically(_filename, formatTodos(_state.todos));
    if (isWritten)
        _state.notification.show(NotificationType::Success, "Todos saved");
    else
        _state.notification.show(NotificationType::Error,
                           "Could not save to " + fileName(_filename));
    return isWritten;
}

shared_ptr<TaskView> CreateTaskView(AppState &state, const string &filename) {
    return Make<TaskView>(state, filename);
}
