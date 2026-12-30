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

// a todo that is open in the detail view
struct DetailView {
    // the index at each level of nesting, which stays valid when todos move
    std::vector<int> path;
    // what to select again when going back
    int previousIndex;
};

class TaskView : public ftxui::ComponentBase {
  public:
    TaskView(AppState &state, std::string filename);
    ftxui::Element OnRender() override;
    bool OnEvent(ftxui::Event event) override;
    // opens any todo in the detail view, even when its parents are folded
    void openTask(const Todo *todo);
    // Shows whether it worked. Fails without writing anything when there is a
    // file that couldn't be read, so that it is never replaced.
    bool save();

  private:
    AppState &_state;
    std::string _filename;
    // false when there is a file that can't be read
    bool _canSave = false;
    int _selectedIndex = 0;
    // the last one is shown, and the list of all todos when it is empty
    std::vector<DetailView> _detailViews;

    // for everything that is typed
    std::shared_ptr<TextPrompt> _prompt;

    ftxui::Element taskList(const std::vector<Row> &rows);
    ftxui::Elements dateElements(const Todo &todo, DateField field);
    ftxui::Element taskSummary(const Todo &todo);
    ftxui::Element taskItem(const Row &row, bool isSelected);
    ftxui::Element breadcrumbs();
    ftxui::Element taskDetails(const Todo &todo);
    ftxui::Element subtasksHeader(const Todo &todo);
    std::vector<Row> getRows();
    Todo *selectedTodo();
    std::vector<Todo *> openTodoChain();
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
    void keepSelectionOnList();
    void indentTodo();
    void unindentTodo();
    bool selectTodo(const Todo *todo);
    void startEditingDates(DateField field);
    void saveDates(DateField field);

    void load();
};

std::shared_ptr<TaskView> CreateTaskView(AppState &state,
                                         const std::string &filename);
