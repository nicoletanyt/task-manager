#pragma once
#include "notification.hpp"
#include "tasks.hpp"
#include <ftxui/component/component_options.hpp>
#include <functional>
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
    string filename;
    Notification notification = {};
};

function<Element(InputState)> inputFocusStyle(Mode &mode, InputID &focused,
                                              InputID self);
