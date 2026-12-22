#pragma once

#include "shared.hpp"
#include <ftxui/component/app.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <string>
#include <vector>
using namespace ftxui;

struct Todo {
    std::string title;
    bool completed;
    bool opened;
    vector<Todo> subtasks;
};

struct Row {
    Todo *todo;
    int depth;
};

class TaskView : public ftxui::ComponentBase {
  public:
    TaskView(std::vector<Todo> &todos, Mode &mode)
        : _todos(todos), _mode(mode) {
        InputOption style = InputOption::Spacious();
        style.multiline = false;
        style.on_enter = [this]() { createNewTodo(); };
        _input = Input(&newTodo, "Enter a new task...", style);
        Add(_input);

        _subtaskInput = Input(
            &newSubtask, "Enter subtask...",
            {.multiline = false, .on_enter = [this]() { createNewSubtask(); }});
        Add(_subtaskInput);
    };

    Element OnRender() override;
    bool OnEvent(Event event) override;

  private:
    vector<Todo> &_todos;
    vector<Row> visibleRows(vector<Todo> &todos, int depth);
    string newTodo = "", newSubtask = "";
    bool _isNewTodo = false;
    bool _isNewSubtask = false;
    Mode &_mode;
    int selectedIndex = 0;

    Component _input, _subtaskInput;

    Element taskList(vector<Row> rows);
    Component newTaskInput();
    Todo *selectedTodo();

    void createNewTodo();
    void createNewSubtask();
    void toggleOpen();
};

Component CreateTaskView(std::vector<Todo> &todos, Mode &mode);
