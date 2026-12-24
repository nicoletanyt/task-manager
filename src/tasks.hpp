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
struct Notification;

enum class TaskStatus { Todo, Doing, Done };

struct Todo {
    std::string title;
    TaskStatus status = TaskStatus::Todo;
    // kept when the todo is done, but only shown while it isn't
    std::string statusNote = "";
    bool opened = false;
    std::vector<Todo> subtasks = {};
};

struct Row {
    Todo *todo;
    int depth;
};

class TaskView : public ftxui::ComponentBase {
  public:
    TaskView(std::vector<Todo> &todos, Mode &mode, InputID &focusedInput,
             string filename, Notification &notification);
    Element OnRender() override;
    bool OnEvent(Event event) override;

    vector<Todo> &_todos;

  private:
    string newTodo = "", newSubtask = "", statusNote = "", editedTitle = "";
    bool _isNewTodo = false;
    bool _isNewSubtask = false;
    bool _isEditingNote = false;
    bool _isEditingTitle = false;
    int _noteCursor = 0, _titleCursor = 0;
    Mode &_mode;
    InputID &_focusedInput;
    int selectedIndex = 0;
    string filename;
    Notification &_notification;

    Component _input, _subtaskInput, _noteInput, _titleInput;

    Element taskList(vector<Row> rows);
    Component newTaskInput();
    Todo *selectedTodo();

    void createNewTodo();
    void createNewSubtask();
    void toggleOpen();
    void cycleStatus();
    void startEditingNote();
    void saveNote();
    void startEditingTitle();
    void saveTitle();
    void deleteTodo();

    bool loadFromFile();
};

Component CreateTaskView(AppState &state);

bool writeToFile(const string &filename, const vector<Todo> &todos);
vector<Row> getVisibleRows(vector<Todo> &todos, int depth);
