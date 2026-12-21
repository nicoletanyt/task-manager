#pragma once

#include "shared.hpp"
#include <ftxui/component/app.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <string>
using namespace ftxui;

struct Todo {
    std::string title;
    bool completed;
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
    };

    Element OnRender() override;
    bool OnEvent(Event event) override;

  private:
    std::vector<Todo> &_todos;
    std::string newTodo = "";
    bool _isNewTodo = false;
    Mode &_mode;

    Component _input;

    Element taskList();
    Component newTaskInput();
    void createNewTodo();
};

Component CreateTaskView(std::vector<Todo> &todos, Mode &mode);
