#include "tasks.hpp"
#include "ftxui/dom/elements.hpp"
#include "shared.hpp"
#include <algorithm>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>
#include <vector>

TaskView::TaskView(std::vector<Todo> &todos, Mode &mode, InputID &focusedInput)
    : _todos(todos), _mode(mode), _focusedInput(focusedInput) {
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
};

Element TaskView::OnRender() {
    Element title = text("Tasks") | bold | center;
    Element modeIndicator = text(modeToString(_mode));

    return vbox({title, separatorEmpty(), taskList(visibleRows(_todos, 1)),
                 filler(), _isNewTodo ? _input->Render() : emptyElement(),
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
            selectedIndex =
                min(selectedIndex + 1, (int)visibleRows(_todos, 1).size() - 1);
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
            return true;
        } else if (event == Event::Character(" ")) {
            toggleOpen();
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
        if (_isNewSubtask)
            return _subtaskInput->OnEvent(event);
        if (_isNewTodo)
            return _input->OnEvent(event);
        return ComponentBase::OnEvent(event);
    }
    }
}

void TaskView::createNewSubtask() {
    visibleRows(_todos, 1)[selectedIndex].todo->subtasks.push_back(
        {"[ ] " + newSubtask, false, false, {}});
    newSubtask = "";
    _isNewSubtask = false;
    _mode = Mode::Normal;
};

void TaskView::createNewTodo() {
    _todos.push_back({"[ ] " + newTodo, false, true, {}});
    newTodo = "";
    _isNewTodo = false;
    _mode = Mode::Normal;
};

void TaskView::toggleOpen() {
    if (selectedTodo() == nullptr)
        return;
    if (selectedTodo()->subtasks.size() > 0)
        selectedTodo()->opened = !selectedTodo()->opened;
}

Todo *TaskView::selectedTodo() {
    vector<Row> rows = visibleRows(_todos, 1);
    if (selectedIndex < 0 || selectedIndex >= rows.size())
        return nullptr;
    return rows[selectedIndex].todo;
}

vector<Row> TaskView::visibleRows(vector<Todo> &todos, int depth) {
    vector<Row> rows;
    for (Todo &todo : todos) {
        rows.push_back({&todo, depth});
        if (todo.opened && todo.subtasks.size() > 0) {
            vector<Row> sub = visibleRows(todo.subtasks, depth + 1);
            rows.insert(rows.end(), sub.begin(), sub.end());
        }
    }
    return rows;
}

Element TaskView::taskList(vector<Row> rows) {
    Elements elements;
    for (int i = 0; i < rows.size(); i++) {
        string indentation = string(rows[i].depth * 2, ' ');
        Element openIndicator =
            rows[i].todo->opened ? text(" ● ") : text(" ○ ");
        Element item =
            hflow({text(indentation + rows[i].todo->title), filler(),
                   rows[i].todo->subtasks.size() > 0 ? openIndicator
                                                     : emptyElement()}) |
            flex;
        if (selectedIndex == i) {
            item |= bold;
            item |= borderDashed;
        } else {
            item |= borderEmpty;
        }
        elements.push_back(item);

        // render subtask input
        if (selectedIndex == i && _isNewSubtask) {
            elements.push_back(_subtaskInput->Render());
        }
    }

    return vflow(elements);
}

Component CreateTaskView(AppState &state) {
    return Make<TaskView>(state.todos, state.mode, state.focusedInput);
}
