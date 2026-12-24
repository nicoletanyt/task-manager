#include "tasks.hpp"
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

static Element statusIcon(TaskStatus status) {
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

// reads the whole file, or nothing if it doesn't exist. Returns false if it is
// there but can't be read.
static bool readFile(const string &filename, optional<string> &contents) {
    contents = nullopt;
    error_code error;
    filesystem::file_status status = filesystem::status(filename, error);
    if (status.type() == filesystem::file_type::not_found)
        return true;
    if (error || filesystem::is_directory(status))
        return false;

    ifstream file(filename, ios::binary);
    if (!file.is_open())
        return false;
    string read((istreambuf_iterator<char>(file)), istreambuf_iterator<char>());
    if (file.bad())
        return false;
    contents = read;
    return true;
}

static bool writeFile(const string &filename, const string &contents) {
    ofstream file(filename, ios::binary);
    if (!file.is_open())
        return false;
    file << contents;
    file.close();
    return !file.fail();
}

static string backupPath(const string &filename) {
    return filesystem::path(filename)
        .replace_filename("todo.backup.txt")
        .string();
}

// the name of a copy that Dropbox made because two computers saved at the same
// time, or empty
static string findConflictedCopy(const string &filename) {
    filesystem::path path(filename);
    filesystem::path folder = path.has_parent_path() ? path.parent_path() : ".";
    error_code error;
    filesystem::directory_iterator it(folder, error), end;
    while (!error && it != end) {
        string name = it->path().filename().string();
        if (name.rfind(path.stem().string(), 0) == 0 &&
            name.find("conflicted copy") != string::npos)
            return name;
        it.increment(error);
    }
    return "";
}

TaskView::TaskView(std::vector<Todo> &todos, Mode &mode, InputID &focusedInput,
                   const PanelID &activePanel, bool &isDetailOpen,
                   string filename,
                   Notification &notification, const tm &today)
    : _todos(todos), _mode(mode), _focusedInput(focusedInput),
      _activePanel(activePanel), _isDetailOpen(isDetailOpen), filename(filename), _notification(notification),
      _today(toDate(today)) {
    _input = Input(&newTodo, "What needs doing?",
                   inputOption([this]() { createNewTodo(); }));

    _subtaskInput = Input(&newSubtask, "What needs doing?",
                          inputOption([this]() { createNewSubtask(); }));

    InputOption noteOption = inputOption([this]() { saveNote(); });
    noteOption.cursor_position = &_noteCursor;
    _noteInput = Input(&statusNote, "How is it going?", noteOption);

    InputOption titleOption = inputOption([this]() { saveTitle(); });
    titleOption.cursor_position = &_titleCursor;
    _titleInput = Input(&editedTitle, "What needs doing?", titleOption);

    InputOption datesOption = inputOption([this]() { saveDates(); });
    datesOption.cursor_position = &_datesCursor;
    datesOption.on_change = [this]() { _datesError = ""; };
    _datesInput =
        Input(&editedDates, "DD/MM/YYYY, DD/MM or weekday", datesOption);

    // a container is needed for any of them to take the focus, not just the
    // first one. Without the focus, an input doesn't show its cursor.
    Add(Container::Vertical(
        {_input, _subtaskInput, _noteInput, _titleInput, _datesInput}));

    // load todos
    optional<string> contents;
    if (!readFile(this->filename, contents)) {
        _notification.show(NotificationType::Error,
                           "Could not load " + this->filename);
    } else if (!contents) {
        _notification.show(NotificationType::Success,
                           "Starting a new list in " + this->filename);
    } else {
        loadTodos(*contents);
        _notification.show(NotificationType::Success, "Todos loaded");
    }

    string conflictedCopy = findConflictedCopy(this->filename);
    if (!conflictedCopy.empty())
        _notification.show(NotificationType::Error,
                           "Some todos may only be in " + conflictedCopy);
};

// the input that is being typed in, or null
Element TaskView::openInput() {
    if (_isNewTodo)
        return inputField("new task", _input->Render());
    if (_isNewSubtask)
        return inputField("new subtask", _subtaskInput->Render());
    if (_isEditingTitle)
        return inputField("title", _titleInput->Render());
    if (_isEditingNote)
        return inputField("note", _noteInput->Render());
    if (_editingDates)
        return inputField(dateFieldLabel(*_editingDates),
                          _datesInput->Render(), _datesError);
    return nullptr;
}

Element TaskView::OnRender() {
    bool isDetailView = !_detailViews.empty();

    // always below the list, where the selected todo shows what it is for
    Element input = openInput();

    Element content = vbox({
        isDetailView ? breadcrumbs() : emptyElement(),
        taskList(getRows()),
        filler(),
        input ? vbox({separatorEmpty(), input}) : emptyElement(),
    });

    int done = 0, total = 0;
    countTodos(_todos, done, total);
    return panel(isDetailView ? "task details" : "tasks",
                 to_string(done) + "/" + to_string(total) + " done",
                 hbox({text(" "), content | flex, text(" ")}),
                 _activePanel == PanelID::Tasks ? theme::ACCENT
                                                : theme::BORDER);
}

bool TaskView::OnEvent(Event event) {
    switch (_mode) {
    case Mode::Normal: {
        if (event == Event::a) {
            _isNewTodo = true;
            newTodo = "";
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
            if (selectedTodo() == nullptr)
                return true;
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
    if (todo != nullptr && !isBlank(newSubtask)) {
        todo->subtasks.push_back({.title = newSubtask});
        // so that the new one is visible
        todo->opened = true;
    }
    newSubtask = "";
    _isNewSubtask = false;
    _mode = Mode::Normal;
};

void TaskView::createNewTodo() {
    // goes in the list that is shown, which is the subtasks in the detail view
    vector<Todo> &todos = openTodo() ? openTodo()->subtasks : _todos;
    if (!isBlank(newTodo))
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
    if (todo != nullptr && !isBlank(editedTitle))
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
    _datesError = "";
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
                _datesError =
                    "Not a date: " + token + ". Try 30/12 or fri";
                return;
            }
            dates.push_back(*date);
        }
        if (!setDates(*todo, *_editingDates, dates)) {
            _datesError = "Only one " + dateFieldLabel(*_editingDates) +
                          " date is allowed";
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
    _isDetailOpen = true;
    selectedIndex = 0;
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

// one element per date, so that they can wrap
Elements TaskView::dateElements(const Todo &todo, DateField field) {
    Elements elements;
    vector<Date> dates = getDates(todo, field);
    for (size_t i = 0; i < dates.size(); i++) {
        string end = i + 1 < dates.size() ? ", " : "  ";
        elements.push_back(text(formatShortDate(dates[i], _today) + end) |
                           color(dateColor(todo, field, _today)));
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
        vector<Date> dates = getDates(todo, field);
        if (dates.empty())
            continue;
        // the next day it is assigned to, or the last one when all have passed
        auto next = find_if(dates.begin(), dates.end(),
                            [&](const Date &date) { return !(date < _today); });
        string date = formatShortDate(next == dates.end() ? dates.back() : *next,
                                      _today);
        // leave out the weekday to make room for the title
        if (Terminal::Size().dimx < 110)
            date = date.substr(date.find(' ') + 1);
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
                  color(isDone ? theme::FAINT : theme::TEXT) | flex}),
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
        paragraph(todo.title) | color(isDone ? theme::FAINT : theme::TEXT);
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
    for (int i = 0; i < rows.size(); i++) {
        const Todo &todo = *rows[i].todo;
        bool isOpenTodo = &todo == openTodo();
        bool isSelected = selectedIndex == i;
        Element item = isOpenTodo ? taskDetails(todo)
                                  : taskItem(rows[i], isSelected);
        item = hbox({text(" "), item | flex, text(" ")});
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

static string todosToString(const vector<Todo> &todos) {
    ostringstream out;
    writeTodos(out, todos, 0);
    return out.str();
}

// replaces all the todos with the ones in the contents of a file
void TaskView::loadTodos(const string &contents) {
    istringstream file(contents);
    string line;
    Todo *lastTodo = nullptr;

    _todos.clear();
    // the paths may lead to other todos now, or to none
    _detailViews.clear();
    _isDetailOpen = false;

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

    _fileContents = contents;
    _savedTodos = todosToString(_todos);
    int lastIndex = (int)getRows().size() - 1;
    selectedIndex = max(min(selectedIndex, lastIndex), 0);
}

bool TaskView::writeTodosToFile() {
    string contents = todosToString(_todos);
    if (!writeFile(filename, contents))
        return false;
    _fileContents = contents;
    _savedTodos = contents;
    return true;
}

SaveResult TaskView::save() {
    optional<string> contents;
    if (!readFile(filename, contents))
        return SaveResult::Failed;

    // a file that is gone has nothing to lose, so it is written again
    string todos = todosToString(_todos);
    if (contents && contents != _fileContents && *contents != todos)
        return todos == _savedTodos ? SaveResult::ChangedOnDisk
                                    : SaveResult::Conflict;
    return writeTodosToFile() ? SaveResult::Saved : SaveResult::Failed;
}

bool TaskView::reload() {
    optional<string> contents;
    if (!readFile(filename, contents) || !contents)
        return false;

    string todos = todosToString(_todos);
    if (todos != _savedTodos && !writeFile(backupPath(filename), todos))
        return false;
    loadTodos(*contents);
    return true;
}

bool TaskView::overwrite() {
    // read again, since it may have changed while the prompt was open
    optional<string> contents;
    if (!readFile(filename, contents))
        return false;
    if (contents && !writeFile(backupPath(filename), *contents))
        return false;
    return writeTodosToFile();
}

shared_ptr<TaskView> CreateTaskView(AppState &state) {
    return Make<TaskView>(state.todos, state.mode, state.focusedInput,
                          state.activePanel, state.isDetailOpen, state.filename, state.notification, state.today);
}
