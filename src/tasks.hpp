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
    // independent of the status, so it is kept when the todo is done
    bool isPriority = false;
    // kept when the todo is done, but only shown while it isn't
    std::string statusNote = "";
    bool opened = false;
    std::vector<Todo> subtasks = {};
    // when to work on it, in order and without duplicates
    std::vector<Session> sessions = {};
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

class TaskView : public ftxui::ComponentBase {
  public:
    TaskView(std::vector<Todo> &todos, Mode &mode, InputID &focusedInput,
             const PanelID &activePanel, bool &isDetailOpen, string filename, Notification &notification, const Date &today,
             const Date &chosenDay);
    Element OnRender() override;
    bool OnEvent(Event event) override;
    // opens any todo in the detail view, even when its parents are folded
    void openTask(const Todo *todo);

    vector<Todo> &_todos;

  private:
    string newTodo = "", newSubtask = "", statusNote = "", editedTitle = "",
           editedDates = "";
    // why the edited dates can't be saved, or empty
    string _datesError = "";
    string _datesPlaceholder = "";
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
    Notification &_notification;
    const Date &_today;
    // for times that are entered without a date
    const Date &_chosenDay;

    Component _input, _subtaskInput, _noteInput, _titleInput, _datesInput;

    Element openInput();
    Element deleteConfirmation(const Todo &todo);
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
    void togglePriority();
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
string dateFieldIcon(DateField field);
// the same as above, except for a due date that has passed
bool isOverdue(const Todo &todo, DateField field, const Date &today);
string dateLabel(const Todo &todo, DateField field, const Date &today);
Color dateColor(const Todo &todo, DateField field, const Date &today);
string dateIcon(const Todo &todo, DateField field, const Date &today);
// Only assigned dates can have times, and more than one session
vector<Session> getSessions(const Todo &todo, DateField field);
// the days of the sessions, without duplicates
vector<Date> getDates(const Todo &todo, DateField field);
// replaces the sessions of a field, where none clears it. Returns false if the
// field can't hold them.
bool setSessions(Todo &todo, DateField field, vector<Session> sessions);
Element statusIcon(TaskStatus status);

shared_ptr<TaskView> CreateTaskView(AppState &state);

bool writeToFile(const string &filename, const vector<Todo> &todos);
vector<Row> getVisibleRows(vector<Todo> &todos, int depth);
