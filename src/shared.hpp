#pragma once
#include "notification.hpp"
#include "tasks.hpp"
#include <string>
#include <vector>
using namespace std;

enum class Mode { Normal, Insert };
string modeToString(Mode mode);

enum class InputID {
    AddTask,
    AddSubtask,
    EditTask,
    StatusNote,
    TaskDates,
    CalendarSearch,
    None
};

// the panel that the keys are for
enum class PanelID { Calendar, Tasks };

struct AppState {
    vector<Todo> todos;
    tm &today;
    Mode mode;
    InputID focusedInput;
    PanelID activePanel = PanelID::Tasks;
    // whether a todo is open in the detail view
    bool isDetailOpen = false;
    bool isHelpOpen = false;
    // whether it asks what to do about a todo file that something else changed
    bool isFileChangedOpen = false;
    string filename;
    Notification notification = {};
};
