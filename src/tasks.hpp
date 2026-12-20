#include <ftxui/component/app.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/event.hpp>
#include <string>
using namespace ftxui;
#pragma once

struct Todo {
    std::string title;
    bool completed;
};

class TaskView : public ftxui::ComponentBase {
  public:
    TaskView(std::vector<Todo> &todos) : _todos(todos) {};

    Element OnRender() override;
    bool OnEvent(Event event) override;

  private:
    Element taskList();
    std::vector<Todo> &_todos;
    void createNewTodo();
};

Component CreateTaskView(std::vector<Todo> &todos);
