#pragma once

#include <ftxui/component/app.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <string>
#include <vector>
using namespace ftxui;
using namespace std;

enum class Mode;
enum class InputID;
struct AppState;

struct Todo {
    std::string title;
    bool completed;
    bool opened;
    std::vector<Todo> subtasks;
};

struct Row {
    Todo *todo;
    int depth;
};

class TaskView : public ftxui::ComponentBase {
  public:
    TaskView(std::vector<Todo> &todos, Mode &mode, InputID &focusedInput);
    Element OnRender() override;
    bool OnEvent(Event event) override;

  private:
    vector<Todo> &_todos;
    vector<Row> visibleRows(vector<Todo> &todos, int depth);
    string newTodo = "", newSubtask = "";
    bool _isNewTodo = false;
    bool _isNewSubtask = false;
    Mode &_mode;
    InputID &_focusedInput;
    int selectedIndex = 0;

    Component _input, _subtaskInput;

    Element taskList(vector<Row> rows);
    Component newTaskInput();
    Todo *selectedTodo();

    void createNewTodo();
    void createNewSubtask();
    void toggleOpen();
};

Component CreateTaskView(AppState &state);
