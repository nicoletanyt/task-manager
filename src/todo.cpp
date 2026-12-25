#include "todo.hpp"
#include <algorithm>
using namespace std;

bool isBlank(const string &value) {
    return value.find_first_not_of(" \t\r") == string::npos;
}

string dateFieldLabel(DateField field) {
    switch (field) {
    case DateField::Assigned:
        return "assigned";
    case DateField::Target:
        return "target";
    default:
        return "due";
    }
}

bool isOverdue(const Todo &todo, DateField field, const Date &today) {
    return field == DateField::Due && todo.dueDate && *todo.dueDate < today &&
           todo.status != TaskStatus::Done;
}

vector<Session> getSessions(const Todo &todo, DateField field) {
    if (field == DateField::Assigned)
        return todo.sessions;
    const optional<Date> &date =
        field == DateField::Target ? todo.targetDate : todo.dueDate;
    return date ? vector<Session>{{*date}} : vector<Session>{};
}

vector<Date> getDates(const Todo &todo, DateField field) {
    vector<Date> dates;
    for (const Session &session : getSessions(todo, field))
        dates.push_back(session.date);
    // the sessions are in order already
    dates.erase(unique(dates.begin(), dates.end()), dates.end());
    return dates;
}

bool setSessions(Todo &todo, DateField field, vector<Session> sessions) {
    sort(sessions.begin(), sessions.end());
    sessions.erase(unique(sessions.begin(), sessions.end()), sessions.end());

    if (field == DateField::Assigned) {
        todo.sessions = sessions;
        return true;
    }
    if (sessions.size() > 1 || (!sessions.empty() && sessions[0].time))
        return false;
    optional<Date> &date =
        field == DateField::Target ? todo.targetDate : todo.dueDate;
    date = sessions.empty() ? nullopt : optional<Date>(sessions[0].date);
    return true;
}

void countTodos(const vector<Todo> &todos, int &done, int &total) {
    for (const Todo &todo : todos) {
        total++;
        if (todo.status == TaskStatus::Done)
            done++;
        countTodos(todo.subtasks, done, total);
    }
}

bool removeTodo(vector<Todo> &todos, const Todo *target) {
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

bool findPath(const vector<Todo> &todos, const Todo *target,
              vector<int> &path) {
    for (size_t i = 0; i < todos.size(); i++) {
        path.push_back(i);
        if (&todos[i] == target || findPath(todos[i].subtasks, target, path))
            return true;
        path.pop_back();
    }
    return false;
}

vector<Row> getVisibleRows(vector<Todo> &todos, int depth) {
    vector<Row> rows;
    for (Todo &todo : todos) {
        rows.push_back({&todo, depth});
        if (todo.opened && todo.subtasks.size() > 0) {
            vector<Row> sub = getVisibleRows(todo.subtasks, depth + 1);
            rows.insert(rows.end(), sub.begin(), sub.end());
        }
    }
    return rows;
}
