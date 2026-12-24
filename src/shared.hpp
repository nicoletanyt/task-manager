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

struct AppState {
    vector<Todo> todos;
    tm &today;
    Mode mode;
    InputID focusedInput;
    // whether a todo is open in the detail view
    bool isDetailOpen = false;
    bool isHelpOpen = false;
    string filename;
    Notification notification = {};
};
