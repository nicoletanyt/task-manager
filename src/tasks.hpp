#pragma once

#include "shared.hpp"
#include "textprompt.hpp"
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

// a todo that is open in the detail view
struct DetailView {
    // the index at each level of nesting, which stays valid when todos move
    vector<int> path;
    // what to select again when going back
    int previousIndex;
};

class TaskView : public ftxui::ComponentBase {
  public:
    TaskView(std::vector<Todo> &todos, Mode &mode, const PanelID &activePanel,
             bool &isDetailOpen, string filename, Notification &notification,
             const Date &today, const Date &chosenDay);
    Element OnRender() override;
    bool OnEvent(Event event) override;
    // opens any todo in the detail view, even when its parents are folded
    void openTask(const Todo *todo);
    // Shows whether it worked. Fails without writing anything when there is a
    // file that couldn't be read, so that it is never replaced.
    bool save();

  private:
    vector<Todo> &_todos;
    Mode &_mode;
    const PanelID &_activePanel;
    bool &_isDetailOpen;
    int selectedIndex = 0;
    // the last one is shown, and the list of all todos when it is empty
    vector<DetailView> _detailViews;
    string filename;
    // false when there is a file that can't be read
    bool _canSave = false;
    Notification &_notification;
    const Date &_today;
    // for times that are entered without a date
    const Date &_chosenDay;

    // for everything that is typed
    shared_ptr<TextPrompt> _prompt;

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

    void startAddingTodo();
    void createNewTodo();
    void startAddingSubtask();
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
    void saveDates(DateField field);

    void load();
};

shared_ptr<TaskView> CreateTaskView(AppState &state);
