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
    TaskView(std::vector<Todo> &todos, Mode &mode, InputID &focusedInput,
             string filename);
    Element OnRender() override;
    bool OnEvent(Event event) override;

    vector<Todo> &_todos;

  private:
    string newTodo = "", newSubtask = "";
    bool _isNewTodo = false;
    bool _isNewSubtask = false;
    Mode &_mode;
    InputID &_focusedInput;
    int selectedIndex = 0;
    string filename;

    Component _input, _subtaskInput;

    Element taskList(vector<Row> rows);
    Component newTaskInput();
    Todo *selectedTodo();

    void createNewTodo();
    void createNewSubtask();
    void toggleOpen();

    bool loadFromFile();
};

Component CreateTaskView(AppState &state);

bool writeToFile(const string &filename, const vector<Todo> &todos);
vector<Row> getVisibleRows(vector<Todo> &todos, int depth);
