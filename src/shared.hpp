#pragma once
#include "google.hpp"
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
    TimelineSession,
    DumpItem,
    None
};

// the panel that the keys are for
enum class PanelID { Calendar, Timeline, Tasks, Dump };

struct AppState {
    vector<Todo> todos;
    // the current time, which updateClock() keeps up to date
    Date today;
    int currentMinute = 0; // since midnight
    // the day that the calendar and the timeline show
    Date chosenDay;
    Mode mode;
    InputID focusedInput;
    PanelID activePanel = PanelID::Tasks;
    // whether the task dump is shown in place of the tasks
    bool isDumpShown = false;
    // whether a todo is open in the detail view
    bool isDetailOpen = false;
    bool isHelpOpen = false;
    string filename;
    Notification notification = {};
    // the calendars from calendar.json, for their names and colors
    vector<CalendarSource> calendars = {};
    // from Google Calendar, for the months that have been fetched
    EventsByMonth events = {};
    // what is being done in the background, or empty
    string syncStatus = "";
};

void updateClock(AppState &state);

// The calendar and the timeline share the left half of the screen. These follow
// the size of the terminal.
int contentHeight();
int leftPanelWidth();
int calendarHeight();
