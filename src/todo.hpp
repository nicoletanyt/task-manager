#pragma once

#include "date.hpp"
#include <optional>
#include <string>
#include <utility>
#include <vector>

// The tasks themselves, without anything about how they are drawn or saved.

enum class TaskStatus { Todo, Doing, Done };
// goes back to the first one after the last
TaskStatus nextStatus(TaskStatus status);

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

// an item of the task dump
struct DumpItem {
    std::string title;
    bool isDone = false;
    // kept when the item is done, the same as for todos
    bool isPriority = false;
    std::vector<DumpItem> subtasks = {};
};

struct Row {
    Todo *todo;
    int depth;
};

// a todo that is left for today
struct TodayRow {
    Todo *todo;
    // what it is a subtask of, if anything
    const Todo *parent;
    // the times it is scheduled for today, in order
    std::vector<TimeRange> times;
};

bool isBlank(const std::string &value);

std::string dateFieldLabel(DateField field);
// whether it is a due date that has passed
bool isOverdue(const Todo &todo, DateField field, const Date &today);
// Only assigned dates can have times, and more than one session
std::vector<Session> getSessions(const Todo &todo, DateField field);
// the days of the sessions, without duplicates
std::vector<Date> getDates(const Todo &todo, DateField field);
// whether any date of this kind is on the day
bool isOnDay(const Todo &todo, DateField field, const Date &day);
// replaces the sessions of a field, where none clears it. Returns false if the
// field can't hold them.
bool setSessions(Todo &todo, DateField field, std::vector<Session> sessions);

// adds the number of todos and all of their subtasks
void countTodos(const std::vector<Todo> &todos, int &done, int &total);
// the todos in order, without the ones that are folded
std::vector<Row> getVisibleRows(std::vector<Todo> &todos, int depth);
// The todos that aren't done and have any kind of date on this day, also when
// they are folded. First the ones with a time, by when they start.
std::vector<TodayRow> getTodayRows(std::vector<Todo> &todos, const Date &today);

// These work for anything with subtasks of its own type, which are the todos and
// the items of the task dump.

// removes the target and its subtasks, wherever it is nested
template <typename T>
bool removeTodo(std::vector<T> &todos, const T *target) {
    for (size_t i = 0; i < todos.size(); i++) {
        if (&todos[i] == target) {
            todos.erase(todos.begin() + i);
            return true;
        }
        if (removeTodo(todos[i].subtasks, target))
            return true;
    }
    return false;
}

// finds the index at each level of nesting that leads to the target
template <typename T>
bool findPath(const std::vector<T> &todos, const T *target,
              std::vector<int> &path) {
    for (size_t i = 0; i < todos.size(); i++) {
        path.push_back(i);
        if (&todos[i] == target || findPath(todos[i].subtasks, target, path))
            return true;
        path.pop_back();
    }
    return false;
}

// the list that the last index of the path is for
template <typename T>
std::vector<T> &siblingsAt(std::vector<T> &todos, const std::vector<int> &path) {
    std::vector<T> *siblings = &todos;
    for (size_t i = 0; i + 1 < path.size(); i++)
        siblings = &(*siblings)[path[i]].subtasks;
    return *siblings;
}

// Makes the target the last subtask of a todo above it, together with its own
// subtasks. Returns where it is now, or nothing if it can't move there. Other
// pointers to todos may not be valid anymore.
template <typename T>
T *moveUnder(std::vector<T> &todos, const T *target, const T *parent) {
    std::vector<int> from, to;
    if (!findPath(todos, target, from) || !findPath(todos, parent, to))
        return nullptr;
    // Only what comes before the target can be its parent. That leaves out itself
    // and its own subtasks, and means that removing it doesn't move the parent.
    bool isAlreadyThere = to == std::vector<int>(from.begin(), from.end() - 1);
    if (!(to < from) || isAlreadyThere)
        return nullptr;

    std::vector<T> &siblings = siblingsAt(todos, from);
    T moved = std::move(siblings[from.back()]);
    siblings.erase(siblings.begin() + from.back());
    std::vector<T> &subtasks = siblingsAt(todos, to)[to.back()].subtasks;
    subtasks.push_back(std::move(moved));
    return &subtasks.back();
}

// Moves the target out of its parent, to right after it. Returns the same as
// moveUnder().
template <typename T>
T *moveOut(std::vector<T> &todos, const T *target) {
    std::vector<int> path;
    if (!findPath(todos, target, path) || path.size() < 2)
        return nullptr;

    std::vector<T> &siblings = siblingsAt(todos, path);
    T moved = std::move(siblings[path.back()]);
    siblings.erase(siblings.begin() + path.back());
    path.pop_back();
    std::vector<T> &outer = siblingsAt(todos, path);
    return &*outer.insert(outer.begin() + path.back() + 1, std::move(moved));
}
