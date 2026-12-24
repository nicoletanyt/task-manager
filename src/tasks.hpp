#pragma once

#include "date.hpp"
#include <ftxui/component/app.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <optional>
#include <string>
#include <vector>
using namespace ftxui;
using namespace std;

enum class Mode;
enum class InputID;
struct AppState;
struct Notification;

enum class TaskStatus { Todo, Doing, Done };

enum class DateField { Assigned, Target, Due };
const DateField ALL_DATE_FIELDS[] = {DateField::Assigned, DateField::Target,
                                     DateField::Due};

struct Todo {
    std::string title;
    TaskStatus status = TaskStatus::Todo;
    // kept when the todo is done, but only shown while it isn't
    std::string statusNote = "";
    bool opened = false;
    std::vector<Todo> subtasks = {};
    // days planned for working on it, in order and without duplicates
    std::vector<Date> assignedDates = {};
    // personal deadline, ideally before the due date
    std::optional<Date> targetDate = std::nullopt;
    std::optional<Date> dueDate = std::nullopt;
};

struct Row {
    Todo *todo;
    int depth;
};

class TaskView : public ftxui::ComponentBase {
  public:
    TaskView(std::vector<Todo> &todos, Mode &mode, InputID &focusedInput,
             string filename, Notification &notification, const tm &today);
    Element OnRender() override;
    bool OnEvent(Event event) override;

    vector<Todo> &_todos;

  private:
    string newTodo = "", newSubtask = "", statusNote = "", editedTitle = "",
           editedDates = "";
    bool _isNewTodo = false;
    bool _isNewSubtask = false;
    bool _isEditingNote = false;
    bool _isEditingTitle = false;
    int _noteCursor = 0, _titleCursor = 0, _datesCursor = 0;
    optional<DateField> _editingDates;
    Mode &_mode;
    InputID &_focusedInput;
    int selectedIndex = 0;
    string filename;
    Notification &_notification;
    const Date _today;

    Component _input, _subtaskInput, _noteInput, _titleInput, _datesInput;

    Element taskList(vector<Row> rows);
    Element taskDates(const Todo &todo);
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
    void startEditingDates(DateField field);
    void saveDates();

    bool loadFromFile();
};

string dateFieldLabel(DateField field);
Color dateFieldColor(DateField field);
vector<Date> getDates(const Todo &todo, DateField field);
// replaces the dates of a field, where no dates clears it. Returns false if the
// field can't hold that many.
bool setDates(Todo &todo, DateField field, vector<Date> dates);

Component CreateTaskView(AppState &state);

bool writeToFile(const string &filename, const vector<Todo> &todos);
vector<Row> getVisibleRows(vector<Todo> &todos, int depth);
