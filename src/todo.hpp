#pragma once

#include "date.hpp"
#include <optional>
#include <string>
#include <vector>

// The tasks themselves, without anything about how they are drawn or saved.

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

// an item of the task dump
struct DumpItem {
    std::string title;
    bool isDone = false;
    // kept when the item is done, the same as for todos
    bool isPriority = false;
};

struct Row {
    Todo *todo;
    int depth;
};

bool isBlank(const std::string &value);

std::string dateFieldLabel(DateField field);
// whether it is a due date that has passed
bool isOverdue(const Todo &todo, DateField field, const Date &today);
// Only assigned dates can have times, and more than one session
std::vector<Session> getSessions(const Todo &todo, DateField field);
// the days of the sessions, without duplicates
std::vector<Date> getDates(const Todo &todo, DateField field);
// replaces the sessions of a field, where none clears it. Returns false if the
// field can't hold them.
bool setSessions(Todo &todo, DateField field, std::vector<Session> sessions);

// adds the number of todos and all of their subtasks
void countTodos(const std::vector<Todo> &todos, int &done, int &total);
// removes the target and its subtasks, wherever it is nested
bool removeTodo(std::vector<Todo> &todos, const Todo *target);
// finds the index at each level of nesting that leads to the target
bool findPath(const std::vector<Todo> &todos, const Todo *target,
              std::vector<int> &path);
// the todos in order, without the ones that are folded
std::vector<Row> getVisibleRows(std::vector<Todo> &todos, int depth);
