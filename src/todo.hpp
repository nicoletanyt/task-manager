#pragma once

#include "date.hpp"
#include <optional>
#include <string>
#include <vector>
using namespace std;

// The tasks themselves, without anything about how they are drawn or saved.

enum class TaskStatus { Todo, Doing, Done };

enum class DateField { Assigned, Target, Due };
const DateField ALL_DATE_FIELDS[] = {DateField::Assigned, DateField::Target,
                                     DateField::Due};

struct Todo {
    string title;
    TaskStatus status = TaskStatus::Todo;
    // independent of the status, so it is kept when the todo is done
    bool isPriority = false;
    // kept when the todo is done, but only shown while it isn't
    string statusNote = "";
    bool opened = false;
    vector<Todo> subtasks = {};
    // when to work on it, in order and without duplicates
    vector<Session> sessions = {};
    // personal deadline, ideally before the due date
    optional<Date> targetDate = nullopt;
    optional<Date> dueDate = nullopt;
};

// an item of the task dump
struct DumpItem {
    string title;
    bool isDone = false;
    // kept when the item is done, the same as for todos
    bool isPriority = false;
};

struct Row {
    Todo *todo;
    int depth;
};

bool isBlank(const string &value);

string dateFieldLabel(DateField field);
// whether it is a due date that has passed
bool isOverdue(const Todo &todo, DateField field, const Date &today);
// Only assigned dates can have times, and more than one session
vector<Session> getSessions(const Todo &todo, DateField field);
// the days of the sessions, without duplicates
vector<Date> getDates(const Todo &todo, DateField field);
// replaces the sessions of a field, where none clears it. Returns false if the
// field can't hold them.
bool setSessions(Todo &todo, DateField field, vector<Session> sessions);

// adds the number of todos and all of their subtasks
void countTodos(const vector<Todo> &todos, int &done, int &total);
// removes the target and its subtasks, wherever it is nested
bool removeTodo(vector<Todo> &todos, const Todo *target);
// finds the index at each level of nesting that leads to the target
bool findPath(const vector<Todo> &todos, const Todo *target,
              vector<int> &path);
// the todos in order, without the ones that are folded
vector<Row> getVisibleRows(vector<Todo> &todos, int depth);
