#include "tasks.hpp"
#include "ftxui/dom/elements.hpp"
#include "shared.hpp"
#include <algorithm>
#include <fstream>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>
#include <vector>

static const TaskStatus ALL_STATUSES[] = {TaskStatus::Todo, TaskStatus::Doing,
                                          TaskStatus::Done};

// checkbox shown before the title, both on screen and in the file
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
        return Color::Cyan;
    case DateField::Target:
        return Color::Yellow;
    default:
        return Color::Magenta;
    }
}

vector<Date> getDates(const Todo &todo, DateField field) {
    if (field == DateField::Assigned)
        return todo.assignedDates;
    const optional<Date> &date =
        field == DateField::Target ? todo.targetDate : todo.dueDate;
    return date ? vector<Date>{*date} : vector<Date>{};
}

bool setDates(Todo &todo, DateField field, vector<Date> dates) {
    sort(dates.begin(), dates.end());
    dates.erase(unique(dates.begin(), dates.end()), dates.end());

    if (field == DateField::Assigned) {
        todo.assignedDates = dates;
        return true;
    }
    if (dates.size() > 1)
        return false;
    optional<Date> &date =
        field == DateField::Target ? todo.targetDate : todo.dueDate;
    date = dates.empty() ? nullopt : optional<Date>(dates[0]);
    return true;
}

// shown before the dates of a field in the file
static string datePrefix(DateField field) {
    return "@" + dateFieldLabel(field) + " ";
}

TaskView::TaskView(std::vector<Todo> &todos, Mode &mode, InputID &focusedInput,
                   string filename, Notification &notification, const tm &today)
    : _todos(todos), _mode(mode), _focusedInput(focusedInput),
      filename(filename), _notification(notification),
      _today(toDate(today)) {
    InputOption newTaskStyle = InputOption::Spacious();
    newTaskStyle.multiline = false;
    newTaskStyle.on_enter = [this]() { createNewTodo(); };
    newTaskStyle.transform =
        inputFocusStyle(mode, focusedInput, InputID::AddTask);
    _input = Input(&newTodo, "Enter a new task...", newTaskStyle);
    Add(_input);

    InputOption newSubtaskStyle = InputOption::Spacious();
    newSubtaskStyle.multiline = false;
    newSubtaskStyle.on_enter = [this]() { createNewSubtask(); };
    newSubtaskStyle.transform =
        inputFocusStyle(mode, focusedInput, InputID::AddSubtask);
    _subtaskInput = Input(&newSubtask, "Enter subtask...", newSubtaskStyle);

    Add(_subtaskInput);

    InputOption noteStyle = InputOption::Spacious();
    noteStyle.multiline = false;
    noteStyle.cursor_position = &_noteCursor;
    noteStyle.on_enter = [this]() { saveNote(); };
    noteStyle.transform =
        inputFocusStyle(mode, focusedInput, InputID::StatusNote);
    _noteInput = Input(&statusNote, "Enter status note...", noteStyle);

    Add(_noteInput);

    InputOption titleStyle = InputOption::Spacious();
    titleStyle.multiline = false;
    titleStyle.cursor_position = &_titleCursor;
    titleStyle.on_enter = [this]() { saveTitle(); };
    titleStyle.transform =
        inputFocusStyle(mode, focusedInput, InputID::EditTask);
    _titleInput = Input(&editedTitle, "Enter task title...", titleStyle);

    Add(_titleInput);

    InputOption datesStyle = InputOption::Spacious();
    datesStyle.multiline = false;
    datesStyle.cursor_position = &_datesCursor;
    datesStyle.on_enter = [this]() { saveDates(); };
    datesStyle.transform =
        inputFocusStyle(mode, focusedInput, InputID::TaskDates);
    _datesInput =
        Input(&editedDates, "DD/MM/YYYY, DD/MM or weekday...", datesStyle);

    Add(_datesInput);

    // load todos
    if (loadFromFile())
        _notification.show(NotificationType::Success, "Todos loaded");
    else
        _notification.show(NotificationType::Error,
                           "Could not load " + this->filename);
};

Element TaskView::OnRender() {
    bool isDetailView = !_detailViews.empty();
    Element title =
        text(isDetailView ? "Task Details" : "Tasks") | bold | center;
    Element modeIndicator = text(modeToString(_mode));

    return vbox({title, separatorEmpty(),
                 isDetailView ? breadcrumbs() : emptyElement(),
                 taskList(getRows()), filler(),
                 _isNewTodo ? _input->Render() : emptyElement(),
                 modeIndicator | borderEmpty}) |
           borderEmpty;
}

bool TaskView::OnEvent(Event event) {
    switch (_mode) {
    case Mode::Normal: {
        if (event == Event::a) {
            _isNewTodo = true;
            _mode = Mode::Insert;
            _input->TakeFocus();
            _focusedInput = InputID::AddTask;
            return true;
        } else if (event == Event::j) {
            selectedIndex = min(selectedIndex + 1, (int)getRows().size() - 1);
            selectedTodo();
            return true;
        } else if (event == Event::k) {
            selectedIndex = max(selectedIndex - 1, 0);
            selectedTodo();
            return true;
        } else if (event == Event::i) {
            _isNewSubtask = true;
            _mode = Mode::Insert;
            _subtaskInput->TakeFocus();
            _focusedInput = InputID::AddSubtask;
            newSubtask = "";
            return true;
        } else if (event == Event::Escape) {
            _isNewSubtask = false;
            _isNewTodo = false;
            _isEditingNote = false;
            _isEditingTitle = false;
            _editingDates = nullopt;
            return true;
        } else if (event == Event::Character(" ")) {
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
        } else if (event == Event::n) {
            startEditingNote();
            return true;
        } else if (event == Event::e) {
            startEditingTitle();
            return true;
        } else if (event == Event::d) {
            deleteTodo();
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
            if (writeToFile(filename, _todos))
                _notification.show(NotificationType::Success, "Todos saved");
            else
                _notification.show(NotificationType::Error,
                                   "Could not save to " + filename);
            return true;
        }
        return false;
    }
    case Mode::Insert: {
        if (event == Event::Escape) {
            if (_input->Focused())
                createNewTodo();
            if (_subtaskInput->Focused())
                createNewSubtask();
        }
        if (_editingDates)
            return _datesInput->OnEvent(event);
        if (_isEditingTitle)
            return _titleInput->OnEvent(event);
        if (_isEditingNote)
            return _noteInput->OnEvent(event);
        if (_isNewSubtask)
            return _subtaskInput->OnEvent(event);
        if (_isNewTodo)
            return _input->OnEvent(event);
        return ComponentBase::OnEvent(event);
    }
    }
}

void TaskView::createNewSubtask() {
    Todo *todo = selectedTodo();
    if (todo != nullptr)
        todo->subtasks.push_back({.title = newSubtask});
    newSubtask = "";
    _isNewSubtask = false;
    _mode = Mode::Normal;
};

void TaskView::createNewTodo() {
    // goes in the list that is shown, which is the subtasks in the detail view
    vector<Todo> &todos = openTodo() ? openTodo()->subtasks : _todos;
    todos.push_back({.title = newTodo, .opened = true});
    newTodo = "";
    _isNewTodo = false;
    _mode = Mode::Normal;
};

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

void TaskView::startEditingNote() {
    Todo *todo = selectedTodo();
    if (todo == nullptr || todo->status == TaskStatus::Done)
        return;
    statusNote = todo->statusNote;
    _noteCursor = statusNote.size();
    _isEditingNote = true;
    _mode = Mode::Insert;
    _noteInput->TakeFocus();
    _focusedInput = InputID::StatusNote;
}

void TaskView::saveNote() {
    Todo *todo = selectedTodo();
    if (todo != nullptr)
        todo->statusNote = statusNote;
    statusNote = "";
    _isEditingNote = false;
    _mode = Mode::Normal;
}

void TaskView::startEditingTitle() {
    Todo *todo = selectedTodo();
    if (todo == nullptr)
        return;
    editedTitle = todo->title;
    _titleCursor = editedTitle.size();
    _isEditingTitle = true;
    _mode = Mode::Insert;
    _titleInput->TakeFocus();
    _focusedInput = InputID::EditTask;
}

void TaskView::saveTitle() {
    Todo *todo = selectedTodo();
    // an empty title keeps the old one, since "d" is for deleting
    if (todo != nullptr && !editedTitle.empty())
        todo->title = editedTitle;
    editedTitle = "";
    _isEditingTitle = false;
    _mode = Mode::Normal;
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
    editedDates = joinDates(getDates(*todo, field));
    _datesCursor = editedDates.size();
    _editingDates = field;
    _mode = Mode::Insert;
    _datesInput->TakeFocus();
    _focusedInput = InputID::TaskDates;
}

void TaskView::saveDates() {
    Todo *todo = selectedTodo();
    if (todo != nullptr && _editingDates) {
        vector<Date> dates;
        for (const string &token : splitDates(editedDates)) {
            optional<Date> date = parseDateInput(token, _today);
            // keep the input open, so that it can be corrected
            if (!date) {
                _notification.show(NotificationType::Error,
                                   "Invalid date: " + token);
                return;
            }
            dates.push_back(*date);
        }
        if (!setDates(*todo, *_editingDates, dates)) {
            _notification.show(NotificationType::Error,
                               "Only one " + dateFieldLabel(*_editingDates) +
                                   " date is allowed");
            return;
        }
    }
    editedDates = "";
    _editingDates = nullopt;
    _mode = Mode::Normal;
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
    selectedIndex = 0;
}

void TaskView::closeDetails() {
    if (_detailViews.empty())
        return;
    selectedIndex = _detailViews.back().previousIndex;
    _detailViews.pop_back();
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
    if (selectedIndex < 0 || selectedIndex >= rows.size())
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

string TaskView::dateLabel(const Todo &todo, DateField field) {
    bool isOverdue = field == DateField::Due && todo.dueDate &&
                     *todo.dueDate < _today && todo.status != TaskStatus::Done;
    return isOverdue ? "overdue" : dateFieldLabel(field);
}

// one element per date, so that they can wrap
Elements TaskView::dateElements(const Todo &todo, DateField field) {
    Elements elements;
    vector<Date> dates = getDates(todo, field);
    for (size_t i = 0; i < dates.size(); i++) {
        string end = i + 1 < dates.size() ? ", " : "  ";
        elements.push_back(text(formatShortDate(dates[i], _today) + end) |
                           color(dateFieldColor(field)));
    }
    return elements;
}

// all the dates that are set, wrapping when they don't fit on one line
Element TaskView::taskDates(const Todo &todo) {
    Elements elements;
    for (DateField field : ALL_DATE_FIELDS) {
        Elements dates = dateElements(todo, field);
        if (dates.empty())
            continue;
        elements.push_back(text(dateLabel(todo, field) + " ") |
                           color(dateFieldColor(field)));
        elements.insert(elements.end(), dates.begin(), dates.end());
    }
    return hflow(elements);
}

// the parents of the open todo, from the top level down
Element TaskView::breadcrumbs() {
    vector<Todo *> chain = openTodoChain();
    Elements elements = {text("Tasks")};
    for (size_t i = 0; i + 1 < chain.size(); i++)
        elements.push_back(text(" › " + chain[i]->title));
    return hbox({text(" "), hflow(elements) | dim | flex});
}

// everything about the open todo, except for its subtasks
Element TaskView::taskDetails(const Todo &todo) {
    auto detail = [](const string &label, Element value) {
        return hbox({text(label) | dim | size(WIDTH, EQUAL, 10), value | flex});
    };
    // a new element each time, since one can only be drawn in one place
    auto none = [] { return text("none") | dim; };

    Elements elements = {
        hbox({text(statusPrefix(todo.status)), paragraph(todo.title) | flex}),
        separatorEmpty(),
    };
    for (DateField field : ALL_DATE_FIELDS) {
        Elements dates = dateElements(todo, field);
        elements.push_back(detail(dateLabel(todo, field),
                                  dates.empty() ? none() : hflow(dates)));
    }
    // same as in the list, the note is hidden while the todo is done
    if (todo.status != TaskStatus::Done) {
        elements.push_back(detail("note", todo.statusNote.empty()
                                              ? none()
                                              : paragraph(todo.statusNote)));
    }
    return vbox(elements);
}

Element TaskView::subtasksHeader(const Todo &todo) {
    if (todo.subtasks.empty())
        return text(" No subtasks yet, press a to add one") | dim;

    int done = count_if(
        todo.subtasks.begin(), todo.subtasks.end(),
        [](const Todo &sub) { return sub.status == TaskStatus::Done; });
    return hbox({text(" Subtasks ") | bold, filler(),
                 text(to_string(done) + "/" + to_string(todo.subtasks.size()) +
                      " done ") |
                     dim});
}

Element TaskView::taskList(vector<Row> rows) {
    Elements elements;
    for (int i = 0; i < rows.size(); i++) {
        const Todo &todo = *rows[i].todo;
        bool isDone = todo.status == TaskStatus::Done;
        bool isOpenTodo = &todo == openTodo();
        bool isEditingNote = selectedIndex == i && _isEditingNote;
        string indentation = string(rows[i].depth * 2, ' ');
        Element openIndicator =
            todo.opened ? text(" ● ") : text(" ○ ");
        Element item =
            hflow({text(indentation + statusPrefix(todo.status) + todo.title),
                   filler(),
                   todo.subtasks.size() > 0 ? openIndicator : emptyElement()}) |
            flex;
        // line the details up with the title, past the checkbox
        string detailIndent = indentation + string(4, ' ');
        Elements details = {item};
        if (!isDone && !todo.statusNote.empty() && !isEditingNote) {
            details.push_back(hbox({text(detailIndent),
                                    paragraph(todo.statusNote) | dim | flex}));
        }
        bool hasDates = !todo.assignedDates.empty() || todo.targetDate ||
                        todo.dueDate;
        if (hasDates) {
            details.push_back(
                hbox({text(detailIndent), taskDates(todo) | flex}));
        }
        if (isOpenTodo)
            item = taskDetails(todo);
        else if (details.size() > 1)
            item = vbox(details);
        if (isDone)
            item |= dim;
        if (selectedIndex == i) {
            item |= bold;
            item |= borderDashed;
            item |= focus;
        } else {
            item |= borderEmpty;
        }
        // the frame below is a row taller than the list, and the last todo would
        // stretch into it, which cuts off its bottom border
        elements.push_back(item | notflex);

        if (isEditingNote) {
            elements.push_back(_noteInput->Render());
        }

        if (selectedIndex == i && _isEditingTitle) {
            elements.push_back(_titleInput->Render());
        }

        if (selectedIndex == i && _editingDates) {
            Element label = text(" " + dateFieldLabel(*_editingDates) + " ") |
                            color(dateFieldColor(*_editingDates));
            elements.push_back(hbox({label, _datesInput->Render() | flex}));
        }

        // render subtask input
        if (selectedIndex == i && _isNewSubtask) {
            elements.push_back(_subtaskInput->Render());
        }

        if (isOpenTodo)
            elements.push_back(subtasksHeader(todo));
    }

    // scroll to keep the selected todo visible when the list is too tall
    return vbox(elements) | yframe | yflex_shrink;
}

// reads a line of dates into the todo. Returns false if it isn't a valid one.
static bool loadDates(Todo &todo, const string &line) {
    for (DateField field : ALL_DATE_FIELDS) {
        string prefix = datePrefix(field);
        if (line.rfind(prefix, 0) != 0)
            continue;

        vector<Date> dates;
        for (const string &token : splitDates(line.substr(prefix.size()))) {
            optional<Date> date = parseDate(token);
            if (!date)
                return false;
            dates.push_back(*date);
        }
        return !dates.empty() && setDates(todo, field, dates);
    }
    return false;
}

bool TaskView::loadFromFile() {
    ifstream file(filename);
    string line;
    Todo *lastTodo = nullptr;

    if (!file.is_open())
        return false;

    while (getline(file, line)) {
        if (line == "\n")
            continue;
        int depth = 0;
        for (int i = 0; i < line.size(); i++) {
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

    return true;
}

// one line per todo, with a leading tab for each level of nesting. A status
// note goes on its own line below, one level deeper and starting with "> ",
// followed by a line for each kind of date that is set, such as "@due "
static void writeTodos(ostream &out, const vector<Todo> &todos, int depth) {
    for (const Todo &todo : todos) {
        out << string(depth, '\t') << statusPrefix(todo.status) << todo.title
            << "\n";
        if (!todo.statusNote.empty())
            out << string(depth + 1, '\t') << "> " << todo.statusNote << "\n";
        for (DateField field : ALL_DATE_FIELDS) {
            vector<Date> dates = getDates(todo, field);
            if (!dates.empty())
                out << string(depth + 1, '\t') << datePrefix(field)
                    << joinDates(dates) << "\n";
        }
        writeTodos(out, todo.subtasks, depth + 1);
    }
}

bool writeToFile(const string &filename, const vector<Todo> &todos) {
    ofstream file(filename);
    if (!file.is_open())
        return false;

    writeTodos(file, todos, 0);
    file.close();
    return !file.fail();
}

Component CreateTaskView(AppState &state) {
    return Make<TaskView>(state.todos, state.mode, state.focusedInput,
                          state.filename, state.notification, state.today);
}
