#pragma once

#include "date.hpp"
#include <ftxui/component/app.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <memory>
#include <optional>
#include <string>
#include <vector>
using namespace ftxui;
using namespace std;

enum class Mode;
enum class InputID;
enum class PanelID;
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

// a todo that is open in the detail view
struct DetailView {
    // the index at each level of nesting, which stays valid when todos move
    vector<int> path;
    // what to select again when going back
    int previousIndex;
};

enum class SaveResult {
    Saved,
    // nothing was written, and there are no unsaved edits to lose by reloading
    ChangedOnDisk,
    // the same, but there are unsaved edits too
    Conflict,
    Failed
};

class TaskView : public ftxui::ComponentBase {
  public:
    TaskView(std::vector<Todo> &todos, Mode &mode, InputID &focusedInput,
             const PanelID &activePanel, bool &isDetailOpen, string filename, Notification &notification, const tm &today);
    Element OnRender() override;
    bool OnEvent(Event event) override;

    // doesn't write if the file changed since it was last loaded or saved, such
    // as when another computer synced it
    SaveResult save();
    // These settle a changed file. What they discard goes to a backup first,
    // and they return false without discarding anything if that fails.
    bool reload();
    bool overwrite();

    vector<Todo> &_todos;

  private:
    string newTodo = "", newSubtask = "", statusNote = "", editedTitle = "",
           editedDates = "";
    // why the edited dates can't be saved, or empty
    string _datesError = "";
    bool _isNewTodo = false;
    bool _isNewSubtask = false;
    bool _isEditingNote = false;
    bool _isEditingTitle = false;
    int _noteCursor = 0, _titleCursor = 0, _datesCursor = 0;
    optional<DateField> _editingDates;
    Mode &_mode;
    InputID &_focusedInput;
    const PanelID &_activePanel;
    bool &_isDetailOpen;
    int selectedIndex = 0;
    // the last one is shown, and the list of all todos when it is empty
    vector<DetailView> _detailViews;
    string filename;
    // what the file contained when it was last loaded or saved, or nothing if
    // it didn't exist
    optional<string> _fileContents;
    // the todos at that time, which can be formatted differently in the file
    string _savedTodos = "";
    Notification &_notification;
    const Date _today;

    Component _input, _subtaskInput, _noteInput, _titleInput, _datesInput;

    Element openInput();
    Element taskList(const vector<Row> &rows);
    Elements dateElements(const Todo &todo, DateField field);
    Element taskSummary(const Todo &todo);
    Element taskItem(const Row &row, bool isSelected);
    Element breadcrumbs();
    Element taskDetails(const Todo &todo);
    Element subtasksHeader(const Todo &todo);
    vector<Row> getRows();
    Todo *selectedTodo();
    vector<Todo *> openTodoChain();
    Todo *openTodo();
    void openDetails();
    void closeDetails();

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

    void loadTodos(const string &contents);
    bool writeTodosToFile();
};

string dateFieldLabel(DateField field);
Color dateFieldColor(DateField field);
string dateFieldIcon(DateField field);
// the same as above, except for a due date that has passed
bool isOverdue(const Todo &todo, DateField field, const Date &today);
string dateLabel(const Todo &todo, DateField field, const Date &today);
Color dateColor(const Todo &todo, DateField field, const Date &today);
string dateIcon(const Todo &todo, DateField field, const Date &today);
vector<Date> getDates(const Todo &todo, DateField field);
// replaces the dates of a field, where no dates clears it. Returns false if the
// field can't hold that many.
bool setDates(Todo &todo, DateField field, vector<Date> dates);

shared_ptr<TaskView> CreateTaskView(AppState &state);

vector<Row> getVisibleRows(vector<Todo> &todos, int depth);
