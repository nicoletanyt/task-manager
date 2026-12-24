#pragma once
#include "notification.hpp"
#include "tasks.hpp"
#include <string>
#include <vector>
using namespace std;

// Confirm is while waiting for a yes or no
enum class Mode { Normal, Insert, Confirm };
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
    string filename;
    Notification notification = {};
};
