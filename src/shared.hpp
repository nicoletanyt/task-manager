#pragma once
#include "google.hpp"
#include "notification.hpp"
#include "todo.hpp"
#include <string>
#include <vector>

// Confirm is while waiting for a yes or no
enum class Mode { Normal, Insert, Confirm };
std::string modeToString(Mode mode);

// the panel that the keys are for
// in the order of their number keys
enum class PanelID { Calendar, Timeline, Tasks, Today, Dump };

struct AppState {
    std::vector<Todo> todos;
    // the current time, which updateClock() keeps up to date
    Date today = {};
    int currentMinute = 0; // since midnight
    // the day that the calendar and the timeline show
    Date chosenDay = {};
    Mode mode;
    PanelID activePanel = PanelID::Tasks;
    // the one that is shown in the right half: the tasks, today or the dump
    PanelID rightPanel = PanelID::Tasks;
    // how many items of the task dump aren't done
    int dumpItemsLeft = 0;
    // whether a todo is open in the detail view
    bool isDetailOpen = false;
    bool isHelpOpen = false;
    // whether the last key was the first g of gg, which any other key cancels
    bool isAfterG = false;
    Notification notification = {};
    // the calendars from calendar.json, for their names and colors
    std::vector<CalendarSource> calendars = {};
    // from Google Calendar, for the months that have been fetched
    EventsByMonth events = {};
    // what is being done in the background, or empty
    std::string syncStatus = "";
};

void updateClock(AppState &state);

// The calendar and the timeline share the left half of the screen. These follow
// the size of the terminal.
int contentHeight();
int leftPanelWidth();
int rightPanelWidth();
int calendarHeight();
